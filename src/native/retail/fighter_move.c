/* Where the body goes: gravity, friction, the turn to the opponent, walls. */
#include "fighter_core.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

/* The body leaves the ground: from now on its root is where the hips are. */
void leave_ground(vf3_retail *g, uint32_t f, uint32_t *flags)
{
    uint32_t state = u32(g, f);
    if (!(state & S_AIRBORNE)) {
        w32(g, f + F_Y, u32(g, f + F_HIPS_Y));
        if (!(u8(g, f + F_JUMP_FLAGS) & 1u)) {
            w32(g, f + F_X, u32(g, f + F_HIPS));
            w32(g, f + F_Z, u32(g, f + F_HIPS_Z));
        }
    }
    w32(g, f, state | S_AIRBORNE | S_RISING);
    *flags |= M_JUMP;
}

void touch_ground(vf3_retail *g, uint32_t f, uint32_t *flags)
{
    if (!(u32(g, f) & S_AIRBORNE)) return;
    if (!(u8(g, f + F_JUMP_FLAGS) & 1u)) {
        float x = f32(g, f + 0x1D04u), z = f32(g, f + 0x1D0Cu);
        turn_pair(u16(g, f + F_ANGLE), &x, &z);
        wf(g, f + F_X, f32(g, f + F_X) - x);
        wf(g, f + F_Z, f32(g, f + F_Z) - z);
    }
    wf(g, f + 0x1D08u, f32(g, f + F_HIPS_Y) - f32(g, f + F_Y));
    clear32(g, f, S_AIRBORNE);
    *flags &= ~M_JUMP;
}

/* 0x0C0BFEE2: a body that flies into the wall.  Nonzero when it sticks there;
 * otherwise it bounces off. */
int hit_wall(vf3_retail *g, uint32_t f)
{
    const uint32_t flags2 = u32(g, f + F_FLAGS2), flags = u32(g, f + F_FLAGS);
    if (!(u32(g, f) & 0x20000u) || (flags2 & 0x80000000u) || stage(g) == 13u) return 0;
    const uint32_t thrown = flags & 0x1000u, facing = u16(g, f + F_FACE_ANGLE);
    const uint32_t from = (uint32_t)s16(g, f + 0x226Eu);
    if (thrown && s32_clock(g) > 0 && from <= u16(g, f + F_FRAME)) {
        const uint32_t damage = u8(g, f + F_DAMAGE);
        w16(g, f + F_STUN, u16(g, f + F_STUN_AFTER) + damage);
        w16(g, f + F_STUN_AFTER, 0);
        if (damage) {
            const uint32_t other = u32(g, u8(g, f + F_SIDE) ? G_PLAYER_A : G_PLAYER_B);
            lose_health(g, f, other, (int32_t)damage);
            const uint32_t hits = (u8(g, f + 0x2365u) + 1u) & 0xFFu;
            w8(g, f + 0x2365u, hits);
            count_damage(g, f, other, (int32_t)damage, hits);
            w8(g, f + F_DAMAGE, 0);
        }
    }
    const float height = f32(g, f + F_HIPS_Y) - f32(g, f + F_GROUND);
    const uint32_t wall = 0x8000u - (uint32_t)fighter_wall(g, f).angle;
    const uint32_t turn = (facing - wall + 0x1555u) & 0xFFFFu;
    const int face_down = (flags & 0x00100000u) != 0;
    uint32_t motion = 0;
    if (!thrown && height >= 0x1.333332p-1f) {
        if (turn < 0x2AABu) {
            if (face_down) motion = 0x42DAu;
        } else if ((turn ^ 0x8000u) < 0x2AABu && !face_down) {
            motion = height > 0x1.ccccccp-1f ? 0x469Eu : 0x46A2u;
        }
    }
    if (motion) {
        w16(g, f + F_ANGLE, wall ^ 0x8000u);
        w32(g, f + F_X, u32(g, f + F_HIPS));
        w32(g, f + F_Z, u32(g, f + F_HIPS_Z));
        const float rise = f32(g, f + F_SPEED_Y);
        if (!(0.0f > rise)) wf(g, f + F_SPEED_Y, rise * 0x1.999998p-2f);
        w8(g, f + F_FOLLOW, 0x1F);
        w32(g, f + F_FOLLOW_MOTION, motion);
    } else {
        const uint32_t sides = u8(g, f + F_WALL_HIT);
        const float x = f32(g, f + F_SPEED_X) * 0x1.999998p-2f;
        const float z = f32(g, f + F_SPEED_Z) * 0x1.999998p-2f;
        wf(g, f + F_SPEED_X, sides & 3u ? x * -1.0f : x);
        wf(g, f + F_SPEED_Z, sides & 12u ? z * -1.0f : z);
    }
    if (from < u16(g, f + F_FRAME)) {
        w32(g, f + F_FLAGS2, flags2 | 0x80000000u);
        const uint32_t sound = u32(g, 0x0C10F27Cu + 4u * stage(g));
        note_sound(g, sound);
        play_sound(g, sound);
        w32(g, u32(g, G_VIEW) + 0x480u, 0x3DCCCCCCu);
    }
    return motion != 0;
}

/* 0x0C0CA34C: which way is off the ring from here.  Sets the slide. */
typedef struct { float x, z; int32_t angle; } way_off;

static way_off nearest_way_off(vf3_retail *g, uint32_t f)
{
    const uint32_t over = u32(g, f + F_OVER_EDGE), touching = u32(g, f + 0x14E0u);
    uint32_t i = 0;
    while (i < 28u && !(over << i & 0x80000000u)) ++i;
    if (i == 28u)
        for (i = 0; i < 26u && !(touching << i & 0x80000000u);) ++i;
    const uint32_t point = u32(g, f + F_POINTS) + 12u * i;
    const float x = f32(g, point), z = -f32(g, point + 8u);
    int32_t angle;
    if (stage(g) == 15u) {
        angle = (int16_t)heading(g, z, x) - 0x4000;
    } else {
        angle = -nearest_wall(g, x, z).angle;
        angle += angle < 0 ? 0x8000 : -0x8000;
    }
    const uint32_t across = (uint32_t)angle + 0x4000u;
    return (way_off){ turn_cos(across) * 0x1.999998p-6f, turn_sin(across) * 0x1.999998p-6f, angle };
}

static way_off way_left(float x)
{
    const float speed = 0x1.999998p-6f;
    return x > 0.0f ? (way_off){ speed, 0.0f, -0x4000 } : (way_off){ -speed, 0.0f, 0x4000 };
}

static way_off way_by_stage(vf3_retail *g, uint32_t f)
{
    const float speed = 0x1.999998p-6f, slope_x = 0x1.62b958p-6f, slope_z = 0x1.999998p-7f;
    const float x = f32(g, f + F_HIPS), z = -f32(g, f + F_HIPS_Z);
    switch (stage(g)) {
    case 2: case 3: return way_left(x);
    case 4:
        if (!(x > -8.5f)) return (way_off){ -speed, 0.0f, 0x4000 };
        if (z > -0x1.ecccccp+2f || 0x1.166666p+2f > x) return nearest_way_off(g, f);
        return (way_off){ 0.0f, -speed, 0x8000 };
    case 5:
        if (-f32(g, f + F_HIPS_Z) > -x + 3.0f) return (way_off){ 2.0f * speed, 0.0f, -0x4000 };
        return (way_off){ 0.0f, -(2.0f * speed), 0x8000 };
    case 6:
        if (z > x + -0x1.47ae14p-4f) return (way_off){ -speed, 0.0f, 0x4000 };
        return (way_off){ 0.0f, -speed, 0x8000 };
    case 7: return z > 4.5f ? way_left(x) : nearest_way_off(g, f);
    case 8: case 14:
        return z > speed ? (way_off){ 0.0f, speed, 0 } : (way_off){ 0.0f, -speed, 0x8000 };
    case 9:
        if (!(5.0f > z)) return (way_off){ -slope_x, -slope_z, 0x5556 };
        if (z > x + 0x1.b33332p-1f) return (way_off){ -speed, 0.0f, 0x4000 };
        return (way_off){ 0.0f, -speed, 0x8000 };
    case 12:
        if (5.0f > x) return nearest_way_off(g, f);
        return z > 0.0f ? (way_off){ -slope_z, slope_x, 0 } : (way_off){ -slope_z, -slope_x, 0x8000 };
    default: return nearest_way_off(g, f);
    }
}

int32_t edge_angle(vf3_retail *g, uint32_t f)
{
    const int inside = !(u32(g, f + F_RING) & 0x20u) && !(u32(g, f) & 0x800u);
    const way_off way = inside ? way_by_stage(g, f) : nearest_way_off(g, f);
    wf(g, f + 0x2258u, way.x);
    wf(g, f + 0x225Cu, -way.z);
    return way.angle;
}

/* 0x0C0AF7DC: the motion waits for the ground, or jumps to where it lands. */
void time_landing(vf3_retail *g, uint32_t f)
{
    const uint32_t state = u32(g, f), frame = u16(g, f + F_FRAME), land = u16(g, f + F_JUMP_LAND);
    if (state & S_LANDED) {
        if (land && frame < land) {
            set32(g, f + F_FLAGS, M_RESTART);
            w16(g, f + F_FRAME, land);
        }
        return;
    }
    if (!(state & S_AIRBORNE)) return;
    if (0.0f > f32(g, f + F_SPEED_Y)) w32(g, f, state & ~S_RISING);
    const uint32_t due = land - u16(g, f + F_AIR_FRAMES) + 1u;
    if (((int32_t)due < 1 || due < frame) && u16(g, f + F_JUMP_TOP) < frame)
        w16(g, f + F_FRAME, frame - 1u);
}

/* ---- the turn to the opponent, 0x0C0AFB62 ---- */

typedef enum {
    STAY,
    TURN,  /* 5 degrees a frame, backs to each other when that is nearer */
    AIM,   /* as far as it takes, up to 90 degrees */
    TRACK, /* half a degree, and only what is in front */
    NUDGE, /* two degrees, the same */
    ALIGN  /* like TURN, to stand as the other one does */
} turn_way;

static turn_way track_or_turn(uint32_t other_flags) { return other_flags & 0x10000u ? TRACK : TURN; }

static turn_way choose_turn(const vf3_retail *g, uint32_t f, uint32_t other)
{
    const uint32_t flags = u32(g, f + F_FLAGS), flags2 = u32(g, f + F_FLAGS2);
    const uint32_t theirs = u32(g, other + F_FLAGS);
    const int attack = (flags & M_ATTACK) != 0, startup = (flags & M_STARTUP) != 0;
    if (flags & 8u) {
        if (attack) return track_or_turn(theirs);
        return 0x1.999998p-2f > f32(g, f + F_DISTANCE) ? TURN : AIM;
    }
    if ((flags2 & 1u) && attack && startup) return TURN;
    if (flags & 0x40000u) return track_or_turn(theirs);
    if ((flags & 0x200000u) || (flags2 & 0x40000u)) return TURN;
    if ((u32(g, other + F_HEADER) & 8u) || (u32(g, other + F_FLAGS2) & 0x6000u)) {
        if (flags2 & 0x80000u) return AIM;
        if (attack || s16(g, other + 0x226Cu) > 0) return STAY;
    }
    if (flags & 0x2000u) return startup ? ALIGN : STAY;
    if ((flags & 0x10000u) && attack) return TURN;
    if (flags & M_RECOVERY) {
        if (flags & M_JUMP) return STAY;
        return !(flags & 0x4000u) && (flags & 0x28000u) ? STAY : TURN;
    }
    if ((flags & 0x40880000u) == 0x40080000u || (flags & 0x4000u)) return track_or_turn(theirs);
    if ((theirs & 0x08020000u) == 0x08020000u) return TURN;
    if (!startup) {
        if (flags & 0x10000u) return track_or_turn(theirs);
        return flags & 2u ? NUDGE : STAY;
    }
    if (!attack) return STAY;
    if (!(u32(g, f + 0x1938u) & 0x80000000u)) return AIM;
    if (s16(g, other + 0x226Cu) > 0) return STAY;
    return theirs & 0x20024000u ? track_or_turn(theirs) : TURN;
}

void face_other(vf3_retail *g, uint32_t f, uint32_t other)
{
    const uint32_t state = u32(g, f), flags = u32(g, f + F_FLAGS), flags2 = u32(g, f + F_FLAGS2);
    const uint32_t theirs = u32(g, other + F_FLAGS);
    if ((state & 0x200u) || (flags & 0x20210u)) return;
    if ((flags & 0x08080000u) == 0x08080000u) return;
    if ((flags & 0x8000u) && !(flags & M_ATTACK) && (theirs & M_ATTACK) && (theirs & M_JUMP)) return;
    if (flags2 & 0x00100000u) return;

    uint32_t goal = u16(g, f + F_BEARING), from = u16(g, f + F_BODY_ANGLE);
    if (!(u32(g, other + F_FLAGS2) & 0x6000u) && !(theirs & 8u) && (flags2 & 0x80000u)
        && u8(g, other + F_ACTION_KIND) != 0x12u)
        goal += state & S_MIRRORED ? 0xE000u : 0x2000u;
    int32_t limit = 0x5FFA, step = 0x38E;
    const turn_way way = choose_turn(g, f, other);
    switch (way) {
    case STAY: return;
    case TURN: break;
    case AIM: limit = step = 0x3FFC; break;
    case TRACK: limit = 0x2AA8; step = 0x5B; break;
    case NUDGE: limit = 0x2AA8; step = 0x16C; break;
    case ALIGN:
        goal = u16(g, other + F_ANGLE);
        from = u16(g, f + F_ANGLE);
        break;
    }
    int32_t turn = (int16_t)(goal - from);
    if (turn < -limit || turn > limit) {
        if (way == TRACK || way == NUDGE) return;
        turn = (int16_t)(turn ^ 0x8000);
    }
    if (turn < -step) turn = -step;
    else if (turn > step) turn = step;
    if (!(state & S_AIRBORNE) || !(u8(g, f + F_JUMP_FLAGS) & 1u)) { /* about the hips */
        const float hips_x = f32(g, f + F_HIPS), hips_z = f32(g, f + F_HIPS_Z);
        float x = f32(g, f + F_X) - hips_x, z = f32(g, f + F_Z) - hips_z;
        turn_pair((uint32_t)turn, &x, &z);
        wf(g, f + F_X, hips_x + x);
        wf(g, f + F_Z, hips_z + z);
    }
    w16(g, f + F_ANGLE, u16(g, f + F_ANGLE) + (uint32_t)turn);
}

/* 0x0C0BF154: gravity, the slope, friction, water, and one step. */
void move_body(vf3_retail *g, uint32_t f)
{
    const uint32_t course = u32(g, G_STAGE_FLAGS), ring = u32(g, f + F_RING);
    const uint32_t flags = u32(g, f + F_FLAGS), ring_state = u8(g, f + F_RING_STATE);
    const float gravity = f32(g, G_GRAVITY), hips = f32(g, f + F_HIPS_Y);
    const float friction = f32(g, f + 0x2250u);
    float x = f32(g, f + F_SPEED_X), y = f32(g, f + F_SPEED_Y), z = f32(g, f + F_SPEED_Z);
    float push_x = f32(g, f + F_PUSH_X), push_z = f32(g, f + F_PUSH_Z);
    const float push_y = f32(g, f + F_PUSH_Y), moving_x = x + push_x, moving_z = z + push_z;
    uint32_t state = u32(g, f);
    if (course & 0x4000u) { /* the ring itself is a slope */
        if (!(ring & 0x40u)) {
            state &= ~0x800u;
            w32(g, f, state);
        } else if (!(state & S_AIRBORNE) && !(flags & 0x08003000u)) {
            const float slide = flags & 0x2C000u ? 8.0f : 32.0f;
            x += slide * (gravity * f32(g, f + 0x224Cu));
            z += slide * (gravity * f32(g, f + 0x2254u));
        }
    }
    if (!(flags & M_JUMP) && ((state & S_KO) || !(flags & 0x3000u))) {
        const float still = 0x1.ad7f28p-24f;
        float dry = 0x1.23d70ap-2f, wet = 0x1.655ae8p-3f;
        if (flags & 0x28000u) {
            dry = 0x1.e66666p-1f;
            wet = 0x1.29cbc2p-1f;
        } else if (fabsf(moving_x) > still || fabsf(moving_z) > still) {
            dry = 0x1.599998p-1f;
            wet = 0x1.a72f06p-2f;
        }
        if (ring & 0xC000u) {
            const float slick = ring & 0x8000u ? 0x1.f5f5f6p-1f : 0x1.faee40p-1f;
            dry *= slick;
            wet *= slick;
        }
        const float a = friction * dry, b = wet * (1.0f - friction);
        z = fmaf(b, z, z * a);
        x = fmaf(b, x, x * a);
        push_x = fmaf(b, push_x, push_x * a);
        push_z = fmaf(b, push_z, push_z * a);
    }
    int falls = 0;
    if (!(state & 1u)) y = 0.0f;
    else if (state & S_AIRBORNE) falls = 1;
    else if (u32(g, f + 0x14CCu)) y = 0.0f > y ? 0.0f : y;
    else if ((flags & 0x100u) || f32(g, f + F_Y) > f32(g, f + F_GROUND)) falls = 1;
    else y = 0.0f;
    if (falls) {
        y = y - gravity + push_y;
        const float floor = ring_floor(g);
        if (!(f32(g, f + 0x1B4u) + 0.25f - floor > 0.0f) && (course & 0x2000u)) { /* water */
            const float drag = 0x1.ccccccp-1f;
            if (u8(g, f + F_CHARACTER) == 9u) {
                y *= drag;
                x *= drag;
                z *= drag;
            } else if ((state & S_AIRBORNE) && !(ring & 4u)) {
                if (u8(g, f + F_ACTION_KIND) != 0x1Du) {
                    edge_angle(g, f);
                    w32(g, f + F_NEXT_REQUEST, 0x1D00089Eu);
                    w8(g, f + F_RING_STATE, ring_state & 0xFEu);
                }
                const float lift = (floor - hips + 0x1.8f5c28p-3f) * 0x1.2d7730p-9f;
                x *= drag;
                y = fmaf(0x1.e66666p-1f, y, lift);
                z *= drag;
            }
        }
    }
    wf(g, f + F_SPEED_X, x);
    wf(g, f + F_SPEED_Y, y);
    wf(g, f + F_SPEED_Z, z);
    wf(g, f + F_PUSH_X, push_x);
    wf(g, f + F_PUSH_Y, push_y);
    wf(g, f + F_PUSH_Z, push_z);
    wf(g, f + F_X, x + f32(g, f + F_X) + push_x);
    wf(g, f + F_Y, y + f32(g, f + F_Y));
    wf(g, f + F_Z, z + f32(g, f + F_Z) + push_z);
}

/* 0x0C0CC5E6: where eight joints were in the last frames. */
void keep_trail(vf3_retail *g, uint32_t f)
{
    enum { FRAMES = 0x1848 };
    if (u32(g, G_PAUSE) & 0x80001u) return;
    const uint32_t oldest = u32(g, f + FRAMES + 12u);
    for (uint32_t i = 0; i < 8u; ++i) {
        const uint32_t joint = f + (uint32_t)s16(g, 0x0C1139B8u + 2u * i);
        for (uint32_t at = 0; at < 0x40u; at += 4u)
            w32(g, oldest + 0x40u * i + at, u32(g, joint + at));
    }
    for (uint32_t i = 3; i; --i) w32(g, f + FRAMES + 4u * i, u32(g, f + FRAMES + 4u * i - 4u));
    w32(g, f + FRAMES, oldest);
}

/* 0x0C0AFF76: what the other one and the pad see of this frame. */
void settle_state(vf3_retail *g, uint32_t f)
{
    const uint32_t flags = u32(g, f + F_FLAGS), header = u32(g, f + F_HEADER);
    const uint32_t kind = u8(g, f + F_ACTION_KIND), way = u16(g, f + F_MOTION_A);
    const int early = u16(g, f + F_FRAME) <= u16(g, f + F_LENGTH) >> 1;
    uint32_t state = u32(g, f);
    w16(g, f + F_BODY_ANGLE, u16(g, f + F_ANGLE) + (flags & M_TURNS ? u16(g, f + F_TURN) : 0u));
    int low; /* counts as crouching */
    if (!(flags & M_CROUCH)) {
        low = kind != 0x12u && (way & 0x80u) && early;
    } else {
        low = (header & M_ATTACK) || kind == 0x12u || (way & 0x80u) || !early;
        if (!(header & M_ATTACK) && kind == 0x12u) w16(g, f + F_MOTION_A, way | 0x80u);
    }
    state = low ? state | 0x00800000u : state & ~0x00800000u;

    const int free_again = (u32(g, f + F_FLAGS2) & 0x01401000u) || (flags & 0x00802008u);
    const int still_hit = (flags & M_BUSY) || (state & S_HELPLESS) || s16(g, f + F_STUN) > 0
                       || s16(g, f + 0x2266u)
                       || (!(header & 0x80000000u) && u16(g, f + F_FRAME) == u16(g, f + F_RECOVERY_END));
    if (free_again || !still_hit) {
        w8(g, f + F_JUGGLE_HITS, 0);
        w8(g, f + 0x2365u, 0);
        w8(g, f + 0x23A4u, 0);
        w8(g, f + F_LAUNCHES, 0);
    }
    if ((header & M_ATTACK) && (flags & 0x10000u) && !(flags & M_ATTACK))
        w32(g, f + F_FLAGS, flags & ~0x10000u);
    w32(g, f, state);
}
