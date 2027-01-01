/* A motion as it plays: its phases, and the timed commands of MOTHEAD.BIN.
 *
 * A command is an opcode, the frame it is due, and its numbers.  A command that
 * is due runs once; the list stops at the first one that is not. */
#include "fighter_core.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

typedef struct {
    vf3_retail *g;
    uint32_t f, other;
    uint32_t frame, due, at;
    uint32_t flags; /* F_FLAGS while the commands run */
} script;

/* Bit 0 is the sign bit in the files. */
static uint32_t bit(uint32_t number) { return 0x80000000u >> (number & 31u); }

static int on_time(const script *s) { return s->frame == s->due; }
static int fighting(const script *s) { return !(u32(s->g, G_MODE) & DEMO); }
static int fighting_now(const script *s) { return fighting(s) && !(u32(s->g, G_PHASE) & DEMO); }
static uint32_t arg8(const script *s, uint32_t i) { return u8(s->g, s->at + i); }
static uint32_t arg16(const script *s, uint32_t i) { return u16(s->g, s->at + i); }
static uint32_t arg32(const script *s, uint32_t i) { return u32(s->g, s->at + i); }
static float argf(const script *s, uint32_t i) { return f32(s->g, s->at + i); }

/* Drunken Shun hits harder by as many per cent as Shun has drunk. */
static int32_t scaled(const script *s, uint32_t value)
{
    return (int32_t)(value * (u8(s->g, s->other + F_DRUNK) + 100u)) / 100;
}

/* Operation 3, 0x0C0AE318: off the ground in a direction. */
static void throw_self(script *s)
{
    vf3_retail *g = s->g;
    int32_t turn = (int32_t)arg16(s, 3u);
    if (u32(g, s->f) & S_MIRRORED) turn = -turn;
    const uint32_t angle = (uint32_t)-(turn + s16(g, s->f + F_ANGLE));
    const float along = argf(s, 5u), sine = turn_sin(angle), cosine = turn_cos(angle);
    wf(g, s->f + F_SPEED_X, sine * along);
    wf(g, s->f + F_SPEED_Y, argf(s, 9u) * f32(g, G_GRAVITY));
    wf(g, s->f + F_SPEED_Z, -(cosine * along));
    leave_ground(g, s->f, &s->flags);
}

/* Operation 4, 0x0C0AE450 */
static void step_sound(script *s)
{
    vf3_retail *g = s->g;
    uint32_t request = arg32(s, 3u);
    if (request == 0x5Fu) {
        fall_sound(g, s->f, 0);
        return;
    }
    if (request == 0x86u) {
        fall_sound(g, s->f, 1);
        return;
    }
    if (request == 0x92u && stage(g) == 6u
        && !(ground_below(g, f32(g, s->f + F_HIPS), f32(g, s->f + F_HIPS_Z), NULL) & 0x8000u))
        request = 0x84u;
    play_sound(g, request);
}

/* Operation 8, 0x0C0AE5A0: a blow of a throw. */
static void throw_damage(script *s)
{
    vf3_retail *g = s->g;
    if (s32_clock(g) <= 0) return;
    int32_t damage = scaled(s, arg8(s, 3u));
    w16(g, s->f + F_STUN_AFTER, u16(g, s->f + F_STUN_AFTER) + (uint32_t)damage);
    lose_health(g, s->f, s->other, damage);
    w8(g, s->f + 0x23A4u, u8(g, s->f + 0x23A4u) + 1u);
    if (u8(g, s->f + F_JUGGLE_HITS) || u8(g, s->f + 0x2365u))
        damage += (int32_t)u16(g, s->other + 0x224Au);
    w16(g, s->other + 0x224Au, (uint32_t)damage);
}

/* Operation 9, 0x0C0AE6E8: the voice, and the face that goes with it. */
static void speak(script *s)
{
    vf3_retail *g = s->g;
    const uint32_t line = arg8(s, 3u);
    const uint32_t lists = u8(g, 0x0C11E516u) == 3u ? 0x0C1132C8u : 0x0C10B790u;
    const uint32_t request = u32(g, u32(g, lists + 4u * line) + 4u * u8(g, s->f + F_CHARACTER));
    if (!request) return;
    const uint32_t mouth = u8(g, 0x0C10B7E4u + line);
    if (mouth) {
        w8(g, 0x0C29B930u, mouth);
        set32(g, 0x0C29B904u, bit(u8(g, s->f + F_COSTUME)));
        w32(g, 0x0C29BB64u, 1);
        w16(g, s->f + 0x2232u, u16(g, u32(g, s->f + F_TABLE) + 0x22u) + 8u);
    }
    play_sound(g, request);
}

/* Operation 11, 0x0C0AE7E0: goes on when the button was pressed meanwhile. */
static void wait_for_button(script *s)
{
    vf3_retail *g = s->g;
    const uint32_t f = s->f, since = u8(g, f + F_SINCE);
    uint32_t at = u8(g, f + F_HISTORY_END);
    if (at == since) return;
    const uint32_t buttons = arg16(s, 6u);
    for (;;) {
        at = (at - 1u) & 63u;
        const uint32_t pressed = u8(g, f + F_HISTORY + 4u * at + 2u);
        if (!buttons || (pressed & 15u & buttons) == buttons) break;
        if ((pressed & 4u) || at == since) return;
    }
    const uint32_t which = arg8(s, 3u);
    uint32_t stick = arg16(s, 4u);
    const int right = (u32(g, f) & 0x40000000u) != 0;
    const uint32_t towards = right ? 0x80u : 0x40u, away = right ? 0x40u : 0x80u;
    const uint32_t held = u8(g, f + F_HISTORY + 4u * at) & 0xF0u;
    if (which) {
        const uint32_t wanted = which == 0x17u ? towards : which == 0x16u ? away : 1u << (which & 31u);
        if (!(held & wanted)) return;
    } else if (stick) {
        if (stick & 0x100u) stick |= towards;
        if (stick & 0x200u) stick |= away;
        if (held != (stick & 0xFFu)) return;
    }
    w8(g, f + F_FOLLOW, 0x1F);
    w32(g, f + F_FOLLOW_MOTION, arg16(s, 8u));
    const uint32_t next = (at + 1u) & 63u;
    w8(g, f + F_LATEST, next);
    w8(g, f + F_SINCE, next);
    w8(g, f + F_SINCE + 1u, next);
    w8(g, f + F_SINCE + 2u, next);
}

/* Operation 17, 0x0C0AEA5C: the face, unless one is already speaking. */
static void show_face(script *s)
{
    vf3_retail *g = s->g;
    const uint32_t which = arg8(s, 3u), table = u32(g, s->f + F_TABLE);
    uint32_t face = u16(g, table + 0x22u);
    if (which >= 10u && which <= 13u) {
        /* the other three read the record itself, a slip of the original */
        if (u8(g, s->f + F_CHARACTER) != 3u || !(u32(g, 0x0C29B8FCu) & 0x10000000u))
            face = u16(g, s->f + 0x2Au + 2u * (which - 10u));
    } else if (which == 8u) {
        face = u16(g, table + 0x28u);
    }
    if (!u32(g, 0x0C29BB64u)) w16(g, s->f + 0x2232u, face);
}

/* Operation 19, 0x0C0AEB74: a hand opens or closes. */
static void shape_hand(script *s)
{
    vf3_retail *g = s->g;
    enum { LEFT = 0x20C8, RIGHT = 0x217C, NOW = 104, JOINTS = 26 };
    const int mirrored = (u32(g, s->f) & S_MIRRORED) != 0;
    const uint32_t hand = s->f + ((arg8(s, 3u) != 0u) == mirrored ? RIGHT : LEFT);
    const uint32_t shape = arg8(s, 4u), frames = arg16(s, 5u);
    for (uint32_t i = 0; i < 2u * JOINTS; i += 2u) w16(g, hand + i, u16(g, hand + NOW + i));
    wf(g, hand + 0xA0u, 1.0f / (float)frames);
    w32(g, hand + 0x9Cu, 0);
    const uint32_t to = hand + 52u;
    if (shape >= 32u) {
        const uint32_t pose = u32(g, 0x0C0FB950u + 4u * (shape - 32u));
        for (uint32_t i = 0; i < 2u * JOINTS; i += 2u) w16(g, to + i, u16(g, pose + i));
        return;
    }
    const int32_t part = (int32_t)((float)shape / 31.0f * 16384.0f);
    const uint32_t open = u32(g, hand + 0xACu), closed = u32(g, hand + 0xB0u);
    for (uint32_t i = 0; i < 2u * JOINTS; i += 2u)
        w16(g, to + i,
            (uint32_t)(((0x4000 - part) * s16(g, open + i) + part * s16(g, closed + i)) >> 14));
}

/* Operation 25, 0x0C0AED34: runs for the wall nearest to the other fighter. */
static void head_for_wall(script *s)
{
    vf3_retail *g = s->g;
    const uint32_t how = arg8(s, 7u), back = how & 0x10u;
    if (how & 6u) w8(g, s->f + 0x1A4Fu, back ? 1u : 0u);
    else if (f32(g, s->f + F_DISTANCE) == 0.0f) return;
    const wall_point wall = fighter_wall(g, s->other);
    const uint32_t angle = (uint32_t)wall.angle ^ (back ? 0x8000u : 0u);
    w16(g, s->f + F_ANGLE, 0x8000u - angle);
    const float rate = 1.0f / argf(s, 3u);
    wf(g, s->f + F_SPEED_X, rate * (wall.x - f32(g, s->other + F_X)));
    wf(g, s->f + F_SPEED_Z, rate * (-f32(g, s->other + F_Z) - wall.z));
}

/* Operation 33, 0x0C0AF198: a throw that connects while the move plays. */
static void grab(script *s)
{
    vf3_retail *g = s->g;
    const uint32_t f = s->f, when = arg8(s, 3u);
    const float reach = argf(s, 8u);
    if (!(when & 0x80u)) clear32(g, f + F_FLAGS2, 0x01000000u);
    const uint32_t range = u32(g, f + F_RANGE);
    if (!(range << (when & 31u) & 0x80000000u) || (u32(g, s->other) & S_KO)) return;
    if (reach != 0.0f && f32(g, f + F_DISTANCE) > reach) return;
    const uint32_t high = range & 0x04000000u, side = range & 0x02000000u;
    uint32_t request = arg32(s, 4u);
    switch (request & 0xFFFFu) {
    case 0x2B9: case 0x2C5: request = high ? 0x0C0002C5u : 0x0C0002B9u; break;
    case 0x2BD: case 0x2C0: request = high ? 0x0C0002C0u : 0x0C0002BDu; break;
    default: break;
    }
    switch (u16(g, f + F_MOTION)) {
    case 0xB65: if (high || !side) return; break;
    case 0xB66: if (high || side) return; break;
    case 0xB67: if (!high || !side) return; break;
    case 0xB68: if (!high || !side) return; break;
    default: break;
    }
    w32(g, f + F_REQUEST, request);
}

/* Operation 41, 0x0C0AF554: the head turns. */
static void turn_head(script *s)
{
    vf3_retail *g = s->g;
    const uint32_t f = s->f, how = arg8(s, 5u);
    uint32_t now = how;
    if (how == 1u || how == 5u) {
        uint32_t across = arg16(s, 6u), up = arg16(s, 8u);
        if (how == 5u) {
            up -= u16(g, f + 0x2044u);
            across -= u16(g, f + 0x2046u);
        }
        w16(g, f + 0x2042u, across);
        w16(g, f + 0x2040u, up);
        w16(g, f + 0x203Eu, arg16(s, 3u));
        w8(g, f + 0x203Du, how);
        now = 5u;
    }
    w8(g, f + 0x203Cu, now);
}

/* Operation 43, 0x0C0AF608: spills what the other one has drunk. */
static void sober_up(script *s)
{
    vf3_retail *g = s->g;
    const int32_t of = (int8_t)arg8(s, 3u);
    if (of && !(u32(g, s->f + F_RESULT) << (of & 31) & 0x80000000u)) return;
    const int32_t drunk = (int32_t)u8(g, s->other + F_DRUNK);
    int32_t lost = drunk * (int32_t)arg8(s, 4u) / 10;
    if (lost < 1) lost = 1;
    w8(g, s->other + F_DRUNK, drunk > lost ? (uint32_t)(drunk - lost) : 0u);
}

/* Returns the command's size, 0 at the end of the list. */
static uint32_t run_command(script *s)
{
    vf3_retail *g = s->g;
    const uint32_t f = s->f;
    switch (arg8(s, 0)) {
    case 0x01: s->flags ^= 0x400u; return 3;
    case 0x02: /* gets up */
        w32(g, f + F_NEXT_REQUEST, 0x0B000000u);
        w16(g, f + F_STUN, 0);
        w16(g, f + F_STUN_AFTER, 0);
        return 3;
    case 0x03: if (on_time(s) && fighting_now(s)) throw_self(s); return 13;
    case 0x04: if (on_time(s) && fighting(s)) step_sound(s); return 7;
    case 0x05: s->flags |= bit(arg8(s, 3u)); return 4;
    case 0x06: s->flags &= ~bit(arg8(s, 3u)); return 4;
    case 0x07: s->flags ^= bit(arg8(s, 3u)); return 4;
    case 0x08: throw_damage(s); return 4;
    case 0x09: if (on_time(s) && fighting(s)) speak(s); return 4;
    case 0x0A: return 11;
    case 0x0B: wait_for_button(s); return 10;
    case 0x0C: return 7;
    case 0x0D: clear32(g, f + F_FLAGS, bit(arg8(s, 3u))); return 4;
    case 0x0E: s->flags = (s->flags & ~0x10u) | (arg8(s, 3u) ? 0u : 0x10u); return 4;
    case 0x0F: if (on_time(s)) w32(g, u32(g, G_VIEW) + 0x484u, arg32(s, 3u)); return 7;
    case 0x10: /* takes a drink */
        if (on_time(s) && !(u32(g, G_PHASE) & DEMO) && s32_clock(g) > 0) {
            const int32_t drunk = (int32_t)u8(g, f + F_DRUNK) + (int8_t)arg8(s, 3u);
            w8(g, f + F_DRUNK, (uint32_t)(drunk > 40 ? 40 : drunk));
        }
        return 4;
    case 0x11: show_face(s); return 4;
    case 0x12: w32(g, f, (u32(g, f) & ~0x10u) | (arg8(s, 3u) == 1u ? 0x10u : 0u)); return 4;
    case 0x13: shape_hand(s); return 7;
    case 0x14: /* how long the stun lasts */
        if ((!(u32(g, f + F_FLAGS2) & 4u) && !(u32(g, f + F_HEADER) & M_ATTACK))
            || u8(g, f + F_HIT_CLASS) == 4u || !(u32(g, f + F_RESULT) & 2u)) {
            w16(g, f + F_STUN, arg16(s, 3u));
            w16(g, f + F_STUN_AFTER, 0);
        }
        return 5;
    case 0x15: return 7;
    case 0x16: return 4;
    case 0x17: {
        const uint32_t turn = arg16(s, 3u);
        w16(g, f + F_TURN, u32(g, f) & S_MIRRORED ? 0u - turn : turn);
        s->flags |= M_TURNS;
        return 5;
    }
    case 0x18: return 6;
    case 0x19: if (fighting_now(s)) head_for_wall(s); return 28;
    case 0x1A:
        w32(g, f + F_SPEED_Z, 0);
        w32(g, f + F_SPEED_X, 0);
        return 3;
    case 0x1B: set32(g, f + F_FLAGS2, bit(arg8(s, 3u))); return 4;
    case 0x1C: clear32(g, f + F_FLAGS2, bit(arg8(s, 3u))); return 4;
    case 0x1D: case 0x1E: return 4;
    case 0x1F:
        if (arg8(s, 3u)) clear32(g, f + F_FLAGS2, 0x02000000u);
        else set32(g, f + F_FLAGS2, 0x02000000u);
        return 4;
    case 0x20:
        if (on_time(s) && fighting(s))
            play_sound(g, arg8(s, 3u) ? arg32(s, 4u) : u32(g, 0x0C10F27Cu + 4u * stage(g)));
        return 8;
    case 0x21: grab(s); return 12;
    case 0x22: /* 0x0C0AF37C: the root moves under the hips, as a turn by nothing */
        if (fighting_now(s)) {
            const float none = turn_sin(0), all = turn_cos(0);
            const float x = f32(g, f + F_HIPS), z = f32(g, f + F_HIPS_Z);
            const float dx = all * (x - f32(g, f + F_X)) + none * (z - f32(g, f + F_Z));
            const float dz = none * dx;
            wf(g, f + F_X, x - dx);
            wf(g, f + F_Z, z - (all * dz - dz));
        }
        return 5;
    case 0x23: case 0x24: w16(g, f + F_STUN_AFTER, (uint32_t)scaled(s, arg16(s, 3u))); return 5;
    case 0x25: set32(g, f + 0x159Cu, bit(arg8(s, 3u))); return 4;
    case 0x26: clear32(g, f + 0x159Cu, bit(arg8(s, 3u))); return 4;
    case 0x27:
        set32(g, f + 0x159Cu, bit(arg8(s, 3u)));
        w16(g, f + 0x1562u, arg16(s, 4u));
        w8(g, f + 0x1561u, arg8(s, 6u));
        return 7;
    case 0x28: return 7;
    case 0x29: turn_head(s); return 10;
    case 0x2A: return 5;
    case 0x2B:
        if (on_time(s) && !(u32(g, G_PHASE) & DEMO) && s32_clock(g) > 0) sober_up(s);
        return 5;
    case 0x2C: w8(g, f + F_RING_STATE, u8(g, f + F_RING_STATE) | 4u); return 3;
    case 0x2D: w16(g, f + 0x15A6u, arg16(s, 3u)); return 5;
    default: return 0;
    }
}

/* 0x0C0AF728: what the commands left to do. */
static void finish_commands(script *s)
{
    vf3_retail *g = s->g;
    const uint32_t f = s->f;
    w32(g, f + F_SCRIPT, s->at);
    if (s->flags & 0x800u) {
        s->flags &= ~0x800u;
        if (fighting_now(s)) w16(g, f + F_ANGLE, u16(g, f + F_ANGLE) + 0x8000u);
    }
    if (u32(g, f + F_HEADER) & M_RESTART) s->flags |= M_MOVES;
    if (s->flags & M_RESTART) { /* the new motion starts where the last one stood */
        s->flags &= ~M_RESTART;
        float x = f32(g, f + 0x1D04u), z = f32(g, f + 0x1D0Cu);
        turn_pair(u16(g, f + F_ANGLE), &x, &z);
        wf(g, f + F_X, f32(g, f + F_HIPS) - x);
        wf(g, f + F_Z, f32(g, f + F_HIPS_Z) - z);
    }
    if (u32(g, f) & 0x00080000u) {
        clear32(g, f, 0x00080000u);
        s->flags |= M_BUSY;
    }
    w32(g, f + F_FLAGS, s->flags);
}

static void run_commands(script *s)
{
    while (arg8(s, 0)) {
        s->due = arg16(s, 1u);
        if (s->frame < s->due) break;
        const uint32_t size = run_command(s);
        if (!size) break;
        s->at += size;
    }
    finish_commands(s);
}

/* 1 startup, 2 active, 3 recovery, 4 over. */
static void next_phase(script *s)
{
    vf3_retail *g = s->g;
    const uint32_t f = s->f;
    uint32_t phase = u8(g, f + F_PHASE);
    if (!phase) return;
    if (phase == 1u && u16(g, f + F_STARTUP_END) <= s->frame) {
        phase = 2;
        s->flags &= ~M_STARTUP;
    }
    if (phase == 2u && u16(g, f + F_ACTIVE_END) <= s->frame) {
        phase = 3;
        clear32(g, f + F_FLAGS2, 0x20480000u);
        s->flags = (s->flags & ~(s->flags & 0x2000u ? 0x00800008u : 0x00808008u)) | M_RECOVERY;
        if (u32(g, f + 0x1BD0u)) w32(g, f + F_NEXT_REQUEST, u32(g, f + 0x1BD0u));
    }
    if (phase >= 3u) {
        const int32_t late = s16(g, f + F_LATE_FRAME);
        if ((s->flags & 0x08080000u) == 0x08080000u && late && (uint32_t)late <= s->frame)
            s->flags &= ~M_BUSY;
        if (u16(g, f + F_RECOVERY_END) <= s->frame) {
            clear32(g, f + F_FLAGS2, 0x00040000u);
            s->flags &= 0x7FF7FFFFu;
            ++phase;
            if (u32(g, f + 0x1BD4u)) w32(g, f + F_NEXT_REQUEST, u32(g, f + 0x1BD4u));
        }
    }
    w8(g, f + F_PHASE, phase);
}

/* 0x0C0AA610: one of eight idle motions. */
uint32_t idle_choice(const vf3_retail *g, uint32_t f, uint32_t other)
{
    const uint32_t pick = u32(g, G_CLOCK) + u8(g, f + F_SIDE) + u16(g, other + F_MOTION);
    return u16(g, 0x0C102D6Cu + 2u * (pick & 7u));
}

void play_motion(vf3_retail *g, uint32_t f, uint32_t other)
{
    if (u16(g, f + F_LENGTH) < u16(g, f + F_FRAME)) {
        uint32_t next = u16(g, f + F_NEXT_MOTION);
        if (next == 0x7FFFu) { /* again */
            w32(g, f + F_SCRIPT, u32(g, f + F_SCRIPT_START));
            w8(g, f + F_BLEND + 1u, (u8(g, f + F_BLEND + 1u) & 3u) | 0x10u);
            w8(g, f + F_BLEND + 2u, 0);
            w16(g, f + F_FRAME, 1);
            w16(g, f + F_FRACTION, 0);
            sample_pose(g, f, 0x100);
        } else {
            if (next == 0x7FFEu) next = idle_choice(g, f, other);
            if (!next) return;
            start_motion(g, f, next);
        }
    } else {
        sample_pose(g, f, track_time(g, f));
    }
    script s = { .g = g, .f = f, .other = other, .frame = u16(g, f + F_FRAME),
                 .flags = u32(g, f + F_FLAGS) };
    next_phase(&s);
    s.at = u32(g, f + F_SCRIPT);
    run_commands(&s);
}
