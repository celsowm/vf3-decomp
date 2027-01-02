/* What the fighter does.  The command interpreter, a hit or the action itself
 * asks for something with a request, whose top byte is its kind; once accepted
 * it becomes the action, and the action's handler runs every frame and picks
 * the motions.  Kinds that end in "stance" are offsets into the character's
 * table of basic motions. */
#include "fighter_core.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

enum {
    DO_MOTION = 0x01000000, DO_CROUCH = 0x02000000, DO_FORWARD = 0x03000000,
    DO_RISE = 0x0B000000, DO_THROW = 0x0C000000, DO_THROWN = 0x0D000000,
    DO_OFF_EDGE = 0x1D000000,
    BACK_TURNED = 0x80000000, /* in F_RANGE */
    FACE_DOWN = 0x00100000,   /* in F_FLAGS of a motion on the ground */
    HARD_LANDING = 0xF18C8100 /* in F_CONTACTS */
};

static uint32_t motion_of(uint32_t request) { return request & 0xFFFFu; }
static int over(const vf3_retail *g, uint32_t f) { return u16(g, f + F_LENGTH) <= u16(g, f + F_FRAME); }

static uint32_t set_step(vf3_retail *g, uint32_t f, uint32_t step)
{
    w8(g, f + F_STEP, step);
    return step;
}

static void lift(vf3_retail *g, uint32_t f)
{
    uint32_t flags = u32(g, f + F_FLAGS);
    leave_ground(g, f, &flags);
    w32(g, f + F_FLAGS, flags);
}

static void stop_sliding(vf3_retail *g, uint32_t f)
{
    w32(g, f + F_PUSH_X, 0);
    w32(g, f + F_PUSH_Z, 0);
}

/* Counts the stun down and returns what is left. */
static int32_t wear_off(vf3_retail *g, uint32_t f)
{
    int32_t left = s16(g, f + F_STUN) - 1;
    if (left < 0) left = 0;
    w16(g, f + F_STUN, (uint32_t)left);
    return left;
}

/* ---- between the two fighters, 0x0C0A9C3C ---- */

/* 0x0C0A9E60: this frame's request, after what was decided earlier. */
static void settle_request(vf3_retail *g, uint32_t f)
{
    const uint32_t next = u32(g, f + F_NEXT_REQUEST);
    if (next) {
        w32(g, f + F_REQUEST, next);
        w32(g, f + 0x1BD0u, 0);
        w32(g, f + 0x1BD4u, 0);
        w32(g, f + F_QUEUED, 0);
        return;
    }
    const uint32_t queued = u32(g, f + F_QUEUED), request = u32(g, f + F_REQUEST);
    const uint32_t kind = request >> 24;
    if (queued && s16(g, f + F_QUEUED_FRAME) <= (int32_t)u16(g, f + F_FRAME)) {
        w32(g, f + F_REQUEST, queued);
        w32(g, f + F_QUEUED, 0);
    } else if (kind == 0x17u) { /* a throw that waits for its frame */
        const uint32_t at = motion_command(g, motion_of(request), 15u);
        w16(g, f + F_QUEUED_FRAME, packed16(g, at + 1u) - 1u);
        w32(g, f + F_QUEUED, request);
        w32(g, f + F_REQUEST, 0);
    } else if (kind == 0x1Bu) { /* hurries the motion on */
        const uint32_t time = (u16(g, f + F_FRAME) << 16 | u16(g, f + F_FRACTION))
                            + u16(g, f + F_RATE) * 0x300u;
        const uint32_t last = u16(g, f + F_RECOVERY_END) - 1u;
        w16(g, f + F_FRACTION, time);
        w16(g, f + F_FRAME, time >> 16 < last ? time >> 16 : last);
        w32(g, f + F_REQUEST, 0);
    } else if ((u32(g, f) & S_HELPLESS) && kind != 0x0Bu) {
        w32(g, f + F_REQUEST, 0);
    } else if (request) {
        w32(g, f + F_QUEUED, 0);
    }
}

/* A throw that the other one may still escape: returns whether it waits. */
static int begin_grab(vf3_retail *g, uint32_t f, uint32_t other)
{
    start_motion(g, f, motion_of(u32(g, f + F_REQUEST)));
    w16(g, f + F_THROW_MOTION, u16(g, other + F_MOTION));
    const int32_t frames = (int16_t)(u16(g, other + F_STARTUP_END) - u16(g, f + 0x1A3Eu));
    w16(g, f + F_THROW_FRAMES, (uint32_t)frames);
    const uint32_t side = u32(g, f) & 0x00200000u ? u32(g, f) | S_MIRRORED : 0u;
    uint32_t request = u32(g, f + F_HIT_FLAGS) + DO_THROWN;
    request = (side ^ u32(g, other)) & S_MIRRORED ? request | 0x8000u : request & ~0x8000u;
    const int32_t frame = (int16_t)(frames - 1);
    if (frame <= (int32_t)u16(g, other + F_FRAME)) {
        w32(g, other + F_REQUEST, request);
        return 0;
    }
    w32(g, other + F_QUEUED, request);
    w16(g, other + F_QUEUED_FRAME, (uint32_t)frame);
    return 1;
}

static void arbitrate_requests(vf3_retail *g, uint32_t a, uint32_t b)
{
    const uint32_t kind_a = u8(g, a + F_REQUEST + 3u), kind_b = u8(g, b + F_REQUEST + 3u);
    if (u8(g, a + F_NEXT_REQUEST + 3u) == 0x0Cu || u8(g, b + F_NEXT_REQUEST + 3u) == 0x0Cu) return;
    if (kind_a == 0x1Au || kind_b == 0x1Au) { /* struck before the throw began */
        const uint32_t f = kind_a == 0x1Au ? b : a, doing = u8(g, f + F_ACTION_KIND);
        if (doing == 0x16u || doing == 0x14u) {
            w32(g, f + F_REQUEST, DO_MOTION);
            clear32(g, f + F_FLAGS, M_BUSY);
            return;
        }
    }
    if (kind_a == 0x16u) {
        if (!begin_grab(g, a, b)) return;
    } else if (kind_b == 0x16u) {
        if (!begin_grab(g, b, a)) return;
    }
    uint32_t f = a, other = b;
    if (kind_a == 0x17u || kind_b == 0x17u) {
        if (kind_a != 0x17u) { f = b; other = a; }
        w8(g, f + F_REQUEST + 3u, 0x0Cu);
    } else if (kind_a == 0x0Cu) {
        if (kind_b == 0x0Cu && (u32(g, 0x0C1FD758u) & 1u)) { f = b; other = a; }
    } else if (kind_b == 0x0Cu) {
        f = b;
        other = a;
    } else {
        return;
    }
    const uint32_t at = motion_command(g, motion_of(u32(g, f + F_REQUEST)), 5u);
    const uint32_t motion = packed16(g, at + (u32(g, f + F_RANGE) & 0x08000000u ? 6u : 1u));
    w32(g, other + F_REQUEST, motion + DO_THROWN);
    w8(g, other + F_DAMAGE, u8(g, at + 3u) * (u8(g, f + F_DRUNK) + 100u) / 100u);
    const uint32_t flags = u32(g, f + F_FLAGS), flip = flags & 0x400u ? S_MIRRORED : 0u;
    clear32(g, other + F_FLAGS, 0x400u);
    if ((u32(g, f) ^ flip) & S_MIRRORED) set32(g, other, S_MIRRORED);
    else clear32(g, other, S_MIRRORED);
}

void arbitrate(vf3_retail *g, uint32_t a, uint32_t b)
{
    settle_request(g, a);
    settle_request(g, b);
    arbitrate_requests(g, a, b);
    w32(g, a + F_NEXT_REQUEST, 0);
    w32(g, b + F_NEXT_REQUEST, 0);
}

/* ---- requests, by kind: 0x0C10F438 ---- */

static void accept(vf3_retail *g, uint32_t f, uint32_t request)
{
    w32(g, f + F_ACTION, request);
    w8(g, f + F_STEP, 0);
    w16(g, f + F_COUNT, 0);
}

static void accept_motion(vf3_retail *g, uint32_t f, uint32_t request, uint32_t motion)
{
    start_motion(g, f, motion);
    w32(g, f + F_ACTION, request);
}

/* Some motions let nothing in, others not while they are busy. */
static int locked(const vf3_retail *g, uint32_t f, uint32_t flags2_a, uint32_t flags2_b)
{
    return (u32(g, f + flags2_a) & 0x400u)
        || (u32(g, f + flags2_b) << 18 & u32(g, f + F_FLAGS) & M_BUSY);
}

/* A little hop aside, 0x0C0AA00A: again only when the last one has worn off. */
static void hop(vf3_retail *g, uint32_t f, uint32_t request)
{
    const int32_t wait = s16(g, f + 0x2244u);
    if (locked(g, f, F_HEADER2, F_HEADER2)) return;
    uint32_t motion = stance(g, f, 0x28);
    if (wait >= 1) {
        if (u32(g, f + F_RANGE) & BACK_TURNED) return;
        motion = stance(g, f, 0x2A);
        if ((motion == u16(g, f + F_MOTION) && wait >= 11) || wait >= 17) return;
    }
    w16(g, f + 0x2244u, 0x22);
    w16(g, f + 0x2246u, 0x22);
    accept_motion(g, f, request, motion);
}

/* A jump or a hop, 0x0C0AA1EC.  0x10000 and 0x20000 say which way, 0x40000 a
 * high one, 0x80000 a kick at a set frame, 0x100000 one that aims. */
static void leap(vf3_retail *g, uint32_t f, uint32_t other, uint32_t request, uint32_t doing)
{
    enum { FORWARD = 0x10000, BACKWARD = 0x20000, HIGH = 0x40000, LATE = 0x80000, AIMED = 0x100000 };
    int again = 0;
    if (doing == 7u && (u32(g, f + F_FLAGS) & 0x80000u)) {
        if (u8(g, f + F_STEP)) { /* in the air already */
            if (!motion_of(request)) return;
            if (!(request & LATE)) start_motion(g, f, motion_of(request));
            else w16(g, f + F_RUN_KEY, u16(g, motion_command(g, motion_of(request), 3u) + 5u));
            w32(g, f + F_ACTION, request);
            return;
        }
        again = 1;
        request |= u32(g, f + F_ACTION) & (FORWARD | BACKWARD | HIGH);
    } else {
        w16(g, f + F_MOTION, 0);
        w8(g, f + F_STEP, 0);
        wf(g, f + F_RUN_SIDE, request & FORWARD ? 1.0f : request & BACKWARD ? -1.0f : 0.0f);
    }
    const uint32_t table = u32(g, f + F_TABLE);
    w8(g, f + F_RUN_FRAMES, request & HIGH ? u8(g, table + 0x21u) * 3u >> 2 : u8(g, table + 0x20u));
    uint32_t motion = motion_of(request);
    if (!motion || !packed16(g, motion_command(g, motion, 3u) + 1u))
        motion = stance(g, f, !(request & HIGH) ? 0x48u : request & BACKWARD ? 0x50u : 0x4Eu);
    if (motion != u16(g, f + F_MOTION)) {
        const uint32_t frame = u16(g, f + F_FRAME);
        start_motion(g, f, motion);
        if (!(u32(g, f + F_FLAGS) & 0x80000u)) {
            w8(g, f + F_STEP, 1);
            w32(g, f + F_ACTION, motion_of(request));
            return;
        }
        if (again) {
            const uint32_t start = u16(g, f + F_JUMP_START);
            w16(g, f + F_FRAME, start < frame ? start : frame);
        }
    }
    if (request & AIMED) { /* at a part of the other one's body */
        const uint32_t part = other + 0x180u + u8(g, f + 0x1A4Du) * 0x40u;
        for (uint32_t i = 0; i < 12u; i += 4u) w32(g, f + 0x1A50u + i, u32(g, part + 0x30u + i));
    }
    if (request & LATE)
        w16(g, f + F_RUN_KEY, u16(g, motion_command(g, motion_of(request), 3u) + 5u));
    w32(g, f + F_ACTION, request);
}

void take_request(vf3_retail *g, uint32_t f, uint32_t other)
{
    const uint32_t request = u32(g, f + F_REQUEST), kind = request >> 24;
    const uint32_t doing = u8(g, f + F_ACTION_KIND);
    switch (request ? kind : ~0u) {
    case 0x01:
        if (doing != 0x18u && !(u32(g, f + F_HEADER2) & 0x400u)) accept(g, f, request);
        break;
    case 0x02: case 0x03: case 0x04: case 0x05: case 0x06:
        if (doing != 0x18u && !locked(g, f, F_HEADER2, F_FLAGS2)) accept(g, f, request);
        break;
    case 0x07: leap(g, f, other, request, doing); break;
    case 0x08: case 0x09: case 0x0F:
        if (!locked(g, f, F_FLAGS2, F_FLAGS2)) accept(g, f, request);
        break;
    case 0x0B: /* on the ground; the low bit counts the presses */
        if (doing == 0x0Bu) w16(g, f + F_TAPS, u16(g, f + F_TAPS) + (request & 1u));
        else w8(g, f + F_STEP, 0);
        w32(g, f + F_ACTION, request);
        break;
    case 0x10:
        if (!locked(g, f, F_HEADER2, F_HEADER2) && s16(g, f + 0x2248u) < 1 && kind != doing) {
            w16(g, f + 0x2248u, 0x10);
            w16(g, f + 0x2244u, 0x20);
            accept(g, f, request);
        }
        break;
    case 0x11: hop(g, f, request); break;
    case 0x12: if (kind != doing) accept_motion(g, f, request, stance(g, f, 0x2C)); break;
    case 0x13: if (kind != doing) accept_motion(g, f, request, stance(g, f, 0x2E)); break;
    case 0x18:
        if (u16(g, f + F_SEEN_ATTACK) != u16(g, other + F_ATTACK_COUNT)) accept(g, f, request);
        break;
    case 0x19:
        if (follow_up(g, f, motion_of(request))) w8(g, f + F_FOLLOW, request);
        break;
    case 0x1C: case 0x1D: /* over the edge of the ring */
        if (kind != doing) {
            const uint32_t step = u8(g, f + F_RING_STATE) & 0x80u ? 2u : 0u;
            w32(g, f + F_ACTION, request);
            w8(g, f + F_STEP, step);
            w16(g, f + F_COUNT, step);
            w8(g, f + F_RING_STATE, u8(g, f + F_RING_STATE) & 0xFBu);
            stop_sliding(g, f);
            w32(g, f + F_PUSH_Y, 0);
        }
        break;
    case ~0u: break;
    default: if (kind <= 0x1Bu) accept(g, f, request); break;
    }
    w32(g, f + F_REQUEST, 0);
}

/* ---- actions, by kind: 0x0C10F4B0 ---- */

static uint32_t stand_of(const vf3_retail *g, uint32_t f, uint32_t other)
{
    return u8(g, f + F_CHARACTER) == 8u ? idle_choice(g, f, other) : stance(g, f, 0);
}

/* 0x0C0AA7A2: a step back ends as the blow arrives. */
static void keep_up(vf3_retail *g, uint32_t f, uint32_t other)
{
    if (!(u32(g, other + F_FLAGS) & M_ATTACK)) return;
    const int32_t left = (int32_t)(u16(g, other + F_STARTUP_END) - u16(g, other + F_FRAME)
                                   + u8(g, f + F_SIDE));
    int32_t frame = (int32_t)u16(g, f + F_LENGTH);
    if (left > 1) {
        const int32_t now = (int32_t)u16(g, f + F_FRAME);
        frame = (frame - now) / left + now;
    }
    w16(g, f + F_FRAME, (uint32_t)frame);
}

/* Motions whose F_MOTION_A has 0x80 are on the way in or out of a stance. */
static int passing(const vf3_retail *g, uint32_t f) { return (u16(g, f + F_MOTION_A) & 0x80u) != 0; }

/* 1, 0x0C0AA4EA */
static void stand(vf3_retail *g, uint32_t f, uint32_t other)
{
    const uint32_t flags = u32(g, f + F_FLAGS), header = u32(g, f + F_HEADER);
    if (flags & M_CROUCH) {
        if (passing(g, f)) start_motion(g, f, stance(g, f, 4));
        else blend_back(g, f, stance(g, f, 4));
        return;
    }
    if (flags & 0x400000u) return;
    if (!(u32(g, f) & S_LAST)) {
        if (u16(g, f + F_MOTION) == stance(g, f, 4)) return;
        if (passing(g, f)) {
            blend_along(g, f, stance(g, f, header & M_ATTACK ? 0u : 4u));
            return;
        }
        if (header & 0x40000u) {
            if (flags & M_STARTUP) blend_back(g, f, stance(g, f, 0x1A));
            else start_motion(g, f, stance(g, f, 0x1A));
            return;
        }
        if (flags & M_RECOVERY) return;
    }
    start_motion(g, f, stand_of(g, f, other));
}

/* 2, 0x0C0AA632 */
static void crouch(vf3_retail *g, uint32_t f, uint32_t other)
{
    const uint32_t flags = u32(g, f + F_FLAGS), header = u32(g, f + F_HEADER);
    if (!(flags & M_CROUCH)) {
        if (passing(g, f)) blend_back(g, f, stance(g, f, 10));
        else start_motion(g, f, stance(g, f, 10));
        keep_up(g, f, other);
        return;
    }
    if (flags & 0x400000u) return;
    if (!(u32(g, f) & S_LAST)) {
        if (u16(g, f + F_MOTION) == stance(g, f, 10) || !passing(g, f)) {
            if (u16(g, f + F_MOTION) != stance(g, f, 10))
                blend_along(g, f, stance(g, f, header & M_ATTACK ? 2u : 10u));
            keep_up(g, f, other);
            return;
        }
        if (header & 0x40000u) {
            if (flags & M_STARTUP) blend_back(g, f, stance(g, f, 0x1E));
            else start_motion(g, f, stance(g, f, 0x1E));
            return;
        }
        if (flags & M_RECOVERY) return;
    }
    start_motion(g, f, stance(g, f, 2));
}

/* Walks start on the other foot when the last step ended on this one. */
static uint32_t stepped(const vf3_retail *g, uint32_t f, uint32_t at, uint32_t other_foot)
{
    const int swap = u8(g, f + F_CHARACTER) != 1u && (u32(g, f) & 0x00200000u);
    return stance(g, f, swap ? other_foot : at);
}

/* 3, 0x0C0AA7EC, and 4, 0x0C0AA8F2: a step forward, a step back. */
static void walk(vf3_retail *g, uint32_t f, int back)
{
    const uint32_t flags = u32(g, f + F_FLAGS);
    const int ended = (u32(g, f) & S_ENDED) != 0;
    if (flags & M_CROUCH) {
        const uint32_t motion = back ? stepped(g, f, 8, 0x12) : stepped(g, f, 6, 0x10);
        if (passing(g, f)) start_motion(g, f, motion);
        else blend_back(g, f, back ? stance(g, f, 8) : motion);
        return;
    }
    if ((flags & 0x200000u) && !(flags & 0x100000u) == !back) {
        const uint32_t first = back ? 0x3Cu : 0x38u;
        if (ended) start_motion(g, f, stance(g, f, flags & M_STARTUP ? first : first + 2u));
        return;
    }
    if (!ended && passing(g, f) && !(u32(g, f + F_HEADER) & M_ATTACK)) {
        blend_along(g, f, back ? stance(g, f, 8)
                               : stance(g, f, u32(g, f) & 0x00200000u ? 0x10u : 6u));
        return;
    }
    start_motion(g, f, back ? stepped(g, f, 0x3C, 0x36) : stepped(g, f, 0x38, 0x34));
}

/* 5, 0x0C0AA9EA, and 6, 0x0C0AAAEE: the same while crouching. */
static void creep(vf3_retail *g, uint32_t f, uint32_t other, int back)
{
    const uint32_t flags = u32(g, f + F_FLAGS);
    const uint32_t enter = back ? 0x0Eu : 0x0Cu, step = back ? 0x44u : 0x40u;
    const int ended = (u32(g, f) & S_ENDED) != 0;
    if (!(flags & M_CROUCH)) {
        if (passing(g, f)) blend_back(g, f, stance(g, f, enter));
        else start_motion(g, f, stepped(g, f, enter, back ? 0x16 : 0x14));
    } else if ((flags & 0x200000u) && !(flags & 0x100000u) == !back) {
        if (ended) {
            start_motion(g, f, stance(g, f, flags & M_STARTUP ? step : step + 2u));
            return;
        }
        if (passing(g, f)) return;
    } else {
        if (ended || passing(g, f) || (u32(g, f + F_HEADER) & M_ATTACK)) {
            start_motion(g, f, stance(g, f, step));
            return;
        }
        blend_along(g, f, stance(g, f, enter));
    }
    keep_up(g, f, other);
}

/* 0x0C0AF9D0: brings the arms up in time for the blow; 0 when it cannot. */
static int raise_guard(vf3_retail *g, uint32_t f, uint32_t other)
{
    const uint32_t attack = u16(g, other + F_ATTACK_COUNT);
    if ((u32(g, f + F_FLAGS) & 0x40000u) && attack == u16(g, f + F_GUARDED_ATTACK)) {
        uint32_t last = u16(g, f + F_STARTUP_END) - 1u;
        if (!last) last = 1u;
        if (last < u16(g, f + F_FRAME)) w16(g, f + F_FRAME, last);
        return 1;
    }
    if (u32(g, f + F_RANGE) & BACK_TURNED) return 0;
    const uint32_t motion = pick_reaction(g, other, f, 0, 0, NULL);
    if (!motion) return 0;
    const uint32_t file = u32(g, G_MOTHEAD);
    if (!(u32(g, file + u32(g, file + 4u * ((motion & 0x1FFFu) - 1u))) & 0x40000u)) return 0;
    const uint32_t left = u16(g, other + F_STARTUP_END) - (u16(g, other + F_FRAME) + u8(g, other + F_SIDE));
    if (u16(g, motion_command(g, motion, 2u) + 1u) - 1u < left) return 0;
    start_motion(g, f, motion);
    w16(g, f + F_GUARDED_ATTACK, attack);
    return 1;
}

/* 8, 0x0C0AADA0 */
static void guard(vf3_retail *g, uint32_t f, uint32_t other)
{
    const uint32_t flags = u32(g, f + F_FLAGS), state = u32(g, f);
    if (u32(g, other + 0x1414u) & 0x80000000u) {
        const int raised = raise_guard(g, f, other);
        clear32(g, f + F_FLAGS, M_BUSY);
        if (raised) return;
    }
    if (flags & M_CROUCH) {
        const uint32_t motion = stance(g, f, 0x20);
        if (!(state & S_ENDED) && !passing(g, f)) blend_back(g, f, motion);
        else start_motion(g, f, motion);
        return;
    }
    if (!(state & S_LAST)) {
        if (u16(g, f + F_MOTION) == stance(g, f, 0x20)) return;
        if (passing(g, f)) {
            blend_along(g, f, stance(g, f, u32(g, f + F_HEADER) & M_ATTACK ? 0x18u : 0x20u));
            return;
        }
        if (u32(g, f + F_HEADER) & 0x40000u) return;
    }
    start_motion(g, f, stance(g, f, 0x18));
}

/* 9, 0x0C0AAEBA */
static void guard_low(vf3_retail *g, uint32_t f, uint32_t other)
{
    const uint32_t state = u32(g, f), enter = stance(g, f, 0x22);
    if (!(u32(g, f + F_FLAGS) & M_CROUCH)) {
        if (state & S_ENDED) {
            start_motion(g, f, enter);
            return;
        }
        if (passing(g, f)) blend_back(g, f, enter);
        else start_motion(g, f, enter);
    } else {
        if (state & S_LAST) {
            start_motion(g, f, stance(g, f, 0x1C));
            return;
        }
        if (u16(g, f + F_MOTION) != enter) {
            if (passing(g, f)) {
                if (!(u32(g, f + F_HEADER) & 0x40000u)) start_motion(g, f, stance(g, f, 0x1C));
                return;
            }
            blend_along(g, f, u32(g, f + F_HEADER) & M_ATTACK ? stance(g, f, 0x1C) : enter);
        }
    }
    keep_up(g, f, other);
}

/* 7, 0x0C0AB340: in the air.  The way to cover is known when the feet leave. */
static void take_off(vf3_retail *g, uint32_t f, uint32_t other, uint32_t action)
{
    if (u16(g, f + F_FRAME) < u16(g, f + F_JUMP_START)) return;
    w32(g, f + F_FLAGS, u32(g, f + F_FLAGS) & ~M_STARTUP);
    const uint32_t motion = motion_of(action);
    if (motion && motion != u16(g, f + F_MOTION)) start_motion(g, f, motion);
    const uint32_t count = u8(g, f + F_RUN_FRAMES);
    const float frames = (float)count;
    w16(g, f + F_AIR_FRAMES, count);
    wf(g, f + F_SPEED_Y,
       (frames + 1.0f) * (f32(g, G_GRAVITY) - f32(g, f + F_PUSH_Y)) * 0.5f
           + ((f32(g, f + F_JUMP_HEIGHT) + f32(g, f + F_GROUND)) - f32(g, f + F_HIPS_Y)) / frames);
    if (!(action & 0x100000u)) {
        float side = f32(g, f + F_RUN_SIDE), way = frames * 0x1.999998p-5f;
        if (side != 0.0f) { /* not into the wall */
            const float room = f32(g, f + (side < 0.0f ? 0x1410u : 0x140Cu)) + -0x1.999998p-1f;
            if (way > room) way = room;
        }
        const uint32_t angle = u16(g, f + F_ANGLE);
        side = side * (way / frames);
        wf(g, f + F_SPEED_X, -(side * turn_sin(angle)));
        wf(g, f + F_SPEED_Z, -(side * turn_cos(angle)));
    } else {
        const float x = f32(g, f + F_HIPS), z = f32(g, f + F_HIPS_Z);
        float to_x = f32(g, f + 0x1A50u), to_z = f32(g, f + 0x1A58u);
        int moved = 1;
        if ((u32(g, other) & S_RING_OUT) || (u8(g, other + F_RING_STATE) & 0x40u)) {
            if (stage(g) == 15u) { /* to the edge of the round ring */
                const uint32_t angle = u16(g, f + F_BEARING);
                const float way = f32(g, f + (u32(g, f + F_RANGE) & BACK_TURNED ? 0x1410u : 0x140Cu)) - 0.5f;
                to_x = x - turn_sin(angle) * way;
                to_z = z - turn_cos(angle) * way;
            } else {
                ring_crossing(g, x, z, f32(g, other + F_HIPS), f32(g, other + F_HIPS_Z), &to_x, &to_z);
                const float dx = to_x - x, dz = to_z - z;
                const float unit = inverse_length(fmaf(dz, dz, dx * dx));
                to_x = to_x - dx * unit * 0x1.333332p-2f;
                to_z = to_z - dz * unit * 0x1.333332p-2f;
            }
        } else if (f32(g, f + 0x1A48u) != 0.0f) {
            const float beside = f32(g, f + 0x1A48u);
            const uint32_t angle = (uint32_t)heading(g, to_x - x, to_z - z) + 0x4000u;
            const float sine = turn_sin(angle), cosine = turn_cos(angle);
            to_x = fmaf(beside, cosine, to_x);
            to_z = to_z - sine * beside;
        } else {
            moved = 0;
        }
        if (moved) {
            wf(g, f + 0x1A50u, to_x);
            wf(g, f + 0x1A58u, to_z);
        }
        const float dx = to_x - x, dz = to_z - z, square = fmaf(dz, dz, dx * dx);
        const float reach = f32(g, f + 0x1408u);
        if (square > reach * reach) {
            const float part = (reach - 0x1.999998p-2f) * (1.0f / (square * inverse_length(square)));
            wf(g, f + 0x1A50u, fmaf(part, dx, x));
            wf(g, f + 0x1A58u, fmaf(part, dz, z));
        }
    }
    lift(g, f);
    set_step(g, f, 1);
    const uint32_t sound = u32(g, f + F_ACTION) & 0x40000u ? 0x74u : 0x77u;
    note_sound(g, sound);
    play_sound(g, sound);
}

static void jump(vf3_retail *g, uint32_t f, uint32_t other, uint32_t action)
{
    if (u8(g, f + F_STEP) != 1u) {
        take_off(g, f, other, action);
        return;
    }
    const uint32_t state = u32(g, f), flags = u32(g, f + F_FLAGS);
    const uint32_t left = u16(g, f + F_AIR_FRAMES);
    if ((action & 0x80000u) && left <= (uint32_t)s16(g, f + F_RUN_KEY)) {
        start_motion(g, f, motion_of(action));
        action &= ~0x80000u;
        w32(g, f + F_ACTION, action);
    }
    if ((action & 0x100000u) && left) { /* drifts to the target in what is left */
        const uint32_t part = left < 11u ? f + 0x180u + u8(g, f + 0x1A4Cu) * 0x40u : f + 0x400u;
        const float share = 1.0f / (float)left;
        const float dx = (f32(g, f + 0x1A50u) - f32(g, part + 0x30u)) * share;
        const float dz = (f32(g, f + 0x1A58u) - f32(g, part + 0x38u)) * share;
        wf(g, f + F_X, f32(g, f + F_X) + dx);
        wf(g, f + F_Z, f32(g, f + F_Z) + dz);
    }
    if (state & S_AIRBORNE) return;
    fall_sound(g, f, u32(g, f + F_ACTION) & 0x40000u ? 2u : 1u);
    stop_moving(g, f);
    w32(g, f + F_ACTION, 0);
    if (u16(g, f + F_FRAME) < u16(g, f + F_RECOVERY_END)) w32(g, f + F_FLAGS, flags | M_BUSY);
}

/* 10, 0x0C0ABE84: knocked off the feet. */
enum { FALL_START, FALL_WAIT, FALL_AIR, FALL_GROUND, FALL_DOWN, FALL_WALL };

static void lie(vf3_retail *g, uint32_t f)
{
    set_step(g, f, FALL_DOWN);
    if (!over(g, f)) return;
    if (u32(g, f + F_FLAGS) & 0x10000u) { /* this one ends on the feet */
        clear32(g, f, S_HELPLESS);
        w32(g, f + F_ACTION, 0);
    } else if (u32(g, f) & S_RING_OUT) {
        edge_angle(g, f);
        w32(g, f + F_NEXT_REQUEST, DO_OFF_EDGE);
    } else {
        w32(g, f + F_NEXT_REQUEST, DO_RISE);
    }
}

static void hit_ground(vf3_retail *g, uint32_t f)
{
    float normal[3];
    fall_sound(g, f, 0);
    ground_below(g, f32(g, f + F_HIPS), f32(g, f + F_HIPS_Z), normal); /* slides down a slope */
    const float slide = stage(g) == 9u ? 0x1.eb851ep-4f : 0x1.999998p-4f;
    wf(g, f + F_SPEED_X, f32(g, f + F_SPEED_X) + normal[0] * slide);
    wf(g, f + F_SPEED_Z, f32(g, f + F_SPEED_Z) + slide * -normal[2]);
    lie(g, f);
}

static void fall_until_ground(vf3_retail *g, uint32_t f)
{
    if (u32(g, f) & S_AIRBORNE) return;
    w16(g, f + F_FRAME, u16(g, f + F_JUMP_LAND));
    if (u32(g, f + F_CONTACTS) & HARD_LANDING) w8(g, f + 0x206Bu, 1);
    hit_ground(g, f);
}

static void fall(vf3_retail *g, uint32_t f, uint32_t action)
{
    const uint32_t how = action >> 16 & 0xFFu;
    uint32_t step = u8(g, f + F_STEP);
    if (step == FALL_START) {
        set32(g, f, S_HELPLESS);
        w32(g, f + F_SPEED_Y, 0);
        if (how == 1u) { /* where it stands */
            clear32(g, f + F_FLAGS, M_TURNS);
            w16(g, f + F_ANGLE, u16(g, f + F_FACE_ANGLE) ^ (u32(g, f + F_FLAGS) & FACE_DOWN ? 0x8000u : 0u));
            start_reaction(g, f, motion_of(action));
            lie(g, f);
            return;
        }
        start_reaction(g, f, motion_of(action));
        step = set_step(g, f, how == 2u ? FALL_GROUND : FALL_WAIT);
    }
    switch (step) {
    case FALL_WAIT:
        if (u16(g, f + F_FRAME) < u16(g, f + F_JUMP_START)) return;
        for (uint32_t i = 0; i < 12u; i += 4u) w32(g, f + F_SPEED_X + i, u32(g, f + F_LAUNCH_X + i));
        lift(g, f);
        set_step(g, f, FALL_AIR);
        /* fall through */
    case FALL_AIR:
        if ((u8(g, f + F_RING_STATE) & 0x40u) && (u32(g, f + F_CONTACTS) & 0x1830u)) {
            wf(g, f + F_SPEED_X, fmaf(0x1.333332p-4f, f32(g, f + 0x2258u), f32(g, f + F_SPEED_X)));
            wf(g, f + F_SPEED_Z, fmaf(0x1.333332p-4f, f32(g, f + 0x225Cu), f32(g, f + F_SPEED_Z)));
        }
        if (hit_wall(g, f)) set_step(g, f, FALL_WALL);
        fall_until_ground(g, f);
        break;
    case FALL_GROUND:
        hit_wall(g, f);
        if (u16(g, f + F_FRAME) >= u16(g, f + F_JUMP_LAND)) hit_ground(g, f);
        break;
    case FALL_DOWN: lie(g, f); break;
    default: { /* stuck to the wall */
        const uint32_t point = u32(g, f + F_POINTS) + 0x18u;
        const float x = f32(g, point), z = f32(g, point + 8u), thick = f32(g, f + 0x12B4u);
        const wall_point wall = nearest_wall(g, x, -z);
        const uint32_t angle = (uint32_t)wall.angle ^ 0x8000u;
        const float dx = wall.x + thick * turn_sin(angle) - x;
        const float dz = -wall.z + thick * turn_cos(angle) - z;
        wf(g, f + F_X, f32(g, f + F_X) + dx);
        wf(g, f + F_Z, f32(g, f + F_Z) + dz);
        fall_until_ground(g, f);
        break;
    }
    }
}

/* 11, 0x0C0AC22A: on the ground and up again.  The stances come in fours: on
 * the back, the same with the other one behind, face down, and that behind. */
static uint32_t choose_rise(vf3_retail *g, uint32_t f, uint32_t flags, uint32_t *action)
{
    enum { ROLL_LEFT = 0x10, ROLL_RIGHT = 0x20, KICK = 0x40 };
    static const uint8_t plain[4] = { 0x56, 0x58, 0x5A, 0x5C };
    static const uint8_t slow[4] = { 0x7E, 0x82, 0x84, 0x80 };
    static const uint8_t left[4] = { 0x6E, 0x70, 0x7C, 0x7A };
    static const uint8_t right[4] = { 0x76, 0x78, 0x74, 0x72 };
    static const uint8_t kick[4] = { 0x5E, 0x60, 0x62, 0x64 };
    static const uint8_t back[4] = { 0x66, 0x68, 0x6A, 0x6C };
    static const uint8_t low[4] = { 0xBE, 0xC0, 0xC4, 0xC2 };
    static const uint8_t high[4] = { 0x8E, 0x90, 0x94, 0x92 };
    const int behind = (u32(g, f + F_RANGE) & BACK_TURNED) != 0, down = (flags & FACE_DOWN) != 0;
    const uint8_t *from = NULL;
    uint32_t how = *action;
    if (how & 8u) {
        from = slow;
    } else if (how & ROLL_LEFT) {
        if (!(f32(g, f + 0x140Cu) < 2.5f)) {
            from = left;
            if (down) how = (how & ~(uint32_t)ROLL_LEFT) | ROLL_RIGHT;
        }
    } else if (how & ROLL_RIGHT) {
        if (!(f32(g, f + 0x1410u) < 2.5f)) {
            from = right;
            if (down) how = (how & ~(uint32_t)ROLL_RIGHT) | ROLL_LEFT;
        }
    } else if (how & KICK) {
        from = !(how & 0x80u) && ((how & 0x100u) || (u32(g, f) & 0x40000000u)) ? back : kick;
    } else if (how & 4u) {
        from = low;
    } else if (how & 2u) {
        from = high;
    }
    if (!from) {
        from = plain;
        how &= 0xFFFFFE0Fu;
    }
    if (down) how |= 0x200u;
    if (behind) how |= 0x400u;
    *action = how;
    return stance(g, f, from[2 * down + behind]);
}

static void rise(vf3_retail *g, uint32_t f, uint32_t action)
{
    enum { DOWN, LANDING, STUNNED, WAITING, RISING, ATTACKING, LAST, DEAD };
    const uint32_t state = u32(g, f);
    uint32_t flags = u32(g, f + F_FLAGS), step = u8(g, f + F_STEP), motion = 0;
    if (step == DOWN) {
        w32(g, f + F_RESUME, 0);
        flags |= 0x8000u;
        w32(g, f + F_FLAGS, flags);
        step = set_step(g, f, LANDING);
    }
    if (step == LANDING) {
        if (!(state & S_LAST)) return;
        motion = stance(g, f, flags & FACE_DOWN ? 0x54u : 0x52u);
        if ((state & S_KO) || !u16(g, f + F_HEALTH)) {
            start_motion(g, f, motion);
            set_step(g, f, DEAD);
            return;
        }
        w16(g, f + F_TAPS, 0);
        step = set_step(g, f, STUNNED);
    }
    if (step == STUNNED) {
        int32_t left = s16(g, f + F_STUN);
        if (left >= 1 && left > s16(g, f + F_TAPS) * 4) {
            if (--left < 1) {
                left = 0;
                w32(g, f, state & ~S_HELPLESS);
            }
            w16(g, f + F_STUN, (uint32_t)left);
            if (motion) start_motion(g, f, motion);
            return;
        }
        w16(g, f + F_STUN, 0);
        w16(g, f + F_COUNT, 0);
        w8(g, f + F_LAUNCHES, 0);
        w8(g, f + 0x2365u, 0);
        w8(g, f + 0x23A4u, 0);
        w8(g, f + F_JUGGLE_HITS, 0);
        w32(g, f, state & ~S_HELPLESS);
        step = set_step(g, f, WAITING);
    }
    if (step == WAITING) {
        if (!(action & 0xFFFFFFu) && s16(g, f + F_COUNT) <= 0x27) {
            if (motion) start_motion(g, f, motion);
            return;
        }
        clear32(g, f, S_MIRRORED | 4u);
        motion = choose_rise(g, f, flags, &action);
        w32(g, f + F_ACTION, action);
        start_motion(g, f, motion);
        step = set_step(g, f, RISING);
    }
    if (step == RISING) {
        if (!(u32(g, f + F_FLAGS2) & 8u)) return;
        step = set_step(g, f, ATTACKING);
    }
    if (step == ATTACKING) {
        const uint32_t how = u32(g, f + F_ACTION);
        if (!(flags & M_RECOVERY) && (u32(g, f + F_PAD) & 15u) != 4u && !(how & 8u)) {
            uint32_t at = 0;
            if (!(how & 2u)) {
                if (!(how & 4u)) return;
                at = 0x28;
            }
            if (how & 0x200u) at += 4u;
            if (how & 0x400u) at += 2u;
            if ((how & 0x40u) && (how & 0x180u)) at += how & 0x80u ? 8u : 0x10u;
            else if (how & 0x10u) at += 0x18u;
            else if (how & 0x20u) at += 0x20u;
            start_motion(g, f, stance(g, f, (uint32_t)s16(g, 0x0C10F5A0u + at)));
        }
        step = set_step(g, f, LAST);
    }
    if (step == LAST) {
        if (u32(g, f + F_FLAGS2) & 8u) {
            const uint32_t pad = u32(g, f + F_PAD);
            uint32_t now = u32(g, f + F_FLAGS);
            if ((pad & 15u) == 4u) now |= 0x40000u;
            w32(g, f + F_FLAGS, pad & 0x10u ? now | M_CROUCH : now & ~M_CROUCH);
        }
        if (flags & M_RECOVERY) w32(g, f + F_ACTION, 0);
        return;
    }
    set_step(g, f, DEAD);
}

/* 12, 0x0C0AC900: throws.  The thrower goes to where the other one is. */
static void hold(vf3_retail *g, uint32_t f, uint32_t other)
{
    stop_moving(g, f);
    set_step(g, f, u8(g, f + F_STEP) + 1u);
    if (u32(g, f + F_FLAGS2) & 0x200u) {
        const uint32_t bearing = u16(g, other + F_BEARING);
        const int left = (bearing - u16(g, other + F_FACE_ANGLE)) & 0x8000u;
        w16(g, f + F_ANGLE, bearing + (left ? 0xC000u : 0x4000u));
    }
    w32(g, f + F_RESULT, 0x2000u);
}

static void throw_other(vf3_retail *g, uint32_t f, uint32_t other, uint32_t action)
{
    const uint32_t step = u8(g, f + F_STEP);
    if (step == 0u) {
        clear32(g, f, S_HELPLESS);
        start_motion(g, f, motion_of(action));
        hold(g, f, other);
    } else if (step == 1u) {
        if (u32(g, f + F_FLAGS) & M_STARTUP) {
            for (uint32_t at = F_X; at <= F_Z; at += 4u) {
                const float from = f32(g, f + at);
                wf(g, f + at, fmaf(0.5f, f32(g, other + at) - from, from));
            }
        } else {
            for (uint32_t at = F_X; at <= F_Z; at += 4u) w32(g, f + at, u32(g, other + at));
            w16(g, f + F_ANGLE, u16(g, other + F_ANGLE));
            set_step(g, f, 2);
        }
    } else if (over(g, f)) {
        if (u8(g, f + F_MOTION_B) == 4u) { /* ends on the ground as well */
            w16(g, f + F_STUN, 2);
            w32(g, f + F_NEXT_REQUEST, DO_RISE);
            set32(g, f, S_HELPLESS);
        } else {
            w32(g, f + F_ACTION, 0);
        }
    }
}

/* 13, 0x0C0ACA94: thrown. */
static void thrown(vf3_retail *g, uint32_t f, uint32_t other, uint32_t action)
{
    uint32_t step = u8(g, f + F_STEP);
    if (step == 0u) {
        w8(g, f + F_RATE_LOCK, 1);
        uint32_t angle = u16(g, f + F_BEARING);
        if (!(u32(g, f + F_ENDED_FLAGS) & 0x1000u) && !(u32(g, f + F_FLAGS) & 0x3000u)) {
            if (u32(g, other + F_RANGE) & 0x00240000u) angle += 0x8000u;
            clear32(g, f + F_FLAGS, M_TURNS);
            w16(g, f + F_ANGLE, angle);
        }
        start_reaction(g, f, motion_of(action));
        if (u32(g, f + F_FLAGS2) & 0x200u) {
            const uint32_t bearing = u16(g, f + F_BEARING);
            const int left = (bearing - u16(g, f + F_FACE_ANGLE)) & 0x8000u;
            w16(g, f + F_ANGLE, bearing + (left ? 0x4000u : 0xC000u));
        }
        if (u32(g, f + F_FLAGS2) & 0x00100000u) clear32(g, f, S_HELPLESS);
        else set32(g, f, S_HELPLESS);
        stop_moving(g, f);
        set_step(g, f, 1);
        return;
    }
    if (step == 1u) {
        if (u16(g, f + F_FRAME) < u16(g, f + F_JUMP_LAND)) {
            if (u32(g, f + F_FLAGS) & M_JUMP) hit_wall(g, f);
            const uint32_t flags = u32(g, f + F_FLAGS);
            if ((u32(g, other + F_FLAGS) & 0x2000u) || !(flags & 0x1000u)
                || s16(g, f + 0x1A5Eu) <= (int32_t)u16(g, f + F_FRAME))
                return;
            w32(g, f + F_NEXT_REQUEST, DO_MOTION); /* lets go */
            clear32(g, f, S_HELPLESS);
            w32(g, f + F_FLAGS, flags & ~M_TURNS);
            if (u32(g, f + F_HEADER) & 0x800u) {
                w32(g, f + F_FLAGS, flags | M_TURNS);
                w16(g, f + F_TURN, 0x8000u);
            }
            return;
        }
        clear32(g, f, S_RISING);
        step = set_step(g, f, 2);
    }
    if (step == 2u) {
        if (u32(g, f + F_CONTACTS) & HARD_LANDING) w8(g, f + 0x206Bu, 1);
        if (u32(g, f) & S_AIRBORNE) {
            w16(g, f + F_FRAME, u16(g, f + F_JUMP_LAND));
            return;
        }
        if (u16(g, f + F_MOTION) != 0x424u
            || (ground_below(g, f32(g, f + F_HIPS), f32(g, f + F_HIPS_Z), NULL) & 4u)) {
            uint32_t flags = u32(g, f + F_FLAGS) & ~M_JUMP;
            if (u32(g, f + F_HEADER) & 0x20000u) flags |= 0x20000u;
            w32(g, f + F_FLAGS, flags);
            if (!(u32(g, f + F_FLAGS2) & 0x80000000u)) { /* the throw's last damage */
                const uint32_t damage = u8(g, f + F_DAMAGE), stays = flags & 0x20000u;
                const int32_t stun = s16(g, f + F_STUN_AFTER) + (int32_t)damage;
                w16(g, f + F_STUN, stays ? (uint32_t)(stun - (stun >> 2)) : 0u);
                w16(g, f + F_STUN_AFTER, 0);
                const uint32_t hits = u8(g, f + 0x2365u) + 1u;
                w8(g, f + 0x2365u, hits);
                if (!damage) {
                    count_damage(g, f, other, 0, hits);
                } else if (s32_clock(g) > 0) {
                    lose_health(g, f, other, (int32_t)damage);
                    count_damage(g, f, other, (int32_t)damage, hits);
                }
                if (damage || stays) w32(g, u32(g, G_VIEW) + 0x484u, 0x3E199999u);
                if (!stays) {
                    if (!damage || u16(g, f + F_HEALTH)) {
                        clear32(g, f, S_HELPLESS);
                        w32(g, f + F_ACTION, 0);
                    } else if (follow_up(g, f, 3)) {
                        w8(g, f + F_FOLLOW, 3);
                        set_step(g, f, 3);
                    } else {
                        w32(g, f + F_NEXT_REQUEST,
                            u8(g, f + F_CHARACTER) == 12u ? 0x0A000531u : 0x0A00060Fu);
                    }
                    return;
                }
            }
        }
        set_step(g, f, 3);
    }
    if (!over(g, f)) return;
    if (u32(g, f) & S_RING_OUT) {
        edge_angle(g, f);
        w8(g, f + F_RING_STATE, u8(g, f + F_RING_STATE) | 0x80u);
        w32(g, f + F_NEXT_REQUEST, DO_OFF_EDGE);
    } else {
        w32(g, f + F_NEXT_REQUEST, DO_RISE);
    }
}

/* The blow's push: at once, and a slide that wears off. */
static void push_away(vf3_retail *g, uint32_t f, float slide)
{
    const float x = f32(g, f + F_LAUNCH_X), z = f32(g, f + F_LAUNCH_Z);
    wf(g, f + F_SPEED_X, x);
    wf(g, f + F_SPEED_Z, z);
    wf(g, f + F_PUSH_X, slide * x * 0x1.999998p-3f);
    wf(g, f + F_PUSH_Z, slide * z * 0x1.999998p-3f);
}

/* Holds the motion's last frames until the stun is over; 1 when it is time. */
static int held_back(vf3_retail *g, uint32_t f, int32_t stun)
{
    const int32_t last = (int32_t)u16(g, f + F_ACTIVE_END) - 1;
    if ((int32_t)u16(g, f + F_RECOVERY_END) - stun > last) return 0;
    w16(g, f + F_FRAME, (uint32_t)last);
    return 1;
}

/* 14, 0x0C0AB18C: struck, still standing. */
static void stagger(vf3_retail *g, uint32_t f, uint32_t action)
{
    wf(g, f + F_RECOIL, f32(g, f + F_RECOIL) + 0.5f);
    const int32_t stun = wear_off(g, f);
    uint32_t step = u8(g, f + F_STEP);
    if (step == 0u || step > 3u) {
        w8(g, f + F_RATE_LOCK, 1);
        set32(g, f, S_HELPLESS);
        if ((action >> 16 & 0xFFu) != 1u) push_away(g, f, 20.0f);
        if (motion_of(action)) start_reaction(g, f, motion_of(action));
        set_step(g, f, step + 1u);
        return;
    }
    if (step == 1u) {
        if (u16(g, f + F_FRAME) < u16(g, f + F_ACTIVE_END) - 1u) return;
        step = set_step(g, f, 2);
    }
    if (step == 2u) {
        if (held_back(g, f, stun)) return;
        clear32(g, f, S_HELPLESS);
        set_step(g, f, 3);
    }
    if (stun < 1) {
        w32(g, f + F_ACTION, 0);
        if (!(u32(g, f + F_FLAGS) & 0x80u)) clear32(g, f + F_FLAGS, M_BUSY);
    }
}

/* 15, 0x0C0AAF98: guarded the blow. */
static void guarded(vf3_retail *g, uint32_t f, uint32_t other, uint32_t action)
{
    wf(g, f + F_RECOIL, f32(g, f + F_RECOIL) + 1.0f);
    const int32_t stun = wear_off(g, f);
    if ((action >> 16 & 0xFFu) == 1u) raise_guard(g, f, other);
    uint32_t step = u8(g, f + F_STEP);
    int waits = 0;
    if (step == 0u || step > 3u) {
        set32(g, f, S_HELPLESS);
        push_away(g, f, 15.0f);
        uint32_t motion = motion_of(action);
        if (!motion) motion = stance(g, f, u32(g, f + F_FLAGS) & M_CROUCH ? 0x1Cu : 0x18u);
        start_motion(g, f, motion);
        set32(g, f + F_FLAGS, M_BUSY);
        w16(g, f + F_FRAME, u16(g, f + F_STARTUP_END));
        step = set_step(g, f, 1);
    }
    if (step == 1u) {
        if (u16(g, f + F_FRAME) < u16(g, f + F_ACTIVE_END) - 1u) return;
        step = set_step(g, f, 2);
    }
    if (step == 2u) {
        waits = held_back(g, f, stun);
        if (!waits) {
            clear32(g, f, S_HELPLESS);
            set_step(g, f, 3);
        }
    }
    if (!waits && stun < 1) {
        w32(g, f + F_ACTION, 0);
        clear32(g, f + F_FLAGS, M_BUSY);
        clear32(g, f, S_HELPLESS);
    }
    const uint32_t blow = u32(g, other + 0x1414u); /* the next one may be on its way */
    if (u16(g, other + F_ATTACK_COUNT) != u16(g, f + F_GUARDED_ATTACK) && (blow & 0xC0000000u)
        && !((u32(g, f + F_FLAGS) & M_CROUCH) && (blow & 0x20000000u)) && raise_guard(g, f, other)) {
        w8(g, f + F_ACTION + 2u, 1);
        set_step(g, f, 3);
    }
}

/* 16, 0x0C0AAC14: runs. */
static void run(vf3_retail *g, uint32_t f)
{
    const uint32_t step = u8(g, f + F_STEP), range = u32(g, f + F_RANGE);
    if (step < 2u) {
        if (!step) {
            start_motion(g, f, stance(g, f, 0x26));
            set_step(g, f, 1);
        }
        if (u16(g, f + F_FRAME) < 10u) return;
        if (!(range & 0x20000000u)) {
            w32(g, f + F_ACTION, 0);
            return;
        }
        start_motion(g, f, stance(g, f, 0xF6));
        w16(g, f + F_FRAME, 10);
        set_step(g, f, 2);
    }
    if (stage(g) == 13u && f32(g, f + F_DISTANCE) >= 4.0f && (u32(g, f + F_RANGE) & BACK_TURNED)) {
        start_motion(g, f, 0x1BCu);
        w32(g, f + F_ACTION, 0);
        return;
    }
    int wall_ahead = 0;
    if (u32(g, f) & 0x20000u) {
        const int32_t away = (int16_t)(-0x8000 - fighter_wall(g, f).angle);
        int32_t turn = (int16_t)(s16(g, f + F_ANGLE) - away);
        if (turn < 0) turn = -turn;
        wall_ahead = turn <= 0x3000;
    }
    if (!wall_ahead && (u32(g, f + F_RANGE) & 0x20000000u)) {
        if (!(u32(g, f) & S_ENDED)) return;
        const uint32_t foot = (u32(g, f + F_FLAGS) & 0x400u ? S_MIRRORED : 0u) ^ u32(g, f);
        start_motion(g, f, stance(g, f, foot & S_MIRRORED ? 0xF8u : 0xFAu));
        return;
    }
    w32(g, f + F_NEXT_REQUEST, DO_FORWARD);
    start_motion(g, f, stance(g, f, 0x3A));
}

/* 20, 0x0C0ACF10: stands ready while the other one's blow passes. */
static void let_pass(vf3_retail *g, uint32_t f, uint32_t other)
{
    if (!u8(g, f + F_STEP)) {
        w16(g, f + F_THROW_MOTION, u16(g, other + F_MOTION));
        set_step(g, f, 1);
    }
    if (!(u32(g, other + F_FLAGS) & M_ATTACK)
        || u16(g, other + F_MOTION) != u16(g, f + F_THROW_MOTION)) {
        clear32(g, f + F_FLAGS, M_BUSY);
        w32(g, f + F_ACTION, 0);
        return;
    }
    set32(g, f, 0x00080000u);
    stand(g, f, other);
}

/* 21, 0x0C0ACE34: a throw that missed plays back. */
static void miss(vf3_retail *g, uint32_t f, uint32_t action)
{
    const uint32_t step = u8(g, f + F_STEP);
    if (!step) {
        start_motion(g, f, motion_of(action));
        uint32_t flags = u32(g, f + F_FLAGS) & ~0x2000u;
        const int turns = (u32(g, f + F_HEADER) & 0x800u) != 0;
        w16(g, f + F_TURN, turns ? 0x8000u : 0u);
        w32(g, f + F_FLAGS, turns ? flags | M_TURNS : flags);
        w32(g, f + F_RESULT, 0x8000u);
        set_step(g, f, 1);
        return;
    }
    if (step == 1u) {
        if (u16(g, f + F_FRAME) < 0x15u) return;
        set32(g, f + F_FLAGS, M_RECOVERY);
        set_step(g, f, 2);
    }
    const int32_t frame = (int32_t)u16(g, f + F_FRAME) - 2;
    w16(g, f + F_FRAME, (uint32_t)frame);
    if (frame < 2) {
        clear32(g, f + F_FLAGS, M_BUSY);
        w32(g, f + F_ACTION, 0);
        w16(g, f + F_LENGTH, 1);
    }
}

/* 22, 0x0C0ACF64: catches the blow; the motion waits for it to arrive. */
static void catch_blow(vf3_retail *g, uint32_t f, uint32_t other)
{
    const int32_t at = s16(g, f + 0x1A3Cu);
    if (u8(g, other + F_ACTION_KIND) != 13u) {
        const int32_t count = s16(g, f + F_COUNT) + 1;
        int32_t all = s16(g, f + F_THROW_FRAMES)
                    - (int32_t)(u16(g, other + F_FRAME) + u8(g, other + F_SIDE)) + count;
        if (all < 1) all = 1;
        const int32_t frame = (at - 1) * count / all + 1;
        w16(g, f + F_FRAME, (uint32_t)frame);
        if (frame < at) return;
    }
    w16(g, f + F_FRAME, (uint32_t)at);
    set32(g, f + F_FLAGS, 0x2000u);
    w32(g, f + F_ACTION, DO_THROW);
    w8(g, f + F_STEP, 0);
    uint32_t damage = u8(g, f + F_DAMAGE);
    if (damage) damage += u8(g, other + F_DAMAGE) >> 1;
    w8(g, other + F_DAMAGE, damage);
    hold(g, f, other);
}

/* 24, 0x0C0AB2DC: frozen until the other one's attack is over. */
static void freeze(vf3_retail *g, uint32_t f, uint32_t other)
{
    if (!u8(g, f + F_STEP)) {
        w16(g, f + F_SEEN_ATTACK, u16(g, other + F_ATTACK_COUNT));
        set_step(g, f, 1);
    }
    if ((u32(g, other + F_FLAGS) & M_ATTACK)
        && u16(g, other + F_ATTACK_COUNT) == u16(g, f + F_SEEN_ATTACK)) {
        w16(g, f + F_FRAME, u16(g, f + F_LAST_FRAME));
        return;
    }
    w32(g, f + F_ACTION, DO_MOTION);
    stand(g, f, other);
}

/* 26, 0x0C0AD01C: gives a feint up half way. */
static void break_off(vf3_retail *g, uint32_t f, uint32_t other)
{
    const uint32_t until = u8(g, f + 0x1A67u), frame = u16(g, f + F_FRAME);
    if (until) {
        if (frame <= until) return;
        w32(g, f + F_FLAGS, (u32(g, f + F_FLAGS) & ~M_MOVES) | 0x00200000u);
        const uint32_t since = frame - u8(g, f + 0x1A66u);
        start_motion(g, f, 0x638u);
        w16(g, f + F_FRAME, u16(g, f + F_RECOVERY_END) - since - 2u);
        swap_motion(g, f, 0x638u, 0);
        w8(g, f + 0x1A67u, 0);
    }
    if (u16(g, f + F_FRAME) <= u16(g, f + F_RECOVERY_END)) return;
    set32(g, f, S_ENDED | S_LAST);
    if (u32(g, f + F_FLAGS) & M_CROUCH) {
        w32(g, f + F_REQUEST, DO_CROUCH);
        crouch(g, f, other);
    } else {
        w32(g, f + F_REQUEST, DO_MOTION);
        stand(g, f, other);
    }
}

/* 28 and 29, 0x0C0AB870: rolls or falls off the ring. */
enum { EDGE_START, EDGE_TIP, EDGE_LAND, EDGE_ROLL, EDGE_END, EDGE_DROP, EDGE_GONE, EDGE_REST };

static void rest_on_ground(vf3_retail *g, uint32_t f) /* 0x0C0ABCEC */
{
    const float floor = f32(g, f + F_GROUND) + f32(g, f + 0x12E0u);
    if (f32(g, f + F_Y) > floor) return;
    wf(g, f + F_Y, floor);
    w32(g, f + F_SPEED_Y, 0);
}

static void set_slide(vf3_retail *g, uint32_t f)
{
    w32(g, f + F_SPEED_X, u32(g, f + 0x2258u));
    w32(g, f + F_SPEED_Z, u32(g, f + 0x225Cu));
}

/* 0x0C0ABD2C: keeps sliding while the ground below the body is uneven. */
static int slide(vf3_retail *g, uint32_t f)
{
    enum { HEIGHTS = 0x15A8, POINTS = 28 };
    const uint32_t where = stage(g);
    if (where != 12u || f32(g, f + F_HIPS_Y) >= 4.0f) {
        float high = f32(g, f + HEIGHTS), low = high;
        for (uint32_t i = 1; i < POINTS; ++i) {
            const float height = f32(g, f + HEIGHTS + 4u * i);
            if (height > high) high = height;
            if (low > height) low = height;
        }
        const int flat = where == 1u || where == 4u || where == 6u || where == 12u;
        if (high - low > 0x1.333332p-2f || (!flat && (u8(g, f + F_RING_STATE) & 0x10u))) {
            set_slide(g, f);
            return 1;
        }
    }
    w32(g, f + F_SPEED_X, 0);
    w32(g, f + F_SPEED_Z, 0);
    stop_sliding(g, f);
    return 0;
}

static void drift(vf3_retail *g, uint32_t f) /* 0x0C0ABDC4: stairs and water */
{
    const float x = f32(g, f + F_HIPS), flow = 0x1.999998p-6f;
    if (stage(g) == 7u) {
        if (f32(g, f + F_HIPS_Y) < 8.0f) return;
        wf(g, f + F_SPEED_X, x > 2.0f || (x >= -2.0f && x <= 0.0f) ? flow : -flow);
    } else if (stage(g) == 5u && x <= -6.0f && x >= -8.0f) {
        wf(g, f + F_SPEED_X, -flow);
    }
}

static void edge_drop(vf3_retail *g, uint32_t f)
{
    lift(g, f);
    if (!(u32(g, f) & S_RING_OUT)) {
        set_slide(g, f);
        return;
    }
    const uint32_t frame = u16(g, f + F_FRAME);
    if (frame <= u16(g, f + F_LENGTH) && (int32_t)frame != s16(g, f + F_LAST_FRAME)) return;
    set_step(g, f, EDGE_GONE);
    const uint32_t state = u32(g, f);
    start_motion(g, f, u8(g, f + F_RING_STATE) & 1u ? 0x48A0u : 0x489Fu);
    w32(g, f, state);
    lift(g, f);
    w32(g, f + F_SPEED_Y, u32(g, G_GRAVITY));
}

static void edge_end(vf3_retail *g, uint32_t f)
{
    clear32(g, f + F_FLAGS, M_JUMP);
    rest_on_ground(g, f);
    w32(g, f + F_SPEED_X, 0);
    w32(g, f + F_SPEED_Z, 0);
    stop_sliding(g, f);
    w32(g, f + F_PUSH_Y, 0);
    w16(g, f + F_FRAME, u16(g, f + F_LENGTH));
}

static void edge_roll(vf3_retail *g, uint32_t f)
{
    rest_on_ground(g, f);
    uint32_t frame = u16(g, f + F_FRAME);
    if ((int32_t)frame == s16(g, f + F_LAST_FRAME)) w16(g, f + F_FRAME, ++frame);
    if (frame < u16(g, f + F_LENGTH)) return;
    set_step(g, f, EDGE_END);
    set32(g, f, S_ENDED | S_LAST);
    set32(g, f + F_FLAGS, 0x8000u);
    edge_end(g, f);
}

static void edge_land(vf3_retail *g, uint32_t f)
{
    rest_on_ground(g, f);
    const int sliding = slide(g, f);
    drift(g, f);
    if (sliding && stage(g) != 6u) return;
    set_step(g, f, EDGE_ROLL);
    edge_roll(g, f);
}

static int reached_ground(const vf3_retail *g, uint32_t f, float hips)
{
    if (!(u32(g, f) & 0x800u)) {
        if (hips > ring_floor(g)) return 0;
    } else {
        if (!(u8(g, f + F_RING_STATE) & 4u) && u16(g, f + F_FRAME) < u16(g, f + F_JUMP_TOP)) return 0;
        if (hips > f32(g, f + F_GROUND) + 1.5f) return 0;
        const uint32_t points = u32(g, f + F_POINTS);
        const float limit = f32(g, f + 0x2270u) - 0.5f;
        uint32_t i = 0;
        for (; i < 28u; ++i) {
            const float height = f32(g, points + 12u * i + 4u) - f32(g, f + 0x12ACu + 4u * i);
            if (!(height - 0x1.333332p-2f > f32(g, f + 0x15A8u + 4u * i)) && limit > height) break;
        }
        if (i == 28u) return 0;
    }
    if (!(0.0f > f32(g, f + F_HIPS_Y) - ring_floor(g)) && (u32(g, f) & S_RING_OUT)) return 1;
    return !u32(g, f + 0x13C8u) && u32(g, f + F_OVER_EDGE);
}

/* state is from before the motion started, whose changes to it are lost. */
static void edge_tip(vf3_retail *g, uint32_t f, uint32_t state)
{
    const float hips = f32(g, f + F_HIPS_Y);
    set_slide(g, f);
    if (u16(g, f + F_FRAME) < u16(g, f + F_JUMP_START)) {
        clear32(g, f + F_FLAGS, M_JUMP);
        return;
    }
    w32(g, f, state);
    if (u8(g, f + F_CHARACTER) != 9u && (u32(g, G_STAGE_FLAGS) & 0x2000u)) { /* nothing below */
        set_step(g, f, EDGE_DROP);
        stop_sliding(g, f);
        edge_drop(g, f);
        return;
    }
    lift(g, f);
    set_slide(g, f);
    if (stage(g) == 7u && u32(g, f + F_OVER_EDGE) && f32(g, f + F_HIPS_Z) <= -0x1.866666p+2f) {
        const uint32_t x = u32(g, f + F_SPEED_X);
        w32(g, f + F_SPEED_X, u32(g, f + F_SPEED_Z));
        w32(g, f + F_SPEED_Z, x);
    }
    if (!reached_ground(g, f, hips)) return;
    set_step(g, f, EDGE_LAND);
    w16(g, f + F_FRAME, u16(g, f + F_JUMP_LAND));
    w32(g, f + F_FLAGS, (u32(g, f + F_FLAGS) & ~0x100u) | 0x00408000u);
    set32(g, f, S_LANDED);
    fall_sound(g, f, 0);
    edge_land(g, f);
}

static void off_edge(vf3_retail *g, uint32_t f, uint32_t action)
{
    uint32_t step = u8(g, f + F_STEP);
    uint32_t state = u32(g, f);
    if (step == EDGE_START) {
        state |= S_HELPLESS;
        w32(g, f, state);
        if (motion_of(action)) {
            start_reaction(g, f, motion_of(action));
            step = set_step(g, f, EDGE_TIP);
        } else {
            step = set_step(g, f, EDGE_REST);
        }
    }
    switch (step) {
    case EDGE_TIP: edge_tip(g, f, state); break;
    case EDGE_LAND: edge_land(g, f); break;
    case EDGE_ROLL: edge_roll(g, f); break;
    case EDGE_END: edge_end(g, f); break;
    case EDGE_DROP: edge_drop(g, f); break;
    case EDGE_GONE: w32(g, f + F_SPEED_Y, u32(g, G_GRAVITY)); break;
    case EDGE_REST: {
        const uint32_t frame = u16(g, f + F_FRAME), length = u16(g, f + F_LENGTH);
        w16(g, f + F_FRAME, frame < length ? frame + 1u : length);
        slide(g, f);
        drift(g, f);
        break;
    }
    default:
        rest_on_ground(g, f);
        slide(g, f);
        break;
    }
}

void run_action(vf3_retail *g, uint32_t f, uint32_t other)
{
    const uint32_t action = u32(g, f + F_ACTION);
    if (!action) return;
    switch (action >> 24) {
    case 0x00: /* just a motion */
        if (!u8(g, f + F_STEP)) {
            start_motion(g, f, motion_of(action));
            set_step(g, f, 1);
        }
        if (!u16(g, f + F_MOTION)) w32(g, f + F_ACTION, 0);
        break;
    case 0x01: stand(g, f, other); break;
    case 0x02: crouch(g, f, other); break;
    case 0x03: walk(g, f, 0); break;
    case 0x04: walk(g, f, 1); break;
    case 0x05: creep(g, f, other, 0); break;
    case 0x06: creep(g, f, other, 1); break;
    case 0x07: jump(g, f, other, action); break;
    case 0x08: guard(g, f, other); break;
    case 0x09: guard_low(g, f, other); break;
    case 0x0A: fall(g, f, action); break;
    case 0x0B: rise(g, f, action); break;
    case 0x0C: throw_other(g, f, other, action); break;
    case 0x0D: thrown(g, f, other, action); break;
    case 0x0E: stagger(g, f, action); break;
    case 0x0F: guarded(g, f, other, action); break;
    case 0x10: run(g, f); break;
    case 0x11: case 0x12: case 0x13:
        if (over(g, f)) w32(g, f + F_ACTION, 0);
        w32(g, f + F_REQUEST, 0);
        break;
    case 0x14: let_pass(g, f, other); break;
    case 0x15: miss(g, f, action); break;
    case 0x16: catch_blow(g, f, other); break;
    case 0x18: freeze(g, f, other); break;
    case 0x1A: break_off(g, f, other); break;
    case 0x1C: case 0x1D: off_edge(g, f, action); break;
    default: break;
    }
}

/* 0x0C0AF88C: goes on to the motion a button or a hit has called for. */
void run_follow_up(vf3_retail *g, uint32_t f)
{
    const uint32_t kind = u8(g, f + F_FOLLOW);
    if (!kind) return;
    if (kind == 0x1Fu) {
        start_motion(g, f, u32(g, f + F_FOLLOW_MOTION));
        return;
    }
    const uint32_t at = follow_up(g, f, kind);
    if (!at) {
        w8(g, f + F_FOLLOW, 0);
    } else if (packed16(g, at + 2u) <= u16(g, f + F_FRAME)) {
        start_motion(g, f, packed16(g, at + 4u));
        if (kind != 2u) w32(g, f + F_RESUME, 0);
    }
}
