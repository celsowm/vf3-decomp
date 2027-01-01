/* 0x0C0BF4F2: whether the fighter still stands on the ring, and the fall when
 * not.  A fall is a request of kind 29 whose motion depends on how the body
 * lies and which way it goes over; the lists are at 0x0C10FC50. */
#include "fighter_core.h"

#pragma STDC FP_CONTRACT OFF

enum {
    WALK_OFF, BACK_OFF,       /* from the feet, facing out or in */
    LYING_IN, LYING_IN_DOWN, LYING_OUT, LYING_OUT_DOWN, /* at rest on the ground */
    FALL_IN, FALL_IN_DOWN, FALL_OUT, FALL_OUT_DOWN,     /* thrown or knocked down */
    CROUCH_OFF,
    TOUCHING = 0x14E0, BODY_TOUCH = 0x13B4,             /* bits of body points */
    EDGE_POINTS = 0xD807C780,
    KNEEL_A = 0xAF7, KNEEL_B = 0x424                    /* motions that stay out of this */
};

typedef struct {
    vf3_retail *g;
    uint32_t f, other, falls;
    uint32_t state, flags;
    int turned; /* -1: goes over mirrored */
} edge;

static void request_fall(edge *e, unsigned which)
{
    w32(e->g, e->f + F_NEXT_REQUEST, u32(e->g, e->falls + 4u * which));
}

static void set_ring_state(edge *e, uint32_t value) { w8(e->g, e->f + F_RING_STATE, value); }

/* How far an angle of the record is from the way off the ring, 0 to 0x8000. */
static int32_t away_from(edge *e, uint32_t field, int32_t way)
{
    int32_t turn = s16(e->g, e->f + field) - way;
    if (turn < 0) turn = -turn;
    return turn > 0x8000 ? 0x10000 - turn : turn;
}

static void over_done(edge *e)
{
    if ((e->state & S_MIRRORED) && e->turned == -1) e->state ^= S_MIRRORED;
}

static void step_off(edge *e, int turned)
{
    e->turned = turned;
    if (away_from(e, F_FACE_ANGLE, edge_angle(e->g, e->f)) > 0x4000) {
        request_fall(e, BACK_OFF);
        e->turned = ~e->turned;
        set_ring_state(e, 2);
    } else {
        request_fall(e, WALK_OFF);
        set_ring_state(e, 3);
    }
    over_done(e);
}

static void crouch_off(edge *e)
{
    e->turned = 0;
    edge_angle(e->g, e->f);
    request_fall(e, CROUCH_OFF);
    set_ring_state(e, 1);
}

static void land(edge *e)
{
    w32(e->g, e->f, e->state);
    touch_ground(e->g, e->f, &e->flags);
    e->state = u32(e->g, e->f);
}

static void come_down(edge *e, int stops) /* stops: and stays where it came down */
{
    vf3_retail *g = e->g;
    const uint32_t f = e->f;
    const int rolling = u8(g, f + F_ACTION_KIND) == 0x1Du;
    e->state |= S_LANDED;
    w32(g, f + F_Y, u32(g, f + F_GROUND));
    w32(g, f + F_SPEED_Y, 0);
    if (stops) {
        w32(g, f + F_SPEED_X, 0);
        w32(g, f + F_SPEED_Z, 0);
    }
    if (!rolling || (stops && !(e->state & S_RING_OUT))) land(e);
}

/* Falls past the edge of the ring.  near: as good as on the ground already. */
static void fall_past_edge(edge *e, int near)
{
    vf3_retail *g = e->g;
    const uint32_t f = e->f, touch = u32(g, f + BODY_TOUCH);
    if (e->flags & 0x28000u) {
        int out;
        if ((e->state & 0x20000u) || !u32(g, f + F_CONTACTS)) return;
        const int32_t way = edge_angle(g, f);
        if (e->state & 0x800u) {
            if (f32(g, f + 0x2270u) > f32(g, f + F_HIPS_Y) + 1.0f) return;
            out = away_from(e, F_FACE_ANGLE, way) <= 0x4000;
        } else if (touch & 0xFC000u) {
            if (!(u32(g, f + 0x189Cu) & u32(g, f + 0x18B8u) & 4u)) return;
            out = 0;
        } else if (touch & 0xD1000000u) {
            if (!(u32(g, f + 0x185Cu) & u32(g, f + 0x1860u) & 4u)) return;
            out = 1;
        } else {
            goto height;
        }
        const int face_down = (e->flags & 0x00100000u) != 0;
        if (out) {
            request_fall(e, face_down ? FALL_OUT_DOWN : FALL_OUT);
            set_ring_state(e, face_down ? 1 : 3);
        } else {
            request_fall(e, face_down ? FALL_IN_DOWN : FALL_IN);
            if (face_down) set_ring_state(e, 2);
        }
        come_down(e, 0);
        return;
    }
height:
    if (f32(g, f + F_HIPS_Y) > f32(g, f + F_GROUND) + 1.0f) {
        if (touch) step_off(e, 1);
    } else if (touch) {
        come_down(e, 0);
    } else if (near) {
        come_down(e, 1);
    }
}

static void in_the_air(edge *e, uint32_t inside)
{
    vf3_retail *g = e->g;
    const uint32_t f = e->f;
    if (e->state & S_RISING) return;
    const float reach = (inside ? 0x1.47ae14p-6f : 0.5f) + f32(g, f + F_GROUND);
    const float y = f32(g, f + F_Y);
    float last = f32(g, f + F_JUMP_HEIGHT), limit = reach + last;
    int near = 0;
    if ((e->flags & 0x200u) && !(e->flags & M_RECOVERY)) {
        last = f32(g, e->other + 0x12E0u);
        limit = last + limit;
    }
    if (limit > y) {
        near = 1;
        last = f32(g, f + 0x1D08u);
        if (reach + last > y) {
            come_down(e, 1);
            return;
        }
    }
    if (!u32(g, f + F_CONTACTS) && stage(g) == 1u) {
        /* the original compares whatever height it had at hand with the floor */
        if (!inside || last - ring_floor(g) > 0.0f || !(e->state & S_RING_OUT)
            || u8(g, f + F_ACTION) != 0x1Du)
            return;
        request_fall(e, WALK_OFF);
        come_down(e, 0);
    } else if (!inside) {
        fall_past_edge(e, near);
    } else if (near) {
        come_down(e, 1);
    }
}

/* Flat on the ground, half over the edge. */
static void lie_at_edge(edge *e, float height)
{
    vf3_retail *g = e->g;
    const uint32_t f = e->f, touching = u32(g, f + TOUCHING);
    if (e->state & 0x20000u) return;
    if (!(e->state & 0x800u) || (u8(g, f + F_RING_STATE) & 0x20u)) {
        if (!touching) {
            if (0.0f > height - ring_floor(g) || (u32(g, f + F_RING) & 0x24u)) return;
        } else if (!(touching & EDGE_POINTS)) {
            return;
        }
        if (!(e->flags & M_JUMP) && (e->flags & 0x1000u)
            && u16(g, e->other + F_FRAME) >= u16(g, e->other + F_JUMP_LAND))
            return;
    }
    const int out = away_from(e, F_ANGLE, edge_angle(g, f)) < 0x4000;
    const int face_down = (e->flags & 0x00100000u) != 0, at_rest = (e->flags & 0x8000u) != 0;
    if (!at_rest && out != face_down) { /* the head goes over first */
        const uint32_t face = u16(g, f + F_FACE_ANGLE);
        if ((int16_t)(u16(g, f + F_ANGLE) - face + 0x4000u) < 0) w16(g, f + F_FACE_ANGLE, face + 0x8000u);
    }
    request_fall(e, (at_rest ? LYING_IN : FALL_IN) + (out ? 2u : 0u) + (face_down ? 1u : 0u));
    if (out) set_ring_state(e, 1);
    else if (face_down) set_ring_state(e, 2);
}

static void on_the_feet(edge *e, uint32_t inside, float height)
{
    vf3_retail *g = e->g;
    const uint32_t f = e->f, touching = u32(g, f + TOUCHING);
    if (!u32(g, f + F_CONTACTS)) { /* nothing below */
        if (u32(g, f + F_HEADER) & M_JUMP) e->flags |= M_JUMP;
        if ((touching & EDGE_POINTS) && (e->flags & 4u)) {
            step_off(e, e->state & 0x200000u ? -1 : 0);
            return;
        }
        const uint32_t motion = u16(g, f + F_MOTION);
        if (inside || motion == KNEEL_A || motion == KNEEL_B || (e->state & 0x20000u)
            || (u8(g, f + F_ACTION_KIND) == 10u && u8(g, f + F_STEP) == 4u))
            return;
        w32(g, f, e->state);
        leave_ground(g, f, &e->flags);
        e->state = u32(g, f);
        e->flags |= 0x100u;
        const uint32_t now = u32(g, f + F_POINTS) + 0x9Cu, before = u32(g, f + 0x1390u) + 0x9Cu;
        wf(g, f + F_SPEED_X, f32(g, now) - f32(g, before)); /* goes on as it went */
        wf(g, f + F_SPEED_Z, f32(g, now + 8u) - f32(g, before + 8u));
        if (e->flags & 0x20u) crouch_off(e);
        else step_off(e, 1);
        return;
    }
    e->flags &= ~M_JUMP;
    if (u32(g, f + F_ENDED_FLAGS) & M_JUMP) {
        if (!inside) {
            fall_past_edge(e, 1);
            return;
        }
        if (!(u32(g, G_PHASE) & DEMO) && !(u32(g, G_MODE) & DEMO)) w32(g, f + F_SPEED_Y, 0);
        w32(g, f + F_Y, u32(g, f + F_GROUND));
    }
    if ((e->flags & 0x28000u) || ((e->flags & 0x2000u) && u16(g, f + F_MOTION_B) == 4u)) {
        lie_at_edge(e, height);
        return;
    }
    if (e->state & 0x20000u) return;
    const uint32_t points = touching | u32(g, f + F_OVER_EDGE);
    if (e->flags & 0x20u) {
        if (points & 0x01080000u) crouch_off(e);
    } else if (points & 0x20u) {
        step_off(e, -1);
    } else if (points & 0x1000u) {
        step_off(e, 0);
    }
}

/* Out of the ring: this round is lost, when the other one has not lost yet. */
static void ring_out(edge *e)
{
    vf3_retail *g = e->g;
    const uint32_t f = e->f, mode = u32(g, G_MODE);
    e->state |= S_RING_OUT;
    if (!(u8(g, e->other + F_RING_STATE) & 8u)) w8(g, f + F_RING_STATE, u8(g, f + F_RING_STATE) | 8u);
    if ((mode & 0xC00u) || !(mode & 0x03000000u) || !(u32(g, G_PHASE) & 0x00C00000u)) return;
    const uint32_t lost = u8(g, f + F_SIDE) ? u32(g, e->other + F_ENDED_STATE)
                                            : u32(g, e->other) | u32(g, f);
    const uint32_t events = u32(g, G_EVENTS);
    if ((lost & S_KO) || (events & 0x80000400u)) return;
    if (u16(g, f + 0x2306u) == KNEEL_A && !(f32(g, f + F_HIPS_Y) - ring_floor(g) > 0.0f)) {
        set32(g, e->other, S_KO | S_RING_OUT);
        w16(g, e->other + F_HEALTH, 0);
    }
    e->state |= S_KO;
    w32(g, G_EVENTS, events | 0x400u);
    w16(g, f + F_HEALTH, 0);
}

static int went_out(const edge *e, uint32_t motion, float *height)
{
    const vf3_retail *g = e->g;
    const uint32_t f = e->f, ring = u32(g, f + F_RING);
    const int below = !(*height - ring_floor(g) > 0.0f);
    if (motion != KNEEL_A && motion != KNEEL_B && u8(g, f + F_CHARACTER) != 9u
        && (u32(g, G_STAGE_FLAGS) & 0x2000u))
        return !(0.0f > f32(g, f + F_SPEED_Y)) && below && (e->state & S_AIRBORNE) && !(ring & 4u);
    if (!u32(g, f + F_OVER_EDGE)) return 0;
    if (!(ring & 0x20u)) return below && (u8(g, f + F_RING_STATE) & 0x40u);
    if (!(e->state & 0x800u)) return 0;
    const uint32_t points = u32(g, f + F_POINTS);
    const float limit = f32(g, f + 0x2270u) - 0.5f;
    for (uint32_t i = 0; i < 28u; ++i) {
        *height = f32(g, points + 12u * i + 4u) - f32(g, f + 0x12ACu + 4u * i);
        if (limit > *height) return 1;
    }
    return 0;
}

void check_ring(vf3_retail *g, uint32_t f)
{
    if ((u32(g, G_PAUSE) & 0x80001u) || !(u32(g, f) & S_UPDATED)) return;
    const uint32_t other = u32(g, u8(g, f + F_SIDE) ? G_PLAYER_A : G_PLAYER_B);
    const uint32_t character = u8(g, f + F_CHARACTER), motion = u16(g, f + F_MOTION);
    edge e = { .g = g, .f = f, .other = other, .state = u32(g, f) & ~S_LANDED,
               .flags = u32(g, f + F_FLAGS), .falls = 0x0C10FC7Cu };
    if (character != 9u) {
        if (u32(g, G_STAGE_FLAGS) & 0x2000u) e.falls = 0x0C10FC50u;
        else if (character == 12u) e.falls = 0x0C10FCA8u;
    }
    if (motion == KNEEL_A && u16(g, f + F_FRAME) < 0x40u) return;

    const uint32_t ring = u32(g, f + F_RING), inside = ring & 4u;
    uint32_t ring_state = u8(g, f + F_RING_STATE);
    if (!inside && (!(ring & 0x20u) || (e.state & 0x800u))) {
        if (!(u8(g, other + F_RING_STATE) & 0x40u)) ring_state |= 8u;
        ring_state |= 0x40u;
    } else {
        ring_state &= 0xB7u;
    }
    float height = f32(g, f + F_HIPS_Y);
    if ((e.state & 0x800u) && !(height + 0x1.999998p-3f > f32(g, f + 0x2270u))) ring_state |= 0x20u;
    w8(g, f + F_RING_STATE, ring_state);

    if (went_out(&e, motion, &height)) ring_out(&e);
    if (!(e.flags & 0x100u)) {
        if (e.state & S_AIRBORNE) in_the_air(&e, inside);
        else on_the_feet(&e, inside, height);
    }
    w32(g, f, e.state);
    w32(g, f + F_FLAGS, e.flags);
}
