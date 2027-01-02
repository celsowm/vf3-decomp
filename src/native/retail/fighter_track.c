/* A motion's 63 animation channels, and the blend from one motion to the next.
 *
 * Channels are 21 triples: the hips, six points the limbs reach for, and 14
 * joint turns.  The record keeps the pose of this frame, the pose the blend
 * comes from, and the turns as shorts. */
#include "fight_number.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

enum {
    POSE = 0x1D04, FROM = 0x1E00, /* 63 floats each */
    TURNS = POSE + 21 * 4, SHORT_TURNS = 0x1F50,
    BLEND_IN = 0x1FAC, BLEND_OUT = 0x1FAE, BLEND_BASE = 0x1FB0,
    BLEND_HOLD = 0x1FBC, BLEND_BITS = 0x1FBD, TRACK_KIND = 0x1FBF, LAST_KIND = 0x1FDC,
    TRACK = 0x1D00,          /* pointer: key counts, key times, values, channel kinds */
    HELD_TURN = 0x1FDE,
    SCRATCH = 0x0C1FD864,
    CHANNELS = 63
};
/* BLEND_BITS */
enum { B_IN = 1, B_OUT = 2, B_FIXED = 4, B_TARGET = 8, B_START = 16, B_TURN = 32, B_MIRROR = 128 };

static inline uint32_t ch(uint32_t pose, unsigned index) { return pose + 4u * index; }

static void negate(vf3_retail *g, uint32_t a) { wf(g, a, -f32(g, a)); }

static void copy_pose(vf3_retail *g, uint32_t to, uint32_t from)
{
    for (unsigned i = 0; i < CHANNELS; ++i) w32(g, ch(to, i), u32(g, ch(from, i)));
}

void load_track(vf3_retail *g, uint32_t f, uint32_t motion)
{
    const uint32_t pack = u32(g, G_PACK), entry = pack + 12u * (motion - 1u);
    const uint32_t data = pack + u32(g, entry), track = u32(g, f + TRACK);
    w8(g, f + LAST_KIND, u8(g, f + TRACK_KIND));
    w8(g, f + TRACK_KIND, u16(g, data) >> 12 & 4u);
    w32(g, track + 8u, pack + u32(g, entry + 8u));
    w32(g, track + 4u, pack + u32(g, entry + 4u));
    w32(g, track, data + 17u);
    for (uint32_t i = 0; i < 64u; ++i)
        w8(g, track + 12u + i, u8(g, data + 2u + i / 4u) >> (6u - 2u * (i & 3u)) & 3u);
}

#ifdef VF3_SOFT_FLOAT
/* A channel between two keys.  Turns go up to ten times around, so they are
 * taken by 4096: `down` comes off the floats' exponents. */
static num channel_number(const vf3_retail *g, uint32_t at, uint32_t down)
{
    const uint32_t bits = u32(g, at);
    return (bits & 0x7F800000u) > down ? vf3_number(bits - down) : 0;
}

static uint32_t between_keys(const vf3_retail *g, uint32_t at, int curved, int32_t passed, int32_t whole,
                             uint32_t down)
{
    const num from = channel_number(g, at, down), to = channel_number(g, at + (curved ? 12u : 4u), down);
    const num part = ratio(passed, whole);
    num value = from;
    if (!curved) {
        value += times(to - from, part);
    } else {
        const num left = part - N(1.0f);
        const num slope = nsum2(channel_number(g, at + 4u, down), left, channel_number(g, at + 8u, down), part);
        value += times(times(slope, left), passed << 8);
        value += times(times(times(2 * left - N(1.0f), from - to), part), part);
    }
    const uint32_t bits = vf3_bits(value);
    return bits ? bits + down : 0;
}
#endif

/* 0x0C09D670: every channel at a time, in 256ths of a frame.  A channel is
 * zero, constant, or has keys with straight or curved steps between them.  Key
 * times are bytes, or halves when the motion is longer than a byte counts. */
static void read_track(vf3_retail *g, uint32_t f, uint32_t out, int32_t time)
{
    const uint32_t length = u16(g, f + F_LENGTH), track = u32(g, f + TRACK);
    const unsigned width = length < 0x100u ? 1u : 2u;
    uint32_t counts = u32(g, track), times = u32(g, track + 4u), values = u32(g, track + 8u);
    for (unsigned channel = 0; channel < CHANNELS; ++channel) {
        const uint32_t kind = u8(g, track + 12u + channel);
        float value = 0.0f;
        if (kind == 1u) {
            value = f32(g, values);
            values += 4u;
        } else if (kind) {
            const uint32_t keys = u8(g, ++counts);
            const unsigned size = kind == 2u ? 1u : 3u;
            int32_t before = 0x100, after = (int32_t)length << 8;
            uint32_t key = 0;
            int exact = 0;
            for (; key < keys; ++key) {
                const uint32_t at = times + width * key;
                const int32_t when = (int32_t)(width == 1u ? u8(g, at) : u16(g, at)) << 8;
                if (time < when) {
                    after = when;
                    break;
                }
                if (time == when) {
                    exact = 1;
                    break;
                }
                before = when;
            }
            if (exact) {
                value = f32(g, values + 4u * size * (key + 1u));
#ifdef VF3_SOFT_FLOAT
            } else {
                union { uint32_t u; float f; } at;
                at.u = between_keys(g, values + 4u * size * key, kind != 2u, time - before, after - before,
                                    channel < 21u ? 0u : 12u << 23);
                value = at.f;
            }
#else
            } else if (kind == 2u) {
                const float from = f32(g, values + 4u * key);
                value = fmaf(f32(g, values + 4u * key + 4u) - from,
                             (float)(time - before) / (float)(after - before), from);
            } else {
                const uint32_t at = values + 12u * key;
                const float from = f32(g, at), to = f32(g, at + 12u);
                const float passed = (float)(time - before);
                const float part = passed / (float)(after - before), left = part + -1.0f;
                const float slope = fmaf(f32(g, at + 4u) * 0.00390625f, left,
                                         f32(g, at + 8u) * 0.00390625f * part);
                value = fmaf(passed, slope * left, from);
                value = fmaf(part, (left + left + -1.0f) * (from - to) * part, value);
            }
#endif
            times += width * keys;
            values += 4u * (size == 1u ? keys + 2u : 3u * keys + 4u);
        }
        wf(g, ch(out, channel), value);
    }
    /* 0x0C09D408: the files are mirrored front to back. */
    for (unsigned i = 2; i < 21u; i += 3u) negate(g, ch(out, i));
    for (unsigned i = 21; i < CHANNELS; i += 3u) negate(g, ch(out, i));
}

/* 0x0C09F070: the basic stances, ready for a blend that needs them at once. */
void keep_stances(vf3_retail *g, uint32_t f)
{
    const uint32_t around = motion_command(g, stance(g, f, 24), 1);
    const uint32_t back = motion_command(g, stance(g, f, 28), 1);
    const uint32_t kept[] = { stance(g, f, 2), packed16(g, around + 1u), packed16(g, back + 1u),
                              stance(g, f, 82), stance(g, f, 0) };
    uint32_t out = u32(g, f + TRACK) + 0x244u;
    for (unsigned i = 0; i < 5u; ++i, out += 4u * CHANNELS) {
        load_track(g, f, kept[i]);
        read_track(g, f, out, 0x100);
    }
}

static float bounded(float turn)
{
    if (turn > 655360.0f) return 655360.0f;
    return turn < -655360.0f ? -655360.0f : turn;
}

static float half_turn(float turn)
{
    for (;;) {
        if (turn < 0.0f) {
            if (turn > -32768.0f) return turn;
            turn = 65536.0f + turn;
        } else {
            if (!(turn > 32768.0f)) return turn;
            turn -= 65536.0f;
        }
    }
}

/* 0x0C09F5F8: of the two ways to write the same turn, the one that does not
 * swing both outer angles past 135 degrees.  Returns the next triple. */
static uint32_t settle_turn(vf3_retail *g, uint32_t at)
{
    if (u32(g, G_MODE) & 0x0C000000u) return at;
    float x = bounded(f32(g, at)), y = bounded(f32(g, at + 4u)), z = bounded(f32(g, at + 8u));
    for (;;) {
        x = half_turn(x);
        z = half_turn(z);
        if (24576.0f > fabsf(x) || 24576.0f > fabsf(z)) break;
        y = 16384.0f + -(y - 16384.0f);
        x -= 32768.0f;
        z -= 32768.0f;
    }
    wf(g, at, x);
    wf(g, at + 4u, y);
    wf(g, at + 8u, z);
    return at + 12u;
}

/* 0x0C09F500: a hand's turn as whole numbers, kept in the record when a blend starts. */
static uint32_t round_hand(vf3_retail *g, uint32_t f, uint32_t at, uint32_t keep)
{
    int32_t x = (int16_t)(int32_t)f32(g, at), y = (int32_t)f32(g, at + 4u);
    uint32_t turn = (uint16_t)(int32_t)f32(g, at + 8u);
    if (x > 0x5000 || x < -0x5000) {
        y = 0x8000 - y;
        turn = (turn + 0x8000u) & 0xFFFFu;
        x = (int16_t)(x + 0x8000);
    }
    int32_t z = (int16_t)turn;
    const int32_t frame = (int32_t)u16(g, f + F_FRAME), length = (int32_t)u16(g, f + F_LENGTH);
    const int32_t first = (int32_t)u16(g, f + BLEND_BASE) + 1, out = length - 8;
    if (frame == first || frame == out) {
        w16(g, keep, (uint32_t)x);
        w16(g, keep + 2u, (uint32_t)y);
        w16(g, keep + 4u, (uint32_t)z);
    }
    if (((frame > first && frame < s16(g, f + BLEND_IN) + 1) || (frame > out && frame < length + 1))
        && u8(g, f + F_CHARACTER) == 3u && (z < 0 ? -z : z) > 30000)
        z = -z;
    wf(g, at, (float)x);
    wf(g, at + 4u, (float)y);
    wf(g, at + 8u, (float)z);
    return at + 12u;
}

/* 0x0C09F432: shoulders and hips, then the two hands. */
static void settle_pose(vf3_retail *g, uint32_t f)
{
    uint32_t at = settle_turn(g, f + TURNS);
    at = settle_turn(g, at);
    at = settle_turn(g, at + 0x54u);
    at = settle_turn(g, at);
    at = round_hand(g, f, at, f + 0x233Cu);
    at = settle_turn(g, at);
    round_hand(g, f, at, f + 0x2342u);
}

static void swap(vf3_retail *g, uint32_t a, uint32_t b)
{
    const uint32_t held = u32(g, a);
    w32(g, a, u32(g, b));
    w32(g, b, held);
}

static void swap_negated(vf3_retail *g, uint32_t a, uint32_t b)
{
    swap(g, a, b);
    negate(g, a);
    negate(g, b);
}

/* 0x0C09FCF4: the pose left for right. */
static void mirror_pose(vf3_retail *g, uint32_t p)
{
    static const uint8_t alone[] = { 0, 3, 6, 21, 22, 24, 26, 48, 50 };
    static const uint8_t around[] = { 25, 28, 49 };
    static const uint8_t plain[][2] = { { 13, 10 }, { 14, 11 }, { 19, 16 }, { 20, 17 }, { 39, 30 },
                                        { 42, 33 }, { 45, 36 }, { 57, 51 }, { 62, 56 } };
    static const uint8_t negated[][2] = { { 12, 9 }, { 18, 15 }, { 41, 32 }, { 40, 31 }, { 44, 35 },
                                          { 43, 34 }, { 47, 38 }, { 46, 37 }, { 59, 53 },
                                          { 58, 52 }, { 61, 55 }, { 60, 54 } };
    for (unsigned i = 0; i < sizeof alone; ++i) negate(g, ch(p, alone[i]));
    for (unsigned i = 0; i < sizeof around; ++i)
        wf(g, ch(p, around[i]), -(f32(g, ch(p, around[i])) - 16384.0f) + 16384.0f);
    for (unsigned i = 0; i < sizeof plain / 2u; ++i)
        swap(g, ch(p, plain[i][0]), ch(p, plain[i][1]));
    for (unsigned i = 0; i < sizeof negated / 2u; ++i)
        swap_negated(g, ch(p, negated[i][0]), ch(p, negated[i][1]));
}

/* 0x0C09F83C: the pose turned about the vertical; turn goes on the joint angles. */
static void turn_pose(vf3_retail *g, uint32_t p, float sine, float cosine, float turn)
{
    for (unsigned i = 0; i < 21u; i += 3u) {
        const float x = f32(g, ch(p, i)), z = f32(g, ch(p, i + 2u));
        wf(g, ch(p, i), cosine * x - sine * z);
        wf(g, ch(p, i + 2u), fmaf(x, sine, cosine * z));
    }
    static const uint8_t yaw[] = { 22, 61, 55 };
    for (unsigned i = 0; i < 3u; ++i) wf(g, ch(p, yaw[i]), f32(g, ch(p, yaw[i])) + turn);
}

/* 0x0C09F890: moves a pose so that its hips stand over another's. */
static void align_hips(vf3_retail *g, uint32_t to, uint32_t p)
{
    const float dx = f32(g, p) - f32(g, to), dz = f32(g, p + 8u) - f32(g, to + 8u);
    w32(g, p, u32(g, to));
    w32(g, p + 8u, u32(g, to + 8u));
    for (unsigned i = 3; i < 24u; i += 3u) {
        wf(g, ch(p, i), f32(g, ch(p, i)) - dx);
        wf(g, ch(p, i + 2u), f32(g, ch(p, i + 2u)) - dz);
    }
}

/* 0x0C09F8D8: after a motion that walks, the standing foot stays where it is. */
static void hold_foot(vf3_retail *g, uint32_t f, uint32_t to, uint32_t p)
{
    const uint32_t last = u32(g, f + 0x1FC4u);
    if (!(last & M_MOVES) || (u32(g, f + F_HEADER) & M_MOVES)) return;
    uint32_t foot = u8(g, 0x0C10DB08u + 4u * u8(g, f + F_CHARACTER)
                              + (last & 0x00100000u ? 2u : 0u) + (last & M_CROUCH ? 1u : 0u));
    if (u8(g, f + BLEND_BITS) & B_MIRROR) foot ^= 1u;
    const unsigned at = foot ? 18u : 15u;
    const float dx = f32(g, ch(to, at)) - f32(g, ch(p, at));
    const float dz = f32(g, ch(to, at + 2u)) - f32(g, ch(p, at + 2u));
    for (unsigned i = 0; i < 21u; i += 3u) {
        wf(g, ch(p, i), f32(g, ch(p, i)) + dx);
        wf(g, ch(p, i + 2u), f32(g, ch(p, i + 2u)) + dz);
    }
}

/* 0x0C09F6D0: the old pose's turns written so that the blend goes the short way. */
static void shorten_turns(vf3_retail *g, uint32_t f)
{
    for (unsigned i = 21; i < CHANNELS; ++i) {
        const float to = f32(g, ch(f + POSE, i));
        float from = f32(g, ch(f + FROM, i));
        for (;;) {
            const float turn = to - from, size = fabsf(turn);
            if (!(655360.0f > size)) {
                from = 0.0f;
                break;
            }
            float step;
            if (!(65530.0f > size)) step = turn < 0.0f ? -65536.0f : 65536.0f;
            else if (32768.0f > size) break;
            else step = turn < 0.0f ? -65535.0f : 65535.0f;
            from = step + from;
        }
        wf(g, ch(f + FROM, i), from);
    }
}

/* 0x0C09F354: part of the way from one pose to the other. */
static void mix_pose(vf3_retail *g, uint32_t f, float part)
{
    for (unsigned i = 0; i < CHANNELS; ++i) {
        const float from = f32(g, ch(f + FROM, i));
        wf(g, ch(f + POSE, i), fmaf(part, f32(g, ch(f + POSE, i)) - from, from));
    }
}

int32_t track_time(const vf3_retail *g, uint32_t f)
{
    const int32_t now = s16(g, f + F_FRAME) * 256 + (int32_t)(u16(g, f + F_FRACTION) >> 8);
    const int32_t end = (int32_t)u16(g, f + F_LENGTH) << 8;
    if (now > end) return end;
    return now < 0x100 ? 0x100 : now;
}

/* 0x0C09F984 */
static void blend_in(vf3_retail *g, uint32_t f)
{
    const int32_t end = s16(g, f + BLEND_IN) * 256, base = (int32_t)u16(g, f + BLEND_BASE) << 8;
    const int32_t now = (int32_t)(u16(g, f + F_FRAME) << 8 | u16(g, f + F_FRACTION) >> 8);
    if (now > end) return;
    mix_pose(g, f, (float)(now - base) / (float)(end - base));
}

/* 0x0C09F9F4: a motion that ends in a basic stance starts to blend into it. */
static void blend_out(vf3_retail *g, uint32_t f, uint32_t bits)
{
    const int32_t end = (int32_t)u16(g, f + F_LENGTH) << 8;
    const int32_t start = (int32_t)u16(g, f + BLEND_OUT) << 8, now = track_time(g, f);
    if (start > now) return;
    const float part = fmaf(0.5f, (float)(end - now) / (float)(end - start), 0.5f);
    if (!(bits & B_TARGET)) {
        w8(g, f + BLEND_BITS, u8(g, f + BLEND_BITS) | B_TARGET);
        uint32_t stance_pose;
        switch (u16(g, f + F_MOTION_B)) {
        case 0x00: stance_pose = 0x634u; break;
        case 0x03: stance_pose = 0x340u; break;
        case 0x80: stance_pose = 0x244u; break;
        case 0x83: stance_pose = 0x43Cu; break;
        default:
            w8(g, f + BLEND_BITS, u8(g, f + BLEND_BITS) & (uint32_t)~B_OUT);
            return;
        }
        copy_pose(g, f + FROM, u32(g, f + TRACK) + stance_pose);
        const uint32_t header = u32(g, f + F_HEADER);
        if ((u8(g, f + BLEND_BITS) >> 7 ^ header >> 10) & 1u) mirror_pose(g, f + FROM);
        if (header & M_TURNS) {
            const int32_t turn = s16(g, f + HELD_TURN);
            turn_pose(g, f + FROM, -turn_sin((uint32_t)turn), turn_cos((uint32_t)turn), (float)turn);
        }
        read_track(g, f, SCRATCH, end);
        if (bits & B_MIRROR) mirror_pose(g, SCRATCH);
        align_hips(g, SCRATCH, f + FROM);
        shorten_turns(g, f);
    }
    mix_pose(g, f, part);
}

void sample_pose(vf3_retail *g, uint32_t f, int32_t time)
{
    uint32_t bits = u8(g, f + BLEND_BITS);
    if (bits & B_START) {
        bits &= (uint32_t)~B_START;
        w8(g, f + BLEND_BITS, bits);
        copy_pose(g, f + FROM, f + POSE);
        read_track(g, f, f + POSE, time);
        settle_pose(g, f);
        if (u32(g, f) & S_MIRRORED) {
            w8(g, f + BLEND_BITS, u8(g, f + BLEND_BITS) | B_MIRROR);
            mirror_pose(g, f + POSE);
        }
        if (u8(g, f + BLEND_BITS) & B_TURN) {
            const int32_t turn = -s16(g, f + HELD_TURN);
            turn_pose(g, f + FROM, -turn_sin((uint32_t)turn), turn_cos((uint32_t)turn), (float)turn);
            if (u16(g, f + 0x2306u) == 0x598u) {
                w32(g, f + 0x1E54u, 0);
                w32(g, f + 0x1E5Cu, 0);
            }
        }
        if (u32(g, f + F_FLAGS) & 0x800u) turn_pose(g, f + FROM, 0.0f, -1.0f, 32768.0f);
        if (u32(g, f + F_HEADER) & M_TURNS) {
            w16(g, f + HELD_TURN, u16(g, f + F_TURN));
            w8(g, f + BLEND_BITS, u8(g, f + BLEND_BITS) | 0x40u);
        }
        align_hips(g, f + POSE, f + FROM);
        hold_foot(g, f, f + POSE, f + FROM);
        shorten_turns(g, f);
    } else {
        w16(g, f + HELD_TURN, u16(g, f + F_TURN));
        read_track(g, f, f + POSE, time);
        settle_pose(g, f);
        if (bits & B_MIRROR) mirror_pose(g, f + POSE);
    }
    if (bits & B_IN) blend_in(g, f);
    if (bits & B_OUT) blend_out(g, f, bits);
    for (unsigned i = 0; i < 42u; ++i)
        w16(g, f + SHORT_TURNS + 2u * i, (uint32_t)(int32_t)f32(g, ch(f + TURNS, i)));
}

void begin_blend(vf3_retail *g, uint32_t f)
{
    const uint32_t flags = u32(g, f + F_FLAGS), flags2 = u32(g, f + F_FLAGS2);
    const uint32_t last = u8(g, f + BLEND_BITS);
    const uint32_t start = (last >> 1 & B_TURN) | B_START;
    uint32_t bits = start | B_OUT, slow = u8(g, f + BLEND_HOLD);
    int quick = 0;
    if (!(flags & 4u) && !slow) {
        slow = flags & 0x3000u;
        quick = (flags & 0x08020000u) == 0x08020000u;
        if ((flags & 0x20100u) == 0x20100u) bits |= B_IN;
        else if (flags & 0x40000u) bits |= flags & M_BUSY ? 0u : B_IN;
        else if (!(flags & 0xC000u)) bits |= B_IN;
    }
    const uint32_t length = u16(g, f + F_LENGTH), frame = u16(g, f + F_FRAME);
    uint32_t in = frame + (slow ? 14u : 7u), out = length - 7u;
    if (quick) in = frame + 1u;
    in &= 0xFFFFu;
    if (length - frame < 15u) {
        out = in + 1u;
        if (length - frame < 9u) {
            out = length + 1u;
            in = length;
        }
    }
    w8(g, f + BLEND_HOLD, 0);
    w16(g, f + BLEND_IN, in);
    w16(g, f + BLEND_OUT, out);
    w16(g, f + BLEND_BASE, frame - 1u);
    if (flags2 & 0x10000u) bits &= (uint32_t)~B_IN;
    if (flags2 & 0x8000u) bits &= (uint32_t)~B_OUT;
    if (!(last & B_OUT)) bits &= (uint32_t)~B_IN;
    if (flags2 & 0x20000u) bits |= B_FIXED;
    w8(g, f + BLEND_BITS, bits);
    sample_pose(g, f, track_time(g, f));
}
