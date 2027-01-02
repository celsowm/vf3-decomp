/* The task after contact: what each fighter needs to know about itself, the
 * ring and the other one before the next frame.  Everything the command lists
 * ask for (range, side, height, who is down) is decided here. */
#include "fighter_core.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

#define TINY 0x1.ad7f28p-24f
#define TENTH 0x1.999998p-4f

enum {
    F_FREE_KIND = 0x1BCD, F_FREE_IN = 0x1BCE, /* frames until the fighter is free, and why */
    F_GUARD_BITS = 0x1414,   /* which guards stop the attack that plays */
    F_BACK_Y = 0x14B0, F_CHEST = 0x14B8, /* two axes of the body: 0x14AC and here */
    F_FEET_APART = 0x14C4, F_FEET_LIFT = 0x14C8, F_FACE_KIND = 0x14A8,
    F_ROOM_DOWN = F_ROOMS, F_ROOM_SIDE = 0x14E8, F_ROOM_FRONT = 0x14EC,
    F_SEEN_RANGE = 0x13B8,   /* the opponent's range bits that still count */
    F_PAUSE = 0x23A5,
    NEAR_THIRD = 0x1554      /* 30 degrees */
};

/* F_RANGE: what the command lists test */
#define BACK_TURNED 0x80000000u
#define OTHER_TURNED 0x40000000u
#define NO_TOUCH    0x20000000u
#define OTHER_SIDE  0x10000000u /* ... of its body than the animation's */
#define CROSSED     0x08000000u
#define OTHER_DOWN  0x04000000u
#define OTHER_PRONE 0x02000000u
#define OTHER_HELD  0x01000000u
#define OTHER_LOW   0x00100000u
#define IN_FRONT    0x00080000u

static float root(float square) { return TINY > square ? 0.0f : sqrtf(square); }
static int within(int32_t angle, int32_t limit) { return angle >= -limit && angle <= limit; }

/* ---- the fighter itself ---- */

/* Which way a part of the body looks, 0x0C0B1370.  Upright its front tells;
 * bent over, its top does.  axes: two vectors of the part. */
static int32_t part_angle(vf3_retail *g, uint32_t part, uint32_t axes, uint32_t keep)
{
    float front[3], top[3];
    turn_by(g, part, axes, front);
    turn_by(g, part, axes + 12u, top);
    for (unsigned i = 0; keep && i < 3u; ++i) {
        wf(g, keep + 4u * i, front[i]);
        wf(g, keep + 12u + 4u * i, top[i]);
    }
    int32_t angle;
    int turned = 0;
    if (front[1] > 0x1.666666p-1f || -0x1.666666p-1f > front[1]) {
        turned = front[1] > 0x1.666666p-1f;
        angle = (int16_t)heading(g, -top[0] + 0.0f, -top[2] + 0.0f);
    } else {
        angle = (int16_t)heading(g, -front[0] + 0.0f, -front[2] + 0.0f);
        turned = 0.0f > top[1];
    }
    return angle + (turned ? 0x8000 : 0) + 0x8000;
}

/* A fighter off its feet has no facing of its own: it is read from the body. */
static uint32_t body_angle(vf3_retail *g, uint32_t f)
{
    enum { HIPS = 0x180, LEFT = 0x5C0, RIGHT = 0x500, LEFT_FOOT = 0x5F0, RIGHT_FOOT = 0x530 };
    const float far = 0x1.999998p-2f;
    const uint32_t motion = u16(g, f + F_MOTION);
    uint32_t flags = u32(g, f + F_FLAGS);
    const int down = (flags & 0x28000u) != 0;
    if (motion == 0x1D7u || motion == 0x7F8u) return (uint32_t)s16(g, f + F_ANGLE) + 0x8000u;
    if (!down && !(flags & M_TURNS)) return (uint32_t)s16(g, f + F_ANGLE);

    part_angle(g, f + HIPS, 0x0C10F670u, f + 0x14ACu);
    const int32_t left = part_angle(g, f + LEFT, 0x0C10F688u, 0);
    const int32_t right = part_angle(g, f + RIGHT, 0x0C10F688u, 0);
    if (down) {
        const float level = u32(g, f + F_HEADER) & 0x100000u ? far : -far;
        flags = f32(g, f + F_BACK_Y) > level ? flags & ~0x100000u : flags | 0x100000u;
        w32(g, f + F_FLAGS, flags);
    }
    const float ax = f32(g, f + LEFT_FOOT), ay = f32(g, f + LEFT_FOOT + 4u), az = f32(g, f + LEFT_FOOT + 8u);
    const float bx = f32(g, f + RIGHT_FOOT), by = f32(g, f + RIGHT_FOOT + 4u), bz = f32(g, f + RIGHT_FOOT + 8u);
    const float hx = f32(g, f + F_HIPS), hy = f32(g, f + F_HIPS_Y), hz = f32(g, f + F_HIPS_Z);
    const float dx = bx - ax, dz = bz - az;
    wf(g, f + F_FEET_APART, root(fmaf(dz, dz, dx * dx)));
    const unsigned level = (fabsf(ay - hy) > far ? 0u : 1u) | (fabsf(by - hy) > far ? 0u : 2u);

    float x, z; /* a point between or at the feet, level with the hips */
    if (level == 3u) {
        x = (bx + ax) * 0.5f;
        z = (bz + az) * 0.5f;
    } else if (level && down) {
        x = level == 2u ? bx : ax;
        z = level == 2u ? bz : az;
    } else {
        const float lift = fabsf(by - ay);
        wf(g, f + F_FEET_LIFT, lift);
        if (far > lift || !(f32(g, f + F_FEET_APART) > far)) {
            w8(g, f + F_FACE_KIND, 1);
            return (uint32_t)left + ((uint32_t)(right - left) & 0xFFFFu) / 2u;
        }
        w8(g, f + F_FACE_KIND, 0);
        return (ay > by ? (uint32_t)heading(g, dx, dz) : (uint32_t)heading(g, ax - bx, az - bz)) - 0x8000u;
    }
    const uint32_t along = (uint32_t)heading(g, hx - x, hz - z);
    w8(g, f + F_FACE_KIND, 2);
    uint32_t turned = 0.0f > f32(g, f + F_BACK_Y) ? 0x8000u : 0u;
    if (!(0.0f > (z - hz) * f32(g, f + F_CHEST + 8u) + (x - hx) * f32(g, f + F_CHEST))) turned ^= 0x8000u;
    if (down) w32(g, f + F_FLAGS, turned ? flags | 0x100000u : flags & ~0x100000u);
    return along + turned;
}

/* How far the edge is ahead, behind and to both sides, and the edge's own way. */
static void corner_room(vf3_retail *g, uint32_t f) /* 0x0C06E31C */
{
    const float x = f32(g, f + F_HIPS), z = -f32(g, f + F_HIPS_Z);
    uint32_t angle = u16(g, f + F_BODY_ANGLE);
    for (uint32_t i = 0; i < 4u; ++i, angle += 0x4000u) {
        float s, c, at_x, at_z, distance = 0.0f;
        int32_t way = 0;
        sine_cosine(0u - angle, &s, &c);
        if (ring_edge(g, x, z, s * 100.0f + x, c * 100.0f + z, &at_x, &at_z, &way)) {
            const float dx = at_x - x, dz = at_z - z, square = fmaf(dz, dz, dx * dx);
            distance = square * inverse_length(square);
            way += 0x4000;
        }
        wf(g, f + u16(g, 0x0C119688u + 4u * i), distance);
        w16(g, f + u16(g, 0x0C11968Au + 4u * i), (uint32_t)way);
    }
}

static void round_room(vf3_retail *g, uint32_t f) /* 0x0C0CA8C0: a circle of 8 */
{
    static const struct { uint16_t room, back_room, way, back_way; } out[2] = {
        { 0x140C, 0x1410, 0x2074, 0x2076 }, { 0x1568, 0x1564, 0x207A, 0x2078 }
    };
    const float x = f32(g, f + F_HIPS), z = -f32(g, f + F_HIPS_Z);
    uint32_t angle = u16(g, f + F_BODY_ANGLE), ray = 0u - angle;
    for (unsigned i = 0; i < 2u; ++i, angle += 0x4000u, ray += 0x4000u) {
        float px[2], pz[2], room[2];
        const float dx = x - (x + turn_sin(ray)), dz = z - (z + turn_cos(ray));
        if (TINY > dx && dx > -TINY) {
            px[0] = px[1] = x;
            pz[0] = root(64.0f - x * x);
            pz[1] = -pz[0];
        } else {
            const float slope = dz / dx, base = z - slope * x;
            const float a = slope * slope + 1.0f, both = slope * slope * (base * base);
            const float r = root(both - a * (base * base - 64.0f)), middle = -(slope * base);
            px[0] = (r + middle) / a;
            px[1] = (middle - r) / a;
            pz[0] = fmaf(slope, px[0], base);
            pz[1] = fmaf(slope, px[1], base);
        }
        for (unsigned j = 0; j < 2u; ++j) {
            const float ex = x - px[j], ez = z - pz[j];
            room[j] = root(fmaf(ez, ez, ex * ex));
        }
        const unsigned first = angle & 0x8000u ? 0u : 1u;
        wf(g, f + out[i].room, room[first]);
        wf(g, f + out[i].back_room, room[first ^ 1u]);
        w16(g, f + out[i].way, (0u - (uint32_t)heading(g, px[first], pz[first])) ^ 0x8000u);
        w16(g, f + out[i].back_way, (0u - (uint32_t)heading(g, px[first ^ 1u], pz[first ^ 1u])) ^ 0x8000u);
    }
}

static void open_room(vf3_retail *g, uint32_t f) /* the desert has no edge */
{
    static const uint16_t rooms[] = { 0x140C, 0x1410, 0x1564, 0x1568 };
    for (unsigned i = 0; i < 4u; ++i) wf(g, f + rooms[i], 80.0f);
    for (uint32_t way = 0x2074u; way <= 0x207Au; way += 2u) w16(g, f + way, 0);
}

/* 0x0C0B1210: frames until an airborne fighter lands. */
static uint32_t fall_frames(const vf3_retail *g, uint32_t f)
{
    if (!(u32(g, f) & S_AIRBORNE)) return 0;
    const float ground = f32(g, f + F_GROUND) + f32(g, f + F_JUMP_HEIGHT);
    const float own = f32(g, f + 0x1A80u), y = f32(g, f + F_HIPS_Y), speed = f32(g, f + F_SPEED_Y);
    const float gravity = own == 0.0f ? f32(g, G_GRAVITY) : f32(g, G_GRAVITY) * own;
    const float rise = gravity * 0.5f - speed, drop = (y - ground) * gravity;
    int32_t frames = (int32_t)((root(fmaf(2.0f, drop, rise * rise)) - rise) / gravity);
    const float t = (float)frames;
    if (y + (speed - (t + 1.0f) * 0.5f * gravity) * t + -0x1.47ae14p-6f > ground) ++frames;
    return (uint32_t)frames;
}

/* 0x0C0B06A6: how long until the fighter may act again. */
static void count_free(vf3_retail *g, uint32_t f)
{
    const uint32_t state = u32(g, f), flags = u32(g, f + F_FLAGS), frame = u16(g, f + F_FRAME);
    const uint32_t length = u16(g, f + F_LENGTH), recovery = u16(g, f + F_RECOVERY_END);
    const int32_t stun = s16(g, f + F_STUN), end = (int32_t)(recovery && length >= recovery ? recovery : length);
    const int held = (flags & 0x8000u) != 0, down = (flags & 0x20000u) != 0;
    int32_t frames = 0;
    unsigned kind = 0;
    if (s16(g, f + 0x208Au) <= 0) {
        if (stun) {
            frames = stun > 0 ? stun : 0;
            kind = 1;
            if (held) kind = flags & 0x400000u ? 2u : 3u;
            else if (down) kind = 3;
            if (kind == 3u) frames += (int32_t)recovery - (int32_t)frame;
        } else if (u8(g, f + F_ACTION_KIND) != 26u && (flags & 0x1000u)) {
            kind = 4;
            if ((int32_t)frame <= end) {
                kind = down ? 5u : 12u;
                frames = end - (int32_t)frame;
                if (down) frames += (int32_t)u8(g, f + F_DAMAGE) + s16(g, f + F_STUN_AFTER);
            }
        } else if (u8(g, f + F_ACTION_KIND) == 26u && u16(g, f + F_MOTION) != 0x638u) {
            const int32_t first = (int32_t)u8(g, f + 0x1A66u), last = (int32_t)u8(g, f + 0x1A67u);
            kind = 7;
            frames = last + 1 - (int32_t)frame + (last + 1 - first) + 2;
        } else if (u8(g, f + F_ACTION_KIND) != 26u && (u32(g, f + F_FLAGS2) & 0x2000u)) {
            kind = 13;
        } else if (u8(g, f + F_ACTION_KIND) != 26u && !(state & S_HELPLESS) && !(flags & 0x10000u)
                   && (held || (!down && !(flags & 0x80080000u)))) {
            kind = held ? 0u : 10u;
        } else {
            kind = 8;
            if ((int32_t)frame <= end) {
                frames = end - (int32_t)frame;
                if (down) {
                    kind = 9;
                    frames += s16(g, f + F_STUN) + s16(g, f + F_STUN_AFTER);
                }
            }
        }
    }
    w8(g, f + F_FREE_KIND, kind);
    w16(g, f + F_FREE_IN, frames < 0 ? 0u : (uint32_t)frames);
}

static uint32_t guards_for(uint32_t class, uint32_t blow) /* 0x0C10F6A0 */
{
    const uint32_t soft = blow & 0x01000000u;
    switch (class) {
    case 0: return 0x20000000u | (soft ? 0u : 0x80000000u);
    case 2: case 5: case 6: return 0x10000000u | (soft ? 0u : 0x40000000u);
    default: return soft ? 0x10000u : 0x80000000u;
    }
}

static void look_at_self(vf3_retail *g, uint32_t f, uint32_t other) /* 0x0C0B0100 */
{
    const uint32_t view = u32(g, G_VIEW), flags2 = u32(g, f + F_FLAGS2);
    uint32_t state = u32(g, f), flags = u32(g, f + F_FLAGS);
    w32(g, f + 0x1938u, flags);
    if (u8(g, f + F_PHASE) == 4u) {
        w8(g, f + F_PHASE, 0);
        if (flags & 0x10000u) {
            flags &= ~0x10000u;
            w32(g, f + F_FLAGS, flags);
            w8(g, f + F_PAUSE, 6);
            w8(g, other + F_PAUSE, 6);
        }
    }
    state &= ~0x204000u;
    if (((flags & 0x400u) != 0) != ((state & S_MIRRORED) != 0)) state |= 0x200000u;
    if ((flags2 & 0x2000u) && ((state & S_MIRRORED) != 0) != ((flags2 & 0x08000000u) != 0)) state |= 0x4000u;
    w32(g, f, state);
    w32(g, f + 0x14D0u, u32(g, f + 0x14CCu));
    w32(g, f + 0x14CCu, u32(g, f + 0x13C4u) | u32(g, f + 0x13B4u));
    if (!(u32(g, G_PHASE) & DEMO)) {
        w32(g, f + 0x14DCu, u32(g, f + F_CONTACTS));
        w32(g, f + F_CONTACTS, u32(g, f + F_OVER_EDGE) | u32(g, f + 0x13C8u));
    }
    w16(g, f + F_FACE_ANGLE, body_angle(g, f));
    if (stage(g) == 15u) round_room(g, f);
    else if (stage(g) == 13u) open_room(g, f);
    else if (!rests(g, f)) corner_room(g, f);
    w16(g, f + F_AIR_FRAMES, fall_frames(g, f));
    check_ring(g, f);

    state = u32(g, f) & ~0x40000000u; /* on the left of the screen */
    flags = u32(g, f + F_FLAGS);
    if (u8(g, view + 0x450u) == 23u) { /* seen from a fighter's own eyes */
        const int first = (u8(g, 0x0C29BCEDu) & 2u) != 0, away = (u32(g, f + F_RANGE) & BACK_TURNED) != 0;
        if (first != away) state |= 0x40000000u;
    } else {
        const int face = (flags & 0x1000u) && !(flags & M_RECOVERY);
        const uint32_t angle = u16(g, f + (face ? F_FACE_ANGLE : F_BODY_ANGLE));
        if (!((angle - u16(g, view + F_ANGLE)) & 0x8000u)) state |= 0x40000000u;
    }
    w32(g, f, state);
    if (state & 1u)
        w32(g, f + F_GUARD_BITS,
            flags & M_ATTACK ? guards_for(u8(g, f + F_HIT_CLASS), u32(g, f + F_HIT_FLAGS)) : 0u);
    count_free(g, f);
}

/* ---- the fighter and the other ---- */

/* 0x0C0B0F28: how the two stand, seen along the line between them. */
enum { FACING = 0x2000, OTHERS_BACK = 0x200000, OTHERS_FRONT = 0x800000,
       OTHERS_LEFT = 0x800, OTHERS_RIGHT = 0x1000 };

static int sides(uint32_t own, uint32_t others, uint32_t bearing, uint32_t range, uint32_t *bits)
{
    const int32_t from = (int16_t)(others - bearing);
    const int front = within((int16_t)((others - bearing) ^ 0x8000u), NEAR_THIRD);
    if (within((int16_t)((own - bearing) ^ 0x8000u), NEAR_THIRD) && front) {
        *bits |= FACING;
        return 1;
    }
    if (!(range & IN_FRONT)) return 0;
    if (within(from, NEAR_THIRD)) *bits |= OTHERS_BACK;
    if (front) *bits |= OTHERS_FRONT;
    return 1;
}

static uint32_t flank(const vf3_retail *g, uint32_t f, uint32_t other, uint32_t bearing)
{
    const int32_t turn = (int16_t)((u16(g, other + F_FACE_ANGLE) - bearing) ^ 0x8000u);
    const int mirrored = ((u32(g, f) >> 25 ^ u32(g, f + F_FLAGS) >> 10) & 1u) != 0;
    if (turn >= -0x6AA4 && turn <= -NEAR_THIRD) return mirrored ? OTHERS_RIGHT : OTHERS_LEFT;
    if (turn >= NEAR_THIRD && turn <= 0x6AA4) return mirrored ? OTHERS_LEFT : OTHERS_RIGHT;
    return 0;
}

/* Can the other be thrown, and from where?  Each way has its own reach. */
static uint32_t throws(vf3_retail *g, uint32_t f, uint32_t other, uint32_t bearing, uint32_t range)
{
    const uint32_t state = u32(g, other), flags = u32(g, other + F_FLAGS), flags2 = u32(g, other + F_FLAGS2);
    const float distance = f32(g, f + F_DISTANCE);
    const uint32_t own = u16(g, f + F_BODY_ANGLE);
    uint32_t others = u16(g, other + F_BODY_ANGLE), bits = 0;
    const int invites = (u32(g, other + F_RANGE_BITS) & 0x4000000u) != 0;
    const int grabs = (u32(g, f + F_FLAGS2) & 0x1000000u) != 0;
    if (!invites && u8(g, f + F_PAUSE)) return 0;
    if ((flags & 0x08010021u) || (flags2 & 0x100u)) return 0;
    if (!sides(own, others, bearing, range, &bits)) return 0;
    others += ((flags << 15 ^ state) & S_MIRRORED) ? 0u - 0x1000u : 0x1000u;
    if (!sides(own, others, bearing, range, &bits)) return 0;
    if (!(bits & 0xA02000u)) bits |= flank(g, f, other, bearing);
    if (!grabs && (u32(g, f + F_FLAGS) & M_JUMP)) return 0;
    if (flags & 0x8000u) {
        const float reach = range & OTHER_PRONE ? 0x1.8cccccp+0f : 2.0f;
        return within((int16_t)(own - bearing), 0x2AA8) && !(distance > reach) ? OTHER_HELD : 0u;
    }
    if (flags & 0x20000u) return 0;
    if (flags & M_ATTACK) {
        const uint32_t frame = u16(g, other + F_FRAME);
        if (!invites && (!grabs || frame > 4u || frame > u16(g, other + F_STARTUP_END) / 2u)) return 0;
    } else if (!(flags2 & 0x406000u) && !(flags & 0x20640008u)) {
        return 0;
    }

    const int tall = u8(g, other + F_CHARACTER) == 12u;
    uint32_t found = 0;
    if (!(state & 0x800000u) && !(flags & 0x40u)) {
        float reach = f32(g, f + F_ROOM_DOWN);
        if (flags2 & 0x6000u) reach = TENTH + reach;
        if (tall) reach = TENTH + reach;
        if (!(distance > reach)) found = bits & 0x803800u;
        if ((bits & OTHERS_BACK) && !(distance > f32(g, f + F_ROOM_FRONT))) found |= OTHERS_BACK;
        return found;
    }
    const float scale = tall && u8(g, f + F_CHARACTER) == 12u ? 0x1.266666p+0f : 1.0f;
    const int ahead = !(distance > f32(g, f + F_ROOM_FRONT) * scale);
    if (bits & OTHERS_FRONT) {
        float reach = f32(g, f + F_ROOM_SIDE) * scale;
        if (tall) reach = TENTH + reach;
        if (!(distance > reach)) found = 0x400000u;
    }
    if (bits & OTHERS_BACK) return ahead ? found | 0x40000u : found;
    if (bits & OTHERS_LEFT) return ahead ? found | 0x100u : found;
    return ahead && (bits & OTHERS_RIGHT) ? found | 0x200u : found;
}

static uint32_t reversals(const vf3_retail *g, uint32_t f, uint32_t other, uint32_t bearing, uint32_t range)
{
    const uint32_t flags = u32(g, other + F_FLAGS);
    const float distance = f32(g, f + F_DISTANCE);
    uint32_t own = u16(g, f + F_BODY_ANGLE) - bearing, open;
    if (!(flags & M_ATTACK) || !(flags & M_STARTUP)) return 0;
    if (range & BACK_TURNED) own ^= 0x8000u;
    if (!within((int16_t)own, NEAR_THIRD)
        || !within((int16_t)((u16(g, other + F_BODY_ANGLE) - bearing) ^ 0x8000u), NEAR_THIRD)) return 0;
    open = u32(g, other + F_RANGE_BITS) & 0xC0FFFF00u;
    if (distance > 2.0f) open &= 0xFFFCCFFFu;
    if (distance > 0x1.ccccccp+0f) open &= 0xFFCBF5FFu;
    if (distance > 0x1.999998p+0f) open &= 0xFFF7FFFFu;
    return open;
}

static uint32_t bearing_of(vf3_retail *g, uint32_t f, uint32_t other)
{
    enum { CHEST_X = 0x1F0, CHEST_Z = 0x1F8 };
    uint32_t angle;
    if (u16(g, other + F_MOTION) == 0x5EBu || (~u32(g, f) & u32(g, other) & 0x800000u)) {
        angle = (uint32_t)heading(g, f32(g, f + CHEST_X) - f32(g, other + CHEST_X),
                                  f32(g, f + CHEST_Z) - f32(g, other + CHEST_Z)) & 0xFFFFu;
        if ((u32(g, G_MODE) & 0x30000000u) && u8(g, f + F_COSTUME) == 20u) angle += 0x300u;
        return angle;
    }
    angle = u16(g, other + 0x1942u);
    if (u16(g, f + F_MOTION) == 95u) angle += u32(g, f) & S_MIRRORED ? 0u - 0x400u : 0x400u;
    return angle;
}

static void look_at_other(vf3_retail *g, uint32_t f, uint32_t other) /* 0x0C0B08A4 */
{
    const uint32_t own_flags = u32(g, f + F_FLAGS), flags = u32(g, other + F_FLAGS);
    const uint32_t either = own_flags | flags, state = u32(g, other);
    const float dx = f32(g, other + F_HIPS) - f32(g, f + F_HIPS);
    const float dy = f32(g, other + F_HIPS_Y) - f32(g, f + F_HIPS_Y);
    const float dz = f32(g, other + F_HIPS_Z) - f32(g, f + F_HIPS_Z);
    const float distance = root(fmaf(dz, dz, dx * dx));
    wf(g, f + 0x1944u, root(fmaf(dz, dz, fmaf(dy, dy, dx * dx))));
    wf(g, f + F_DISTANCE, distance);
    const uint32_t bearing = bearing_of(g, f, other);
    if (!(either & 0x8000u) || (either & 0x10000u) || !(0x1.333332p-2f > distance))
        w16(g, f + F_BEARING, bearing);

    const int down = (flags & 0x20000u) != 0, flies = (flags & M_JUMP) != 0;
    uint32_t range = 0;
    if ((bearing - u16(g, f + F_BODY_ANGLE) + 0x4000u) & 0x8000u) range |= BACK_TURNED;
    if (!((bearing - u16(g, other + F_BODY_ANGLE) + 0x4000u) & 0x8000u)) range |= OTHER_TURNED;
    if (down && !flies) {
        if (flags & 0x100000u) range |= OTHER_DOWN;
        if (range & OTHER_TURNED) range |= OTHER_PRONE;
    }
    if (!(flags & (0x10000u | M_ATTACK))
        && ((flags & 0x8000u)
            || (!(flags & 0x80000u) && down && (!flies || !s16(g, f + F_AIR_FRAMES)))))
        range |= OTHER_LOW;
    if (within((int16_t)(u16(g, f + F_BODY_ANGLE) - bearing), NEAR_THIRD)) range |= IN_FRONT;
    range |= throws(g, f, other, bearing, range);

    uint32_t seen = reversals(g, f, other, bearing, range);
    const uint32_t lasting = u32(g, other + F_RANGE_BITS) & 0x0F000000u;
    if (lasting && s16(g, other + F_RANGE_TIMER) >= (int32_t)u16(g, other + F_FRAME)) seen |= lasting;
    if (!(u32(g, f + 0x1A7Cu) & 0x80000000u)) w32(g, f + 0x1A7Cu, u32(g, other + 0x1A78u));
    if (u32(g, f + 0x1A7Cu) && s16(g, other + 0x1A76u) < (int32_t)u16(g, other + F_FRAME)) {
        w32(g, f + 0x1A7Cu, 0);
        w32(g, other + 0x1A78u, 0);
    }
    if (((seen & 0x80000000u) != 0) != ((u32(g, f) & 0x200000u) != 0)) range |= OTHER_SIDE;
    if (!u8(g, u32(g, G_TASKS + 0x1Cu) + PAIR_COUNT)) range |= NO_TOUCH;
    if (((u32(g, f) ^ state) >> 15 ^ own_flags ^ flags) & 0x400u) range |= CROSSED;
    if (u8(g, other + F_ACTION_KIND) == 20u && u8(g, other + F_NEXT_REQUEST + 3u) != 12u
        && u16(g, f + F_ACTIVE_END) - 1u == u16(g, f + F_FRAME) && !(distance > 0x1.666666p+0f))
        strike_held(g, f, other);
    w32(g, f + F_RANGE, range);
    w32(g, f + F_SEEN_RANGE, seen);
}

void run_pair(vf3_retail *g) /* 0x0C0AFEF4 */
{
    const uint32_t a = u32(g, G_PLAYER_A), b = u32(g, G_PLAYER_B);
    const uint32_t mode = u32(g, G_MODE), phase = u32(g, G_PHASE);
    int runs = !(mode & 0xC00000u);
    if (!(mode & 0xF0000u) && (mode & 0x1000000u)) /* a demonstration may hold them */
        runs = runs && !(phase & 0x8000u) && ((phase & 0x300000u) || !(u32(g, G_EVENTS) & 0x800u));
    if (runs) {
        look_at_self(g, a, b);
        look_at_self(g, b, a);
        look_at_other(g, a, b);
        look_at_other(g, b, a);
    }
    if (u32(g, G_PAUSE) & 0x80001u) return;
    if (u8(g, a + F_PAUSE)) w8(g, a + F_PAUSE, u8(g, a + F_PAUSE) - 1u);
    if (u8(g, b + F_PAUSE)) w8(g, b + F_PAUSE, u8(g, b + F_PAUSE) - 1u);
}
