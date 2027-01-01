/* Starting a motion: what MOTHEAD.BIN says about it goes into the record. */
#include "fighter_core.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

enum { INSTALL_SIZES = 0x0C10F658, MOTIONS = 0xB90 };

/* The numbers after a command's opcode are not aligned. */
static uint32_t word(const vf3_retail *g, uint32_t at) { return u32(g, at); }
static float number(const vf3_retail *g, uint32_t at) { return f32(g, at); }

static uint32_t motion_header(const vf3_retail *g, uint32_t motion)
{
    const uint32_t file = u32(g, G_MOTHEAD);
    return file + u32(g, file + 4u * (motion - 1u));
}

/* One of the commands that set a motion up, 0 when it has none of them. */
uint32_t motion_command(const vf3_retail *g, uint32_t motion, uint32_t command)
{
    motion &= 0x1FFFu;
    if (motion >= MOTIONS) return 0;
    for (uint32_t at = motion_header(g, motion) + 12u;;) {
        const uint32_t op = u8(g, at);
        if (op == command) return at;
        if (op == 0u || op == 8u || op > 0x15u) return 0;
        at += (uint32_t)s8(g, INSTALL_SIZES + op);
    }
}

/* The motion this one goes on to in the given case; 4 falls back on 1. */
uint32_t follow_up(const vf3_retail *g, uint32_t f, uint32_t kind)
{
    uint32_t at = u32(g, f + F_FOLLOWS);
    for (uint32_t left = u8(g, f + F_FOLLOW_COUNT); left; --left, at += 6u) {
        const uint32_t of = u8(g, at + 1u);
        if (of == kind || (kind == 4u && of == 1u)) return at;
    }
    return 0;
}

static float clamp(float value, float low, float high)
{
    if (value - low < 0.0f) value = low;
    return 0.0f > value - high ? value : high;
}

/* Jump height in units of gravity: the push that carries it, and the gravity factor. */
static void set_recoil_gravity(vf3_retail *g, uint32_t f, float extra)
{
    wf(g, f + F_PUSH_Y, -(extra * f32(g, G_GRAVITY)) - 0.0f);
    wf(g, f + 0x1A80u, extra + 1.0f);
}

/* Operation 4, 0x0C0AD9D8: an attack. */
static void set_attack(vf3_retail *g, uint32_t f, uint32_t other, uint32_t at)
{
    w8(g, f + F_HIT_PART, u8(g, at + 1u));
    w8(g, f + F_HIT_CLASS, u8(g, at + 2u));
    w8(g, f + F_BASE_DAMAGE, u8(g, at + 3u));
    w16(g, f + F_HIT_ANGLE, u16(g, at + 4u));
    w32(g, f + F_HIT_FLAGS, word(g, at + 6u));
    w8(g, f + F_HIT_SOUND, u8(g, at + 10u));
    w8(g, f + F_LAUNCH_CLASS, u8(g, at + 11u));
    w8(g, f + 0x1A4Eu, u8(g, at + 12u));
    w8(g, f + 0x1A70u, u8(g, at + 13u));
    w8(g, f + 0x1A71u, u8(g, at + 14u));
    w8(g, f + F_DAMAGE, (u8(g, f + F_DRUNK) + 100u) * u8(g, f + F_BASE_DAMAGE) / 100u);
    if (u8(g, f + F_HIT_CLASS) == 4u && (u32(g, f + F_HEADER) & 0x00080000u)) {
        /* from above it hurts more */
        const float height = clamp(f32(g, f + F_GROUND) - f32(g, other + F_GROUND), -0.5f, 0.5f);
        const float damage = (float)u8(g, f + F_DAMAGE);
        w8(g, f + F_DAMAGE,
           (uint32_t)(int32_t)((height * 0x1.333332p-1f + 0x1.999998p-1f) * damage));
    }
    w32(g, f + 0x1BBCu, u32(g, f + 0x1BBCu) + 1u);
    if (u32(g, f) & S_MIRRORED)
        w8(g, f + F_HIT_PART, u8(g, 0x0C110A40u + u8(g, f + F_HIT_PART)));
}

/* Operation 14, 0x0C0ADE24: the damage of a throw that depends on the distance. */
static void set_range_damage(vf3_retail *g, uint32_t f, uint32_t at)
{
    const float far = number(g, at + 1u), near = number(g, at + 6u), middle = number(g, at + 11u);
    int32_t low = (int32_t)u8(g, at + 5u), high = (int32_t)u8(g, f + F_BASE_DAMAGE);
    const uint32_t between = u8(g, at + 10u);
    const float distance = f32(g, f + F_DISTANCE);
    w8(g, f + 0x1407u, near > far ? 1u : 2u);
    float span = far - near, part = distance - near;
    if (between) {
        span = middle - near;
        if (part > span) {
            high = (int32_t)between;
        } else {
            span = far - middle;
            part = distance - middle;
            low = (int32_t)between;
        }
    }
    if (0.0f > span) {
        if (!(part > span)) part = span;
        else if (!(0.0f > part)) part = 0.0f;
    } else {
        if (0.0f > part) part = 0.0f;
        else if (part > span) part = span;
    }
    w8(g, f + F_DAMAGE, (uint32_t)(low + (int32_t)(part / span * (float)(high - low))));
}

/* The end of the list, 0x0C0AD5A0. */
static void finish_setup(vf3_retail *g, uint32_t f, uint32_t other, uint32_t script)
{
    enum { REACH = 0x1A73, LAST_REACH = 0x1A2E, RISE_RATE = 0x1A88, FALL_RATE = 0x1A8C };
    w32(g, f + F_SCRIPT, script);
    w32(g, f + F_SCRIPT_START, script);
    if (u32(g, f) & S_MIRRORED) {
        w16(g, f + F_TURN, (uint32_t)-s16(g, f + F_TURN));
        w16(g, f + F_HIT_ANGLE, (uint32_t)-s16(g, f + F_HIT_ANGLE));
        w8(g, f + 0x1A4Cu, u8(g, 0x0C10F6BCu + u8(g, f + 0x1A4Cu)));
    }
    if (!(u32(g, f + F_HEADER) & M_ATTACK)) {
        w8(g, f + REACH, 0);
        return;
    }
    /* Frames the other one is held: on a hit, on a guard, and on a third case. */
    const uint32_t startup = u16(g, f + F_STARTUP_END), recovery = u16(g, f + F_RECOVERY_END);
    const uint32_t left = recovery - u16(g, f + F_ACTIVE_END) + 1u, all = recovery - startup;
    const uint32_t damage = u8(g, f + F_BASE_DAMAGE);
    uint32_t hit = u8(g, f + 0x1A4Eu), guard = u8(g, f + 0x1A70u), other_case = u8(g, f + 0x1A71u);
    if (!hit) {
        hit = damage / 3u * 2u + 6u;
        if (hit > 24u) hit = 24u;
    }
    if (!guard) guard = damage * 4u / 5u + 6u;
    if (!other_case) other_case = (damage + (damage >> 1)) * 4u / 5u + 6u;
    const uint32_t held[][2] = { { 0x2084u, hit }, { 0x2260u, guard }, { 0x2360u, other_case } };
    for (unsigned i = 0; i < 3u; ++i) {
        w16(g, f + held[i][0], left - held[i][1]);
        w16(g, f + held[i][0] + 2u, all - held[i][1]);
        w8(g, f + held[i][0] + 4u, held[i][1]);
    }
    if (u32(g, other + F_ENDED_STATE) & 0x24008000u) {
        w8(g, f + REACH, 0);
        return;
    }
    /* On uneven ground the striking limb reaches up or down. */
    w8(g, f + LAST_REACH, u8(g, f + REACH));
    w32(g, f + 0x1A90u, u32(g, f + FALL_RATE));
    w16(g, f + 0x193Eu, u16(g, f + F_ENDED_RECOVERY) - u16(g, f + F_LAST_FRAME));
    const uint32_t limb = u8(g, 0x0C10F538u + u8(g, f + F_HIT_PART));
    w8(g, f + REACH, limb);
    if (!limb) return;
    const uint32_t level = u8(g, f + F_HIT_CLASS);
    float height = f32(g, other + F_GROUND) - f32(g, f + F_GROUND);
    if (level < 2u)
        height += f32(g, 0x0C10F5F0u + 4u * (2u * u8(g, other + F_CHARACTER) + level));
    height = height * 0x1.ccccccp-1f / f32(g, f + F_DISTANCE);
    height = clamp(height, f32(g, 0x0C10F568u + 8u * level), f32(g, 0x0C10F56Cu + 8u * level));
    wf(g, f + RISE_RATE, height / (float)(startup << 8));
    wf(g, f + FALL_RATE, height / (float)((recovery - startup) << 8)); /* unsigned */
}

/* 0x0C0AD578: the commands that set the motion up. */
static void set_up(vf3_retail *g, uint32_t f, uint32_t other, uint32_t at)
{
    for (;;) {
        const uint32_t op = u8(g, at);
        switch (op) {
        case 0x00: finish_setup(g, f, other, at); return;
        case 0x08: finish_setup(g, f, other, at + 1u); return;
        case 0x01: w16(g, f + F_NEXT_MOTION, u16(g, at + 1u)); break;
        case 0x02:
            w16(g, f + F_STARTUP_END, u16(g, at + 1u));
            w16(g, f + F_ACTIVE_END, u16(g, at + 3u));
            w16(g, f + F_RECOVERY_END, u16(g, at + 5u));
            w8(g, f + F_PHASE, 1);
            set32(g, f + F_FLAGS, M_STARTUP);
            break;
        case 0x03:
            w16(g, f + F_JUMP_START, u16(g, at + 1u));
            w16(g, f + F_JUMP_TOP, u16(g, at + 3u));
            w16(g, f + F_JUMP_LAND, u16(g, at + 5u));
            w32(g, f + F_JUMP_HEIGHT, word(g, at + 7u));
            w8(g, f + F_JUMP_FLAGS, u8(g, at + 11u));
            w16(g, f + F_LATE_FRAME, u16(g, at + 12u));
            set_recoil_gravity(g, f, number(g, at + 14u));
            w32(g, f + 0x2268u, word(g, at + 18u));
            break;
        case 0x04: set_attack(g, f, other, at); break;
        case 0x05: /* a throw */
            w32(g, f + F_HIT_FLAGS, u16(g, at + 1u));
            w16(g, f + F_TURN, u16(g, at + 4u));
            w8(g, f + F_DAMAGE,
               (uint32_t)((int32_t)(u8(g, f + F_DRUNK) + 100u) * s8(g, at + 3u) / 100));
            w32(g, f + 0x1BC8u, u32(g, f + 0x1BC8u) + 1u);
            break;
        case 0x06:
            w16(g, f + F_JUMP_LAND, u16(g, at + 1u));
            w16(g, f + F_TURN, u16(g, at + 3u));
            w16(g, f + 0x1A5Eu, u16(g, at + 5u));
            w16(g, f + 0x226Eu, u16(g, at + 7u));
            break;
        case 0x07: w16(g, f + F_TURN, u16(g, at + 1u)); break;
        case 0x09:
            w8(g, f + 0x1A4Cu, u8(g, at + 1u));
            w8(g, f + 0x1A4Du, u8(g, at + 2u));
            w8(g, f + F_RUN_FRAMES, u8(g, at + 3u));
            set_recoil_gravity(g, f, number(g, at + 4u));
            w32(g, f + 0x1A48u, word(g, at + 8u));
            break;
        case 0x0A:
            if (!u8(g, f + F_FOLLOW_COUNT)) w32(g, f + F_FOLLOWS, at);
            w8(g, f + F_FOLLOW_COUNT, u8(g, f + F_FOLLOW_COUNT) + 1u);
            break;
        case 0x0B:
            w32(g, f + F_RANGE_BITS,
                word(g, at + 1u) ^ (u32(g, f) & S_MIRRORED ? 0x80000000u : 0u));
            w32(g, f + 0x1A6Cu, word(g, at + 5u));
            w16(g, f + F_RANGE_TIMER, u16(g, at + 9u));
            break;
        case 0x0C:
            for (uint32_t i = 0; i < 3u; ++i) w8(g, f + 0x1A65u + i, u8(g, at + 1u + i));
            break;
        case 0x0D:
            w16(g, f + 0x1A3Cu, u8(g, at + 1u));
            w16(g, f + 0x1A3Eu, u8(g, at + 2u));
            break;
        case 0x0E: set_range_damage(g, f, at); break;
        case 0x12: w32(g, f + F_RISE, word(g, at + 1u)); break;
        case 0x14: {
            const uint32_t motion = u16(g, f + F_MOTION), who = u8(g, other + F_CHARACTER);
            if ((motion == 0x436u || motion == 0xA4Eu) && !(0x02400000u << who & 0x80000000u))
                break;
            w32(g, f + 0x1A78u, word(g, at + 1u));
            w16(g, f + 0x1A74u, u16(g, at + (who == 12u ? 9u : 5u)));
            w16(g, f + 0x1A76u, u16(g, at + 7u));
            break;
        }
        case 0x16: w8(g, f + 0x2276u, u8(g, at + 1u)); break;
        default: break; /* 0x0F-0x11, 0x13, 0x15: for the computer player and the camera */
        }
        if (op > 0x16u) return; /* never in the game's file */
        at += op == 0x16u ? 2u : (uint32_t)s8(g, INSTALL_SIZES + op);
    }
}

void install_motion(vf3_retail *g, uint32_t f, uint32_t other, uint32_t motion)
{
    w16(g, f + F_NEXT_MOTION, 0);
    w16(g, f + F_TURN, 0);
    w8(g, f + F_PHASE, 0);
    w16(g, f + F_JUMP_LAND, 0);
    w32(g, f + F_RANGE_BITS, 0);
    w8(g, f + F_FOLLOW_COUNT, 0);
    w8(g, f + 0x1A65u, 0);
    w32(g, f + 0x1A80u, 0);
    w32(g, f + 0x2268u, 0);
    w8(g, f + 0x203Bu, 0);
    w8(g, f + 0x2276u, 0);
    if (!motion) return;
    const uint32_t pack = u32(g, G_PACK);
    if (!u32(g, pack + 12u * (motion - 1u))) { /* not in this pair's file: stand */
        motion = (uint32_t)s16(g, u32(g, u32(g, f + F_TABLE) + 8u));
        w32(g, f + F_ACTION, 0x01000000u);
        w16(g, f + F_MOTION, motion);
    }
    w32(g, f + F_RISE, 0);
    const uint32_t at = motion_header(g, motion);
    const uint32_t length = u16(g, pack + u32(g, pack + 12u * (motion - 1u))) & 0xFFFu;
    w16(g, f + F_ENDED_RECOVERY, u16(g, f + F_RECOVERY_END));
    w16(g, f + F_LENGTH, length);
    w16(g, f + F_ACTIVE_END, length);
    w16(g, f + F_RECOVERY_END, length);
    w32(g, f + 0x1FC4u, u32(g, f + F_HEADER));
    const uint32_t header = u32(g, at);
    w32(g, f + F_HEADER, header);
    if (header & M_TURNS) w16(g, f + F_TURN, 0x8000u);
    w32(g, f + F_FLAGS, header & ~0x400u & (header & 0x1000u ? ~0x20000u : ~0u));
    uint32_t header2 = u32(g, at + 8u);
    if ((u32(g, G_PHASE) & DEMO) && (motion == 0x40u || motion == 0x780u)) header2 |= 0x8000u;
    w32(g, f + F_HEADER2, header2);
    w32(g, f + F_FLAGS2, header2);
    w16(g, f + F_MOTION_A, u16(g, at + 4u));
    w16(g, f + F_MOTION_B, u16(g, at + 6u));
    set_up(g, f, other, at + 12u);
}

/* The motion number carries three wishes: 0x8000 plays it mirrored, 0x4000 and
 * 0x2000 start it slowly without the place the last one ended at. */
void swap_motion(vf3_retail *g, uint32_t f, uint32_t motion, int reaction)
{
    const uint32_t other = u32(g, u8(g, f + F_SIDE) ? G_PLAYER_A : G_PLAYER_B);
    uint32_t last = u32(g, f + F_FLAGS);
    w32(g, f + F_PUSH_Y, 0);
    w8(g, f + F_FOLLOW, 0);
    if (!motion) {
        w32(g, f + F_FLAGS, last & 0x16028100u);
        w16(g, f + F_MOTION, 0);
        return;
    }
    uint32_t state = (u32(g, f) & ~0x10u) | 0x00100000u;
    if (motion & 0x4000u) {
        w8(g, f + F_BLEND, 1);
        last &= 0xF9FFFBFFu;
    }
    if (last & 1u) state |= 4u;
    if (motion & 0x2000u) {
        w8(g, f + F_BLEND, 1);
        last &= 0xFBFFFBFFu;
    }
    if (last & M_TURNS)
        w16(g, f + F_ANGLE, reaction && (last & 0x20000u)
                                ? u16(g, f + F_FACE_ANGLE)
                                : u16(g, f + F_ANGLE) + u16(g, f + F_TURN));
    if (last & M_MOVES) {
        w32(g, f + F_X, u32(g, f + F_HIPS));
        w32(g, f + F_Z, u32(g, f + F_HIPS_Z));
    }
    wf(g, f + F_Y, f32(g, f + F_Y) + f32(g, f + F_RISE));
    if (last & 0x400u) state ^= S_MIRRORED;
    if (motion & 0x8000u) state ^= S_MIRRORED;
    w32(g, f, state);
    w16(g, f + F_MOTION, motion & 0x1FFFu);
    install_motion(g, f, other, motion & 0x1FFFu);
    load_track(g, f, u16(g, f + F_MOTION));
    begin_blend(g, f);

    uint32_t flags = u32(g, f + F_FLAGS);
    if (motion & 0x8000u) flags ^= 0x400u;
    if (last & M_MOVES) flags |= M_RESTART;
    if (flags & M_ATTACK) {
        w16(g, f + F_ATTACK_COUNT, u16(g, f + F_ATTACK_COUNT) + 1u);
        w32(g, f + F_RESULT, 0);
    }
    if (flags & 0x100u) {
        w16(g, f + F_ANGLE, u16(g, f + F_FACE_ANGLE));
        w32(g, f + F_RESUME, 0);
    }
    const uint32_t held = u16(g, f + 0x1BA2u);
    w16(g, f + 0x1BA2u, 0);
    if (!(u32(g, f) & S_HELPLESS) && (flags & M_ATTACK) && held) {
        w16(g, f + 0x1BA4u, held);
        w32(g, f + 0x1BA8u, u32(g, f + 0x1BACu));
    } else {
        w16(g, f + 0x1BA4u, 0);
    }
    if (flags & 0x25000u) {
        w32(g, f + 0x1BD0u, 0);
        w32(g, f + 0x1BD4u, 0);
    }
    w32(g, f + F_FLAGS, flags);
}

static void rewind_motion(vf3_retail *g, uint32_t f)
{
    if (!u8(g, f + F_RATE_LOCK)) w16(g, f + F_RATE, 0x100u);
    w16(g, f + F_FRAME, 1);
    w16(g, f + F_FRACTION, 0);
}

void start_motion(vf3_retail *g, uint32_t f, uint32_t motion)
{
    rewind_motion(g, f);
    swap_motion(g, f, motion, 0);
}

void start_reaction(vf3_retail *g, uint32_t f, uint32_t motion)
{
    rewind_motion(g, f);
    swap_motion(g, f, motion, 1);
}

/* 0x0C0AF958: another motion at the same share of its length.  The product
 * uses the new length, which start_motion has just set. */
static void start_at_share(vf3_retail *g, uint32_t f, uint32_t motion, uint32_t part, uint32_t whole)
{
    if (u32(g, f + F_HEADER) & M_ATTACK) {
        start_motion(g, f, motion);
        return;
    }
    set32(g, f + F_FLAGS, M_MOVES);
    start_motion(g, f, motion);
    w16(g, f + F_FRAME, whole ? part * u16(g, f + F_LENGTH) / whole : 0u);
}

/* The way back: as far from the start as this one is from its end. */
void blend_back(vf3_retail *g, uint32_t f, uint32_t motion)
{
    const uint32_t length = u16(g, f + F_LENGTH);
    start_at_share(g, f, motion, length - u16(g, f + F_FRAME) + 2u, length);
}

void blend_along(vf3_retail *g, uint32_t f, uint32_t motion)
{
    start_at_share(g, f, motion, u16(g, f + F_FRAME), u16(g, f + F_LENGTH));
}
