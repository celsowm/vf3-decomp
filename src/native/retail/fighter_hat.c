#include "fighter_hat.h"

#include "fighter_core.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

enum {
    THINGS = 0x0C29BBC8, /* the task that has all that lies in the ring */
    T_COUNT = 0x14, T_LIST = 0x18, T_HATS = 0x6C, MOST_THINGS = 12,
    /* how all hats fly */
    HATS_BOUNCE = 0x10, HATS_SLIDE = 0x14, HATS_ROLL = 0x18, HATS_YAW = 0x1C, HATS_LIFT = 0x20,
    HATS_PUSH = 0x24, HATS_EACH = 0x28, HAT_SIZE = 0x50,
    /* one hat */
    HAT_KIND = 0, HAT_PLACE = 4, HAT_SINK = 0x14, HAT_RADIUS = 0x1C, HAT_OWNER = 0x20, HAT_TURNS = 0x24,
    HAT_TURNING = 0x2A, HAT_LIES = 0x30, HAT_TOUCHED = 0x38, HAT_SPEED = 0x44, LYING = 100,
    /* the fighter */
    F_HAT = 0x2070, F_TOP = 0x2368, F_BLOWN = 0x1000, KNOCKED = 1, FLIES = 2, LIES = 4, OFF = 7,
    F_BODY_POINTS = 0x138C, F_BODY_RADII = 0x12AC, BODY_POINTS = 28,
    /* the program's tables */
    HEIGHTS = 0x0C0F5BC0, PITCHES = 0x0C0F5AB0, LEVEL = 0x0C0F5CB0, ROLLS = 0x0C0F5B58,
    PITCH_SPEEDS = 0x0C0F5C90, YAW_SPEEDS = 0x0C0F5CD8, ROLL_SPEEDS = 0x0C0F5CB8,
    SHADOWS = 0x0C0F5C28, ACCESSORY_ROWS = 0x0C10F940, BONE_TO = 0x0C0FAA90, OWNERS = 0x0C1FD758,
    TAKA = 12
};

static uint32_t hats_of(const vf3_retail *g) { return u32(g, u32(g, THINGS) + T_HATS); }
static uint32_t hat_of(const vf3_retail *g, unsigned side) { return hats_of(g) + HATS_EACH + HAT_SIZE * side; }

void hats_begin(vf3_retail *g)
{
    const uint32_t hats = hats_of(g);
    wf(g, hats + HATS_YAW, 50000.0f);
    wf(g, hats + HATS_BOUNCE, 0.25f);
    wf(g, hats + HATS_PUSH, 0.5f);
    wf(g, hats + HATS_SLIDE, 0.75f);
    wf(g, hats + HATS_LIFT, 1.25f);
    wf(g, hats + HATS_ROLL, 100000.0f);
    for (unsigned side = 0; side < 2u; ++side) {
        const uint32_t hat = hat_of(g, side);
        w32(g, u32(g, side ? G_PLAYER_B : G_PLAYER_A) + F_HAT, 0);
        w32(g, hat + HAT_TOUCHED, 0);
        for (uint32_t i = 0; i < 3u; ++i) w16(g, hat + HAT_TURNS + 2u * i, 1);
        wf(g, hat + HAT_SPEED + 4u, 100000.0f);
    }
}

static void take_off(vf3_retail *g, uint32_t hat, uint32_t f) /* 0x0C086562, 0x0C08680A */
{
    static const uint8_t moves[3] = { HATS_PUSH, HATS_LIFT, HATS_PUSH };
    static const uint8_t turns[3] = { HATS_ROLL, HATS_YAW, HATS_ROLL };
    const uint32_t hats = hats_of(g);
    w32(g, f + F_HAT, (u32(g, f + F_HAT) & ~(uint32_t)(KNOCKED | LIES)) | FLIES);
    w32(g, hat + HAT_TOUCHED, 0);
    for (uint32_t i = 0; i < 3u; ++i) {
        const float speed = f32(g, f + F_BLOWN + 4u * i) * f32(g, hats + moves[i]);
        wf(g, hat + HAT_PLACE + 4u * i, f32(g, f + F_TOP + 4u * i));
        w16(g, hat + HAT_TURNS + 2u * i, 1);
        wf(g, hat + HAT_SPEED + 4u * i, speed);
        w16(g, hat + HAT_TURNING + 2u * i, (uint32_t)(int32_t)(speed * f32(g, hats + turns[i])));
    }
}

static uint32_t quarter(int32_t angle) { return angle > 0x4000 ? 3u : 0u; }

/* 0x0C086910: which way to turn to lie as the table says, and how fast. */
static void lie_down(vf3_retail *g, uint32_t hat, uint32_t i, uint32_t targets, uint32_t speeds)
{
    const int32_t from = s16(g, hat + HAT_TURNS + 2u * i);
    const uint32_t start = quarter(from);
    const int32_t to = s16(g, targets + 4u * start);
    int32_t speed = s16(g, speeds + 4u * start + 16u * quarter(to));
    if (from == to) speed = 0;
    else if (!speed) speed = from < to ? 0x400 : -0x400;
    w16(g, hat + HAT_TURNING + 2u * i, (uint32_t)(speed * 2));
    w16(g, hat + HAT_LIES + 2u * i, u16(g, targets));
}

static void start_to_lie(vf3_retail *g, uint32_t hat, uint32_t costume) /* 0x0C086870 */
{
    lie_down(g, hat, 2, u32(g, PITCHES + 4u * costume), PITCH_SPEEDS);
    lie_down(g, hat, 1, LEVEL, YAW_SPEEDS);
    lie_down(g, hat, 0, u32(g, ROLLS + 4u * costume), ROLL_SPEEDS);
}

static void settle(vf3_retail *g, uint32_t hat) /* 0x0C08675E */
{
    for (uint32_t i = 0; i < 3u; ++i) {
        const uint32_t turn = hat + HAT_TURNS + 2u * i, lies = u16(g, hat + HAT_LIES + 2u * i);
        const int32_t left = (int16_t)(lies - u16(g, turn));
        w16(g, turn, (int16_t)(left < 0 ? -left : left) < 0x800 ? lies
                                                                 : u16(g, turn) + u16(g, hat + HAT_TURNING + 2u * i));
    }
}

static void add_to_ring(vf3_retail *g, uint32_t hat) /* 0x0C0917FC */
{
    const uint32_t things = u32(g, THINGS), count = u32(g, things + T_COUNT);
    if (count == MOST_THINGS) return;
    w32(g, hat + HAT_KIND, LYING);
    w32(g, hat + HAT_OWNER, u32(g, OWNERS));
    w32(g, things + T_COUNT, count + 1u);
    w32(g, things + T_LIST + 4u * count, hat);
}

static void fly(vf3_retail *g, uint32_t hat, uint32_t f) /* 0x0C0865F2 */
{
    const uint32_t hats = hats_of(g), costume = u8(g, f + F_COSTUME);
    const float still = 0.0009999999f, height = f32(g, HEIGHTS + 4u * costume);
    float speed[3], to[3];
    wf(g, hat + HAT_SPEED + 4u, f32(g, hat + HAT_SPEED + 4u) - f32(g, G_GRAVITY));
    for (uint32_t i = 0; i < 3u; ++i) {
        speed[i] = f32(g, hat + HAT_SPEED + 4u * i);
        to[i] = f32(g, hat + HAT_PLACE + 4u * i) + speed[i];
    }
    const float ground = ground_height(g, to[0], -to[2]) + height;
    const int touched = (u32(g, hat + HAT_TOUCHED) & 1u) != 0;
    if (to[1] > ground) {
        if (!touched)
            for (uint32_t i = 0; i < 3u; ++i) {
                const uint32_t turn = hat + HAT_TURNS + 2u * i;
                w16(g, turn, u16(g, turn) + u16(g, hat + HAT_TURNING + 2u * i));
            }
        else settle(g, hat);
    } else {
        to[1] = ground;
        speed[0] *= f32(g, hats + HATS_SLIDE);
        speed[1] *= -f32(g, hats + HATS_BOUNCE);
        speed[2] *= f32(g, hats + HATS_SLIDE);
        for (uint32_t i = 0; i < 3u; ++i) wf(g, hat + HAT_SPEED + 4u * i, speed[i]);
        if (speed[0] > still || speed[1] > still || speed[2] > still) {
            if (!touched) {
                set32(g, hat + HAT_TOUCHED, 1);
                start_to_lie(g, hat, costume);
            }
        } else {
            w32(g, f + F_HAT, (u32(g, f + F_HAT) & ~(uint32_t)(KNOCKED | FLIES)) | LIES);
            wf(g, hat + HAT_SINK, -height);
            wf(g, hat + HAT_RADIUS, 0.19999999f);
            add_to_ring(g, hat);
        }
        settle(g, hat);
    }
    for (uint32_t i = 0; i < 3u; ++i) wf(g, hat + HAT_PLACE + 4u * i, to[i]);
}

/* 0x0C091980: a body in the way pushes it out, across the limb that touches it. */
static void push_aside(const vf3_retail *g, uint32_t f, float radius, float height, float *x, float *z)
{
    const uint32_t points = u32(g, f + F_BODY_POINTS);
    uint32_t nearest = BODY_POINTS + 1u;
    float closest = 5.0f;
    for (uint32_t i = 0; i <= BODY_POINTS; ++i) {
        const uint32_t p = points + 12u * i;
        const float dx = *x - f32(g, p), dy = height - f32(g, p + 4u), dz = *z - f32(g, p + 8u);
        const float square = dx * dx + dy * dy + dz * dz;
        if (f32(g, p + 4u) > height || !(closest > square)) continue;
        nearest = i;
        closest = square;
    }
    if (nearest > BODY_POINTS) return;
    const float thick = f32(g, f + F_BODY_RADII + 4u * nearest);
    const float reach = thick * thick + radius * radius;
    if (closest > reach) return;
    const uint32_t p = points + 12u * nearest;
    const uint32_t q = points + 12u * (uint32_t)(int8_t)u8(g, BONE_TO + nearest);
    const float px = f32(g, p), pz = f32(g, p + 8u), qx = f32(g, q), qz = f32(g, q + 8u);
    const float limb_x = px - qx, limb_z = pz - qz;
    const float length = limb_x * limb_x + limb_z * limb_z;
    const float along = (length == 0.0f ? 0.0f : inverse_length(length))
        * ((qx - *x) * limb_x + limb_z * (qz - *z));
    const float near_x = along * limb_x + px, near_z = along * limb_z + pz;
    float out_x = 0, out_z = 0, square = 100.0f;
    if (*x != near_x || *z != near_z) {
        out_x = *x - near_x;
        out_z = *z - near_z;
        square = out_x * out_x + out_z * out_z;
    }
    const float deep = reach - closest;
    const float push = (deep < 9.9999994e-08f ? 0.0f : sqrtf(deep)) * 0.29999998f;
    *x += push * out_x * inverse_length(square);
    *z += push * out_z * inverse_length(square);
}

static void lie(vf3_retail *g, uint32_t hat) /* 0x0C09182C */
{
    const uint32_t things = u32(g, THINGS), count = u32(g, things + T_COUNT);
    uint32_t i = 0;
    if (u32(g, hat + HAT_KIND) != LYING || count > MOST_THINGS) return;
    while (i < count && u32(g, things + T_LIST + 4u * i) != hat) ++i;
    if (i == count) return;
    const float radius = f32(g, hat + HAT_RADIUS), sink = f32(g, hat + HAT_SINK);
    float x = f32(g, hat + HAT_PLACE), z = f32(g, hat + HAT_PLACE + 8u);
    for (i = 0; i < count; ++i) { /* two things do not lie in one place */
        const uint32_t other = u32(g, things + T_LIST + 4u * i);
        if (other == hat) continue;
        float ox = f32(g, other + HAT_PLACE), oz = f32(g, other + HAT_PLACE + 8u);
        const float other_radius = f32(g, other + HAT_RADIUS);
        if (x == ox && z == oz) {
            ox += 0.01f;
            oz += 0.01f;
        }
        const float dx = x - ox, dz = z - oz, square = dx * dx + dz * dz;
        if (square > radius * radius + other_radius * other_radius) continue;
        const float per_length = inverse_length(square);
        x += ox * per_length * 0.049999997f; /* the game's own slip: not dx */
        z += dz * per_length * 0.049999997f;
    }
    const float height = f32(g, hat + HAT_PLACE + 4u) - sink - sink;
    push_aside(g, u32(g, G_PLAYER_A), radius, height, &x, &z);
    push_aside(g, u32(g, G_PLAYER_B), radius, height, &x, &z);
    wf(g, hat + HAT_PLACE, x);
    wf(g, hat + HAT_PLACE + 4u, ground_height(g, x, -z) - sink);
    wf(g, hat + HAT_PLACE + 8u, z);
}

void hats_step(vf3_retail *g)
{
    if (u32(g, G_PAUSE) & 0x80001u) return;
    for (unsigned side = 0; side < 2u; ++side) {
        const uint32_t f = u32(g, side ? G_PLAYER_B : G_PLAYER_A), hat = hat_of(g, side);
        if (u8(g, f + F_CHARACTER) == TAKA) continue;
        const uint32_t state = u32(g, f + F_HAT);
        if (state & LIES) {
            lie(g, hat);
            settle(g, hat);
        } else if (state & (FLIES | KNOCKED)) {
            if (!(state & FLIES)) take_off(g, hat, f);
            fly(g, hat, f);
        } else {
            for (uint32_t i = 0; i < 3u; ++i)
                wf(g, hat + HAT_PLACE + 4u * i, f32(g, f + F_TOP + 4u * i) + (i == 1u ? 0.19999999f : 0.0f));
        }
    }
}

static int is_off(const vf3_retail *g, uint32_t f)
{
    return u8(g, f + F_CHARACTER) != TAKA && (u32(g, f + F_HAT) & OFF);
}

void hat_draw(vf3_retail *g, uint32_t f, hair_piece piece, void *user)
{
    if (!is_off(g, f)) return;
    const uint32_t hat = hat_of(g, f != u32(g, G_PLAYER_A));
    const uint32_t row = u32(g, ACCESSORY_ROWS + 4u * u8(g, f + F_COSTUME));
    const uint32_t ry = 0x8000u - u16(g, hat + HAT_TURNS + 2u);
    const float sx = turn_sin(u16(g, hat + HAT_TURNS)), cx = turn_cos(u16(g, hat + HAT_TURNS));
    const float sy = turn_sin(ry), cy = turn_cos(ry);
    const float sz = turn_sin(u16(g, hat + HAT_TURNS + 4u)), cz = turn_cos(u16(g, hat + HAT_TURNS + 4u));
    const float matrix[16] = {
        cy * cz + sy * sx * sz, cx * sz, -sy * cz + cy * sx * sz, 0,
        -cy * sz + sy * sx * cz, cx * cz, sy * sz + cy * sx * cz, 0,
        sy * cx, -sx, cy * cx, 0,
        f32(g, hat + HAT_PLACE), f32(g, hat + HAT_PLACE + 4u), f32(g, hat + HAT_PLACE + 8u), 1
    };
    piece(user, u16(g, row + 4u), matrix);
}

void hat_shadow_draw(vf3_retail *g, uint32_t f, hair_piece piece, void *user)
{
    const uint32_t model = u32(g, SHADOWS + 4u * u8(g, f + F_COSTUME));
    if (!is_off(g, f) || !model) return;
    const uint32_t hat = hat_of(g, f != u32(g, G_PLAYER_A));
    const float x = f32(g, hat + HAT_PLACE), z = f32(g, hat + HAT_PLACE + 8u);
    const float matrix[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, x, ground_height(g, x, -z) + 0.015f, z, 1 };
    piece(user, model, matrix);
}
