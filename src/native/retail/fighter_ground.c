/* The ground: how high it is, what kind it is, and what it asks of the feet. */
#include "fight_number.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

enum { G_GRID = 0x0C1B9610, G_CELLS = 0x0C29BEB4, G_LISTS = 0x0C113A0C, G_RAFT = 0x0C29BBC8 };
enum { KIND_RING = 4 }; /* of what is below a point */

/* 0x0C068D54: two stages are drawn larger than their ground, and the widest
 * one repeats it every 20. */
static void fold(const vf3_retail *g, float *x, float *z)
{
    const uint32_t where = stage(g);
    if (where == 2u || where == 7u) {
        *x *= 0x1.89d89ep-1f;
        *z *= 0x1.89d89ep-1f;
    } else if (where == 13u) {
        for (unsigned axis = 0; axis < 2u; ++axis) {
            float *at = axis ? z : x;
            int32_t tens = (int32_t)(*at * 0x1.999998p-4f);
            if (tens & 1) tens += tens < 0 ? -1 : 1;
            *at -= (float)(tens * 10);
        }
    }
}

/* ---- the raft of stage 11 ---- */

/* 0x0C087A40: the plank at a place, or 0.  Its matrix comes first. */
enum { PLANKS = 8, PLANK = 0xB0, PLANK_SIZE = 0x98, PLANK_X = 0xA0, PLANK_Y = 0xA4, PLANK_Z = 0xA8 };
static uint32_t plank_at(const vf3_retail *g, float x, float z)
{
    const float edge = 0x1.47ae14p-7f;
    const uint32_t raft = u32(g, u32(g, G_RAFT) + 0x94u);
    if (!raft) return 0;
    for (uint32_t i = 0; i < PLANKS; ++i) {
        const uint32_t plank = raft + 0xD4u + i * PLANK;
        const float half_x = 0.5f * f32(g, plank + PLANK_SIZE), half_z = 0.5f * f32(g, plank + PLANK_SIZE + 4u);
        const float middle_x = f32(g, plank + PLANK_X), middle_z = f32(g, plank + PLANK_Z);
        if (edge > x - (half_x + middle_x) && edge > z - (half_z + middle_z)
            && x - (middle_x - half_x) > -edge && z - (middle_z - half_z) > -edge) return plank;
    }
    return 0;
}

/* One line of the plank's matrix with a point, or with a direction. */
static float along(const vf3_retail *g, uint32_t line, float x, float y, float z, int point)
{
    return sum3(f32(g, line), x, f32(g, line + 16u), y, f32(g, line + 32u), z,
                point ? f32(g, line + 48u) : 0.0f);
}

/* 0x0C087ACE: the height turns with the plank it is on. */
float height_on_raft(vf3_retail *g, float x, float z, float height)
{
    const uint32_t plank = plank_at(g, x, z);
    if (!plank) return height;
    return along(g, plank + 4u, x - f32(g, plank + PLANK_X), height - f32(g, plank + PLANK_Y),
                 (z - f32(g, plank + PLANK_Z)) * -1.0f, 1);
}

/* ---- height ---- */

/* 0x0C068E0E: between four posts of the stage's grid, five to a metre. */
float ground_height(vf3_retail *g, float x, float z)
{
    const uint32_t grid = u32(g, G_GRID);
    fold(g, &x, &z);
    if (!grid) return fabsf(x) > 6.0f || fabsf(z) > 6.0f ? -0.5f : 0.0f;
#ifdef VF3_SOFT_FLOAT
    const num most = N(12.0f);
    union { float f; uint32_t u; } at_x = { x }, at_z = { z }, high;
    num nx = vf3_number(at_x.u), nz = vf3_number(at_z.u);
    nx = 5 * (nx < -most ? -most : nx > most ? most : nx) + N(64.0f);
    nz = 5 * (nz < -most ? -most : nz > most ? most : nz) + N(64.0f);
    const uint32_t near = grid + 4u * (uint32_t)((nx >> 16 & 127) + ((nz >> 16 & 127) << 7));
    high.u = u32(g, near);
    if (high.u != u32(g, near + 4u) || high.u != u32(g, near + 512u) || high.u != u32(g, near + 516u)) {
        const num part = nx & 65535, a = vf3_number(high.u), c = rn(g, near + 512u);
        const num upper = a + times(rn(g, near + 4u) - a, part), lower = c + times(rn(g, near + 516u) - c, part);
        high.u = vf3_bits(upper + times(lower - upper, nz & 65535));
    }
    return stage(g) == 11u ? height_on_raft(g, x, z, high.f) : high.f;
#endif
    if (!(x > -12.0f)) x = -12.0f;
    if (!(z > -12.0f)) z = -12.0f;
    if (!(12.0f > x)) x = 12.0f;
    if (!(12.0f > z)) z = 12.0f;
    const float across = fmaf(5.0f, x, 64.0f), down = fmaf(5.0f, z, 64.0f);
    const int32_t column = (int32_t)across, row = (int32_t)down;
    const uint32_t post = grid + 4u * (uint32_t)((column & 127) + ((row & 127) << 7));
    const float u = across - (float)column, v = down - (float)row, back_u = 1.0f - u, back_v = 1.0f - v;
    const float left = fmaf(v, f32(g, post + 512u) * back_u, f32(g, post) * back_u * back_v);
    const float right = fmaf(v, f32(g, post + 516u) * u, f32(g, post + 4u) * u * back_v);
    const float height = left + right;
    return stage(g) == 11u ? height_on_raft(g, x, z, height) : height;
}

/* ---- kind ---- */

/* 0x0C068F92: on which side of the line from a to b a point is. */
static unsigned side_of(const vf3_retail *g, num x, num z, uint32_t a, uint32_t b)
{
    const num ax = rn(g, a), az = rn(g, a + 8u), bx = rn(g, b), bz = rn(g, b + 8u);
#ifdef VF3_SOFT_FLOAT
    const int64_t area = (int64_t)(az - z) * (bx - ax) - (int64_t)(ax - x) * (bz - az);
#else
    const float area = (az - z) * (bx - ax) - (ax - x) * (bz - az);
#endif
    return area > 0 ? 1u : area == 0 ? 0u : 2u;
}

/* 0x0C069002: is the point over this face?  One of three corners or four. */
static int over_face(const vf3_retail *g, uint32_t entry, num x, num z)
{
    const uint32_t lists = u32(g, G_LISTS), face = u32(g, entry + 4u) + lists;
    if (u32(g, entry) & 1u) return 1;
    if (!(u32(g, face + 0x18u) << 1)) return 0; /* upright */
    uint32_t corner[4];
    for (uint32_t i = 0; i < 4u; ++i) corner[i] = u32(g, face + 4u + 4u * i) + lists;
    const unsigned first = side_of(g, x, z, corner[0], corner[1]) | side_of(g, x, z, corner[1], corner[2]);
    /* within when it is on the same side of them all, and not on every line */
    if (first == 3u) return 0;
    const unsigned three = first | side_of(g, x, z, corner[2], corner[0]);
    if (three == 1u || three == 2u) return 1;
    if (u32(g, face) & 1u) return 0;
    const unsigned four = first | side_of(g, x, z, corner[2], corner[3]) | side_of(g, x, z, corner[3], corner[0]);
    return four == 1u || four == 2u;
}

/* 0x0C06911C: the kind of ground below a point, and which way is up there. */
uint32_t ground_below(vf3_retail *g, float x, float z, float normal[3])
{
    const uint32_t cells = u32(g, G_CELLS), where = stage(g);
    float up[3] = { 0.0f, 1.0f, 0.0f };
    uint32_t kind = 0;
    z = -z;
    fold(g, &x, &z);
    if (cells) {
        kind = 1;
        if (14.0f > x && 14.0f > z && x > -14.0f && z > -14.0f) {
            const uint32_t column = (uint32_t)(int32_t)(x + 16.0f) & 31u, row = (uint32_t)(int32_t)(z + 16.0f) & 31u;
            const uint32_t list = u32(g, cells + 4u * (row << 5 | column));
            kind = 2;
#ifdef VF3_SOFT_FLOAT
            const union { float f; uint32_t u; } bits_x = { x }, bits_z = { z };
            const num over_x = vf3_number(bits_x.u), over_z = vf3_number(bits_z.u);
#else
            const float over_x = x, over_z = z;
#endif
            if (list != 0xFFFFFFFFu)
                for (uint32_t entry = list + u32(g, G_LISTS); u32(g, entry) != 0xFFFFFFFFu; entry += 8u) {
                    if (!over_face(g, entry, over_x, over_z)) continue;
                    const uint32_t face = u32(g, entry + 4u) + u32(g, G_LISTS);
                    for (uint32_t i = 0; i < 3u; ++i) up[i] = f32(g, face + 0x14u + 4u * i);
                    kind = (u32(g, face) << 1) & 0x1FFFCu;
                    break;
                }
        }
        if (where == 13u) kind |= KIND_RING;
        else if (where == 11u && normal) {
            const uint32_t plank = plank_at(g, x, z);
            const float flat[3] = { up[0], up[1], up[2] };
            for (uint32_t i = 0; plank && i < 3u; ++i)
                up[i] = along(g, plank + 4u * i, flat[0], flat[1], flat[2], 0);
        }
    }
    for (unsigned i = 0; normal && i < 3u; ++i) normal[i] = up[i];
    return kind;
}

/* 0x0C0CA6C6: what is below the hips and below the outer points, and the
 * middle of their slopes. */
void probe_ring(vf3_retail *g, uint32_t f)
{
    enum { MANY = 0x0C0EA1B0, FEW = 0x0C0EA1DA, SLOPE = 0x224C };
    const uint32_t where = stage(g), points = u32(g, f + F_POINTS);
    const int few = where == 4u || where == 1u;
    const uint32_t list = few ? FEW : MANY, count = few ? 7u : 13u;
    float normal[3], sum[3];
    if (rests(g, f)) return;
    w32(g, f + F_RING, ground_below(g, f32(g, f + F_HIPS), f32(g, f + F_HIPS_Z), sum));
    sum[2] = -sum[2];
    for (uint32_t i = 0; i < count; ++i) {
        const uint32_t which = u8(g, list + i), p = points + 12u * which;
        const float x = f32(g, p), z = f32(g, p + 8u);
        uint32_t kind;
        if (where == 15u) kind = fmaf(z, z, x * x) > 64.0f ? 0x4000u : 0x4004u;
        else {
            kind = ground_below(g, x, z, normal);
            sum[0] += normal[0];
            sum[1] += normal[1];
            sum[2] -= normal[2];
        }
        w32(g, f + F_GROUND_KINDS + 4u * which, kind);
    }
    for (uint32_t i = 0; i < 3u; ++i)
        wf(g, f + SLOPE + 4u * i, where == 15u ? sum[i] : sum[i] * (few ? 0.125f : 0x1.249248p-4f));
}

/* ---- what the ground asks of the body ---- */

enum { /* F_FOOTING's bits; reach_ground() goes by them */
    LIES = 0x01, LEFT_FOOT = 0x02, RIGHT_FOOT = 0x04, LEFT_HAND = 0x08, RIGHT_HAND = 0x10,
    FOLLOWS = 0x20, LEGS_OUT = 0x40, HEAD_OUT = 0x80, LEFT_RISEN = 0x100, RIGHT_RISEN = 0x200,
    LEFT_STANDS = 0x400, RIGHT_STANDS = 0x800
};
enum { F_LOWER_FOOT = 0x1594, F_HIGHER_FOOT = 0x1598, F_TILT_SIDE = 0x22BC, F_TILT = 0x22BE,
       F_CHEST_TILT = 0x22E4, F_LEFT_ANKLE = 0x22E8, F_RIGHT_ANKLE = 0x22EA, F_FOOTING = 0x1FDD };
enum { TOES_LEFT = 20, TOES_RIGHT = 27, HAND_LEFT = 7, HAND_RIGHT = 12, FOOT_LEFT = 19, FOOT_RIGHT = 26 };

static float height_at(vf3_retail *g, uint32_t place)
{
    return ground_height(g, f32(g, place), -f32(g, place + 8u));
}
static float below(const vf3_retail *g, uint32_t f, uint32_t i) { return f32(g, f + F_HEIGHTS + 4u * i); }
static float bottom(const vf3_retail *g, uint32_t f, uint32_t i)
{
    return f32(g, u32(g, f + F_POINTS) + 12u * i + 4u) - f32(g, f + F_RADII + 4u * i);
}
static int32_t slope(vf3_retail *g, float rise, float run, int32_t low, int32_t high)
{
    const int32_t angle = (int16_t)heading(g, rise, run);
    return angle > high ? high : angle < low ? low : angle;
}

/* One of the feet.  `gap` is how much further apart than usual they are. */
static uint32_t place_foot(vf3_retail *g, uint32_t f, unsigned right, float gap)
{
    static const struct { uint8_t foot, toes; uint16_t risen, stands, on, heel, angle; } feet[2] = {
        { FOOT_LEFT, TOES_LEFT, LEFT_RISEN, LEFT_STANDS, LEFT_FOOT, 0x22EC, F_LEFT_ANKLE },
        { FOOT_RIGHT, TOES_RIGHT, RIGHT_RISEN, RIGHT_STANDS, RIGHT_FOOT, 0x22F8, F_RIGHT_ANKLE }
    };
    const uint32_t foot = feet[right].foot, p = u32(g, f + F_POINTS) + 12u * foot;
    const float ground = below(g, f, foot), near = 0x1.999998p-5f;
    uint32_t footing = 0;
    if (!(bottom(g, f, foot) - near > ground && bottom(g, f, feet[right].toes) - near > ground))
        footing |= feet[right].risen;
    if (!(ground_below(g, f32(g, p), f32(g, p + 8u), 0) & KIND_RING)) return footing;
    if ((u32(g, f + F_HEADER) & M_ATTACK) && u8(g, f + F_PHASE) >= 1u) {
        uint32_t limb = right ? 0x0C110976u : 0x0C11096Au; /* strikes that stand on this foot */
        const uint32_t with = u8(g, f + F_HIT_PART);
        while (u8(g, limb) && u8(g, limb) != with) ++limb;
        if (u8(g, limb) == with) footing |= feet[right].stands | (gap > 0.0f ? FOLLOWS : 0u);
    }
    w16(g, f + feet[right].angle, (uint32_t)slope(g, height_at(g, f + feet[right].heel) - ground,
                                                  0x1.999998p-3f, -0x1000, 0x1800));
    return footing | feet[right].on;
}

/* Between the lower and the higher of two heights. */
static float between(float a, float b, float share)
{
    const float low = 0.0f > a - b ? a : b, high = 0.0f > a - b ? b : a;
    return fmaf(share, high - low, low);
}

/* 0x0C0C6770: lifts or lowers the whole fighter to the ground, step by step,
 * and tilts what rests on it. */
void find_footing(vf3_retail *g, uint32_t f, uint32_t other)
{
    const uint32_t state = u32(g, f), flags = u32(g, f + F_FLAGS), flags2 = u32(g, f + F_FLAGS2);
    const int airborne = (state & S_AIRBORNE) != 0;
    uint32_t footing = 0;
    for (uint32_t i = 0; i < 28u; ++i)
        wf(g, f + F_HEIGHTS + 4u * i, height_at(g, u32(g, f + F_POINTS) + 12u * i));
    if ((flags & 0x200u) && !(flags & M_RECOVERY)) { /* holds on to the other one */
        const uint32_t limb = u32(g, 0x0C110994u + 4u * u8(g, f + F_HIT_PART));
        const float thick = f32(g, other + F_RADII + 4u * 13u);
        for (uint32_t i = 0; i < 28u; ++i)
            if (limb & (0x80000000u >> i)) wf(g, f + F_HEIGHTS + 4u * i, below(g, f, i) + thick);
    }
    const float left = below(g, f, FOOT_LEFT), right = below(g, f, FOOT_RIGHT);
    wf(g, f + F_LOWER_FOOT, 0.0f > left - right ? left : right);
    wf(g, f + F_HIGHER_FOOT, 0.0f > left - right ? right : left);

    float level;
    if (((u32(g, G_MODE) & 0x00C03000u) || (u32(g, G_PHASE) & 0x00038000u))
        && !(u32(g, f + F_RING) & KIND_RING)) goto done;
    if ((flags & 0x100u) || u16(g, f + F_MOTION) == 0x424u) goto done;
    int lies = 1;
    if (!(flags2 & 0x100u)) {
        if (!(flags & 0x3B200u)) lies = 0;
        else {
            if ((flags & 0x3200u) && ((flags & 0x200u) || !(flags & 0x28000u))) footing = FOLLOWS;
            lies = !(flags & M_ATTACK) || u8(g, f + F_PHASE) == 1u;
        }
    }
    if (lies) {
        const uint32_t kind_left = u32(g, f + F_GROUND_KINDS + 4u * FOOT_LEFT);
        const uint32_t kind_right = u32(g, f + F_GROUND_KINDS + 4u * FOOT_RIGHT);
        const uint32_t kind_head = u32(g, f + F_GROUND_KINDS + 4u * 2u);
        const int reversed = (flags & 0x00100000u) != 0;
        footing |= LIES;
        if (airborne) {
            footing |= FOLLOWS;
            goto done;
        }
        if ((kind_left | kind_right | kind_head) & KIND_RING) {
            if (!(kind_left & kind_right & KIND_RING)) footing |= LEGS_OUT;
            if (!(kind_head & KIND_RING)) footing |= HEAD_OUT;
        }
        level = f32(g, f + F_GROUND);
        if (!(footing & FOLLOWS)) {
            int32_t tilt = (int16_t)heading(g, level - height_at(g, f + 0x22C0u), 0.25f);
            w16(g, f + F_TILT, (uint32_t)(reversed ? -tilt : tilt));
            const float beside = height_at(g, f + 0x22CCu);
            tilt = (int16_t)heading(g, height_at(g, f + 0x22D8u) - beside, 0x1.999998p-2f);
            tilt = reversed ? -tilt : tilt;
            w16(g, f + F_TILT_SIDE, (uint32_t)(tilt > 0x2000 ? 0x2000 : tilt < -0x2000 ? -0x2000 : tilt));
        }
        if (!(footing & (FOLLOWS | HEAD_OUT))) {
            int32_t tilt = (int16_t)heading(g, below(g, f, 3) - below(g, f, 8), 0.5f);
            tilt = reversed ? -tilt : tilt;
            w16(g, f + F_CHEST_TILT, (uint32_t)(tilt > 0x2000 ? 0x2000 : tilt < -0x2000 ? -0x2000 : tilt));
        }
    } else if (airborne) goto done;
    else if (flags & 0x20u) { /* on the hands */
        const float hand_left = below(g, f, HAND_LEFT), hand_right = below(g, f, HAND_RIGHT);
        if (!(bottom(g, f, HAND_LEFT) > hand_left)
            || (u32(g, f + F_GROUND_KINDS + 4u * HAND_LEFT) & KIND_RING)) footing |= LEFT_HAND;
        if (!(bottom(g, f, HAND_RIGHT) > hand_right)
            || (u32(g, f + F_GROUND_KINDS + 4u * HAND_RIGHT) & KIND_RING)) footing |= RIGHT_HAND;
        if ((footing & (LEFT_HAND | RIGHT_HAND)) == (LEFT_HAND | RIGHT_HAND))
            level = between(hand_left, hand_right, 0.25f);
        else level = footing & LEFT_HAND ? hand_left : hand_right;
    } else { /* on the feet */
        const uint32_t points = u32(g, f + F_POINTS);
        const float apart = fabsf(f32(g, points + 12u * FOOT_LEFT + 4u) - f32(g, points + 12u * FOOT_RIGHT + 4u));
        footing |= place_foot(g, f, 0, apart - 0x1.999998p-4f);
        footing |= place_foot(g, f, 1, apart - 0x1.999998p-4f);
        const uint32_t risen = footing & (LEFT_RISEN | RIGHT_RISEN);
        if ((footing & (LEFT_FOOT | RIGHT_FOOT)) != (LEFT_FOOT | RIGHT_FOOT)) level = footing & LEFT_FOOT ? left : right;
        else if (footing & LEFT_STANDS) level = right;
        else if (footing & RIGHT_STANDS) level = left;
        else if ((footing & FOLLOWS) && risen == LEFT_RISEN) level = left;
        else if ((footing & FOLLOWS) && risen == RIGHT_RISEN) level = right;
        else level = between(left, right, !(state & M_ATTACK) ? 0x1.333332p-3f
                                          : u32(g, f + F_HEADER) & M_ATTACK ? 0.5f : 0x1.333332p-1f);
    }

    const float most = (flags & 4u) || (flags2 & 0x40000u) ? 0x1.999998p-4f
                       : flags & M_ATTACK ? 0x1.999998p-5f : 0x1.47ae14p-6f;
    float change = level - f32(g, f + F_Y);
    if (change > most) change = most;
    else if (-most > change) change = -most;
    w32(g, f + F_SHOVE_X, 0);
    wf(g, f + F_SHOVE_Y, footing ? change : 0.0f);
    w32(g, f + F_SHOVE_Z, 0);
done:
    w8(g, f + F_FOOTING, footing);
}
