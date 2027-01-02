/* Where the two bodies touch each other, the ground and the walls, and how
 * they are moved apart.  Runs after both fighters had their frame. */
#include "fight_number.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

#define POINTS 28u
#define TOP 0x80000000u
#define FREE_STATE 0x00000800u /* S_...: the walls do not hold this fighter */
#define AT_WALL 0x00020000u

enum { G_HIT_LIMBS = 0x0C110994 }; /* words: the body points each limb strikes with */

static int paused(const vf3_retail *g) { return (u32(g, G_PAUSE) & 0x80001u) != 0; }
static uint32_t point(const vf3_retail *g, uint32_t f, uint32_t i)
{
    return u32(g, f + F_POINTS) + 12u * i;
}
/* Hips, chest, and hands and feet: the points that meet walls and slopes. */
static uint32_t outer_point(const vf3_retail *g, uint32_t i) { return u8(g, 0x0C119698u + i) / 4u; }
static uint32_t limb_points(const vf3_retail *g, uint32_t f)
{
    return u32(g, G_HIT_LIMBS + 4u * u8(g, f + F_HIT_PART));
}

/* ---- moving ---- */

/* 0x0C074702: the push goes to the body points and to the sum for later. */
static void push_level(vf3_retail *g, uint32_t f)
{
    const float x = f32(g, f + F_SHOVE_X), z = f32(g, f + F_SHOVE_Z);
    if (STAYS(x) && STAYS(z)) return;
    wf(g, f + F_SHOVED_X, f32(g, f + F_SHOVED_X) + x);
    wf(g, f + F_SHOVED_Z, f32(g, f + F_SHOVED_Z) + z);
    for (uint32_t i = 0; i < POINTS; ++i) {
        const uint32_t p = point(g, f, i);
        wf(g, p, f32(g, p) + x);
        wf(g, p + 8u, f32(g, p + 8u) + z);
    }
}

/* 0x0C0748E0 */
static void push(vf3_retail *g, uint32_t f)
{
    for (uint32_t axis = 0; axis < 12u; axis += 4u) {
        const float by = f32(g, f + F_SHOVE_X + axis);
        if (STAYS(by)) continue;
        wf(g, f + F_SHOVED_X + axis, f32(g, f + F_SHOVED_X + axis) + by);
        for (uint32_t i = 0; i < POINTS; ++i) {
            const uint32_t p = point(g, f, i) + axis;
            wf(g, p, f32(g, p) + by);
        }
    }
}

/* 0x0C0747D8 */
static void move_root(vf3_retail *g, uint32_t f)
{
    wf(g, f + F_X, f32(g, f + F_X) + f32(g, f + F_SHOVE_X));
    wf(g, f + F_Z, f32(g, f + F_Z) + f32(g, f + F_SHOVE_Z));
    w32(g, f + F_SHOVED_X, 0);
    w32(g, f + F_SHOVED_Z, 0);
}

/* 0x0C074854: the sum of this frame's pushes moves the fighter itself. */
static void move_fighter(vf3_retail *g, uint32_t f)
{
    for (uint32_t axis = 0; axis < 12u; axis += 4u) {
        const float by = f32(g, f + F_SHOVED_X + axis);
        if (STAYS(by)) continue;
        wf(g, f + F_X + axis, f32(g, f + F_X + axis) + by);
        for (uint32_t bone = f + 0x180u; bone != f + 0x7C0u; bone += 64u)
            wf(g, bone + 48u + axis, f32(g, bone + 48u + axis) + by);
    }
}

static void no_push(vf3_retail *g, uint32_t f, uint32_t field)
{
    for (uint32_t axis = 0; axis < 12u; axis += 4u) w32(g, f + field + axis, 0);
}

/* 0x0C074592: the line between the two, and nobody pushed yet. */
static void face_pair(vf3_retail *g, uint32_t pair, uint32_t a, uint32_t b)
{
    float x = f32(g, a + F_HIPS) - f32(g, b + F_HIPS);
    float z = f32(g, a + F_HIPS_Z) - f32(g, b + F_HIPS_Z);
    const float square = fmaf(x, x, z * z);
    if (square == 0.0f) x = z = square;
    else {
        const float unit = inverse_length(square);
        x *= unit;
        z *= unit;
    }
    const uint32_t angle = (uint32_t)heading(g, x, z);
    wf(g, pair + PAIR_X, x);
    wf(g, pair + PAIR_Z, z);
    w16(g, b + 0x1942u, angle);
    w16(g, a + 0x1942u, angle + 0x8000u);
    w32(g, a + F_SHOVE_X, 0);
    w32(g, a + F_SHOVE_Z, 0);
    w32(g, b + F_SHOVE_X, 0);
    w32(g, b + F_SHOVE_Z, 0);
}

/* 0x0C074634: the widest stage does not let them get further than 8 apart. */
static void keep_near(vf3_retail *g, uint32_t a, uint32_t b)
{
    const float distance = f32(g, a + F_DISTANCE);
    if (stage(g) != 13u || 8.0f > distance || (u32(g, G_PHASE) & 0x30000u)) return;
    float s, c;
    const float x = f32(g, b + F_X) - f32(g, a + F_X), z = f32(g, b + F_Z) - f32(g, a + F_Z);
    sine_cosine((uint32_t)heading(g, z, x), &s, &c);
    const float half = (distance - 8.0f) * 0.5f;
    wf(g, a + F_SHOVE_Z, half * s);
    wf(g, a + F_SHOVE_X, half * c);
    wf(g, b + F_SHOVE_Z, -(half * s));
    wf(g, b + F_SHOVE_X, -(half * c));
    push(g, b);
    push(g, a);
}

/* ---- body against body ---- */

/* A point of the body, where it was a frame ago, and the room it swept.  The
 * ends are numbers that compare as the floats do: there are 784 pairs to look
 * at, and almost all of them are far apart. */
typedef struct {
    float now[3], was[3], radius;
    int32_t low[3], high[3];
} swept;

static int32_t in_order(float value)
{
    int32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits < 0 ? -(bits & 0x7FFFFFFF) : bits;
}

static void sweep(const vf3_retail *g, uint32_t f, uint32_t i, swept *p)
{
    const uint32_t now = point(g, f, i), was = u32(g, f + F_LAST_POINTS) + 12u * i;
    p->radius = f32(g, f + F_RADII + 4u * i);
    for (uint32_t k = 0; k < 3u; ++k) {
        const float a = f32(g, now + 4u * k), b = f32(g, was + 4u * k);
        const int backwards = in_order(a) > in_order(b);
        p->now[k] = a;
        p->was[k] = b;
#ifdef VF3_SOFT_FLOAT
        const num from = rn(g, now + 4u * k), to = rn(g, was + 4u * k), room = vf3_number(u32(g, f + F_RADII + 4u * i)) + 2;
        p->low[k] = (backwards ? to : from) - room;
        p->high[k] = (backwards ? from : to) + room;
        continue;
#endif
        p->low[k] = in_order((backwards ? b : a) - p->radius);
        p->high[k] = in_order((backwards ? a : b) + p->radius);
    }
}

static int apart(const swept *a, const swept *b)
{
    for (unsigned k = 0; k < 3u; ++k)
        if (b->low[k] > a->high[k] || a->low[k] > b->high[k]) return 1;
    return 0;
}

/* Points of a strike that are larger, and that do not count for the push. */
static void strike_points(const vf3_retail *g, uint32_t f, uint32_t *grown, uint32_t *skipped)
{
    *grown = *skipped = 0;
    if (!(u32(g, f + F_HEADER) & M_ATTACK)) return;
    const uint32_t limb = limb_points(g, f);
    *grown = limb & 0xFEF7E7CFu;
    if (!(u32(g, f + F_FLAGS2) & 0x20u)) *skipped = limb;
}

static void size_points(vf3_retail *g, uint32_t f, uint32_t grown)
{
    const float larger = 0x1.333332p+0f;
    const uint32_t sizes = u32(g, 0x0C10D390u + 4u * u8(g, f + F_CHARACTER));
    for (uint32_t i = 0; i < POINTS; ++i) {
        float radius = f32(g, sizes + 4u * i);
        if (grown & (TOP >> i)) radius *= larger;
        if (i == 2u && (u32(g, f) & 0x00800000u)) radius *= larger;
        wf(g, f + F_RADII + 4u * i, radius);
    }
}

/* Two points that moved this frame: did they come closer than their radii?
 * *nearest gets the distance at that moment. */
static int points_meet(const swept *a, const swept *b, float *nearest)
{
    float from[3], way[3];
    for (unsigned i = 0; i < 3u; ++i) {
        from[i] = a->was[i] - b->was[i];
        way[i] = a->now[i] - b->now[i] - from[i];
    }
    const float length = fmaf(way[2], way[2], fmaf(way[0], way[0], way[1] * way[1]));
    if (length == 0.0f) return 0;
    const float reach = a->radius + b->radius;
    const float along = fmaf(from[2], way[2], fmaf(from[0], way[0], from[1] * way[1]));
    const float start = fmaf(from[2], from[2], fmaf(from[0], from[0], from[1] * from[1]));
    const float outside = start - reach * reach;
    if (0.0f > along * along - length * outside) return 0;
    if (outside > 0.0f && fmaf(2.0f, along, length) + outside > 0.0f
        && (!(0.0f > along) || !(length > -along))) return 0;
    const float when = -along / length;
    float square = start;
    if (when > 0.0f) square = 1.0f > when ? fmaf(along, when, start) : along + start;
    *nearest = 0x1.ad7f28p-24f > square ? 0.0f : sqrtf(square);
    return 1;
}

/* 0x0C073AAC */
void touch_bodies(vf3_retail *g, uint32_t pair, uint32_t a, uint32_t b)
{
    uint32_t grown[2], skipped[2], count = 0;
    float deepest = 0.0f;
    if (paused(g)) return;
    strike_points(g, a, &grown[0], &skipped[0]);
    strike_points(g, b, &grown[1], &skipped[1]);
    if (!(u8(g, a + 0x1560u) & 2u)) {
        size_points(g, a, grown[0]);
        size_points(g, b, grown[1]);
    }
    for (uint32_t i = 0; i < POINTS; ++i) w32(g, b + F_TOUCHED + 4u * i, 0);
    swept of_b[POINTS], whole_b;
    for (uint32_t j = 0; j < POINTS; ++j) {
        sweep(g, b, j, &of_b[j]);
        if (!j) whole_b = of_b[0];
        for (unsigned k = 0; k < 3u; ++k) {
            if (of_b[j].low[k] < whole_b.low[k]) whole_b.low[k] = of_b[j].low[k];
            if (of_b[j].high[k] > whole_b.high[k]) whole_b.high[k] = of_b[j].high[k];
        }
    }
    for (uint32_t i = 0; i < POINTS; ++i) {
        swept of_a;
        uint32_t touched = 0;
        sweep(g, a, i, &of_a);
        for (uint32_t j = apart(&of_a, &whole_b) ? POINTS : 0; j < POINTS; ++j) {
            float nearest;
            if (apart(&of_a, &of_b[j]) || !points_meet(&of_a, &of_b[j], &nearest)) continue;
            if (!(skipped[0] & (TOP >> i)) && !(skipped[1] & (TOP >> j)) && !(deepest > nearest))
                deepest = nearest;
            set32(g, b + F_TOUCHED + 4u * j, TOP >> i);
            touched |= TOP >> j;
            ++count;
        }
        w32(g, a + F_TOUCHED + 4u * i, touched);
    }
    wf(g, pair + PAIR_DEPTH, deepest);
    w8(g, pair + PAIR_COUNT, count);
}

/* 0x0C07413E: how much each of the two gives way. */
typedef struct { float a, b; } shares;

static shares striking_shares(float each, int count, const uint32_t flags[2],
                              const uint32_t flags2[2], const uint32_t header[2])
{
    shares s = { each, each };
    float scale = 0.5f;
    if (count >= 30) scale = fmaf(0x1.0624dap-6f, (float)count, scale);
    for (unsigned i = 0; i < 2u; ++i) if (flags2[i] & 0x40u) scale -= 0x1.999998p-2f;
    for (unsigned i = 0; i < 2u; ++i) if (flags2[i] & 0x20u) scale += 0x1.999998p-2f;
    const int jump_a = (flags[0] & M_JUMP) != 0, jump_b = (flags[1] & M_JUMP) != 0;
    if ((jump_a && (flags[0] & 0x20000u)) || (jump_b && (flags[1] & 0x20000u))) scale *= 0.5f;
    else if (jump_a && jump_b) scale += 0x1.999998p-2f;
    if (0x1.999998p-3f > scale) scale = 0x1.999998p-3f;
    if (scale > 1.0f) scale = 1.0f;
    s.a *= scale;
    s.b *= scale;
    if (flags[0] & flags[1] & M_ATTACK) return s;
    if (flags[0] & M_ATTACK) {
        if (header[0] & M_MOVES) {
            s.a *= 0.5f;
            s.b = s.a + s.b;
        } else {
            s.b = s.a + s.b;
            s.a = 0.0f;
        }
    } else if (flags[1] & M_ATTACK) {
        if (header[1] & M_MOVES) {
            s.b *= 0.5f;
            s.a = s.b + s.a;
        } else {
            s.a = s.b + s.a;
            s.b = 0.0f;
        }
    }
    return s;
}

void part_bodies(vf3_retail *g, uint32_t pair, uint32_t a, uint32_t b)
{
    enum { GUARD = 0x8000, CROUCHED = 0x10000, STANDS = 0x1000000 };
    const int count = s8(g, pair + PAIR_COUNT);
    const float depth = f32(g, pair + PAIR_DEPTH);
    if (paused(g)) return;
    const uint32_t flags[2] = { u32(g, a + F_FLAGS), u32(g, b + F_FLAGS) };
    const uint32_t flags2[2] = { u32(g, a + F_FLAGS2), u32(g, b + F_FLAGS2) };
    const uint32_t header[2] = { u32(g, a + F_HEADER), u32(g, b + F_HEADER) };
    const uint32_t either = flags[0] | flags[1], both = flags[0] & flags[1];
    if (!count || (either & 0x3000u) == 0x3000u) {
        face_pair(g, pair, a, b);
        return;
    }
    const float each = fmaf(0x1.47ae14p-7f, (float)(count - 1), 0x1.999998p-4f);
    const float twice = each + each;
    if ((either & 0x100u) && !(both & 0x100u)) return;
    shares s = { each, each };
    const shares a_yields = { flags2[0] & STANDS ? 0.0f : twice, 0.0f };
    const shares b_yields = { 0.0f, flags2[1] & STANDS ? 0.0f : twice };
    const uint32_t strikes = (header[0] | header[1]) & M_ATTACK;

    if ((u32(g, a) | u32(g, b)) & AT_WALL) {
        if (u32(g, a) & AT_WALL) {
            s.b = s.a + s.b;
            s.a = 0.0f;
        }
        if (u32(g, b) & AT_WALL) {
            s.a = s.b + s.a;
            s.b = 0.0f;
        }
    } else if (either & CROUCHED) {
        int stays = 0; /* 1: a, 2: b */
        if (!(both & CROUCHED)) {
            if (flags[0] & CROUCHED) {
                if (flags[1] & GUARD) stays = 2;
                else if (!(u32(g, a + F_ACTION) & 0x30u)) stays = 1;
            } else {
                if (flags[0] & GUARD) stays = 1;
                else if (!(u32(g, b + F_ACTION) & 0x30u)) stays = 2;
            }
        }
        if (!stays && ((flags[0] ^ flags[1]) & M_MOVES)) stays = flags[1] & M_MOVES ? 1 : 2;
        if (stays == 1) s.a = 0.0f;
        if (stays == 2) s.b = 0.0f;
    } else if (((flags[0] & 0x200u) && (flags[1] & GUARD))
               || ((flags[1] & 0x200u) && (flags[0] & GUARD))) {
        const int first = (flags[0] & 0x200u) && (flags[1] & GUARD); /* lifts the other up */
        s.a = first && (flags[0] & M_RECOVERY) ? each * 0x1.5c28f4p-1f : 0.0f;
        s.b = !first && (flags[1] & M_RECOVERY) ? each * 0x1.5c28f4p-1f : 0.0f;
        wf(g, a + F_SHOVE_Y, depth * s.a);
        wf(g, b + F_SHOVE_Y, depth * s.b);
        return;
    } else if ((u8(g, a + F_RING_STATE) | u8(g, b + F_RING_STATE)) & 0x40u) {
        s = fighter_wall(g, a).distance > fighter_wall(g, b).distance ? a_yields : b_yields;
    } else if ((either & GUARD) && !(both & GUARD)) {
        s = flags[1] & GUARD ? a_yields : b_yields;
    } else if (!strikes) {
        if (!(either & GUARD)) {
            if (((flags2[0] | flags2[1]) & 0x40000u) && !(flags2[0] & flags2[1] & 0x40000u)) {
                if (flags2[0] & 0x40000u) {
                    s.b *= 0.5f;
                    s.a = s.b + s.a;
                } else {
                    s.a *= 0.5f;
                    s.b = s.a + s.b;
                }
            } else if (either & 4u) {
                if (both & 4u) s.a = s.b = 1.0f;
                else {
                    s.a *= flags[0] & 4u ? 3.0f : 0x1.999998p-4f;
                    s.b *= flags[0] & 4u ? 0x1.999998p-4f : 3.0f;
                }
            } else if (either & 0x200000u) {
                const float scale = both & 0x200000u ? 0.5f : 0x1.333332p-2f;
                s.a *= scale;
                s.b *= scale;
            }
        }
    } else if ((both & GUARD) && !(header[0] & header[1] & M_ATTACK)) {
        s = header[0] & M_ATTACK ? a_yields : b_yields;
    } else {
        s = striking_shares(each, count, flags, flags2, header);
    }
    const float x = f32(g, pair + PAIR_X), z = f32(g, pair + PAIR_Z);
    wf(g, a + F_SHOVE_X, depth * (s.a * x));
    wf(g, a + F_SHOVE_Z, depth * (s.a * z));
    wf(g, b + F_SHOVE_X, depth * (-s.b * x));
    wf(g, b + F_SHOVE_Z, depth * (-s.b * z));
}

/* ---- body against ground ---- */

/* 0x0C0CAA9C: does a hand or foot have to reach far for the ground? */
static void note_slope(vf3_retail *g, uint32_t f)
{
    static const uint16_t shifts[] = { 0x20B4, 0x20C0, 0x209C, 0x20A8 };
    const float far = 0x1.333332p-3f;
    uint32_t state = u8(g, f + F_RING_STATE);
    if (!(state & 0x40u)) return;
    int reaches = 0;
    for (unsigned i = 0; i < 4u; ++i) {
        const float shift = f32(g, f + shifts[i]);
        reaches |= shift > far || -far > shift;
    }
    state = reaches ? state | 0x10u : state & ~0x10u;
    w8(g, f + F_RING_STATE, state);
}

/* The 28 points' bits as bits of the 17 body parts. */
static uint32_t as_parts(const vf3_retail *g, uint32_t points)
{
    uint32_t parts = 0;
    for (uint32_t i = 0; i < POINTS; ++i)
        if (points & (TOP >> i)) parts |= TOP >> u8(g, 0x0C0EA1FEu + i);
    return parts;
}

/* 0x0C0CAB30 */
void touch_ground_points(vf3_retail *g, uint32_t f)
{
    probe_ring(g, f);
    note_slope(g, f);
    const uint32_t state = u32(g, f), flags = u32(g, f + F_FLAGS);
    const int in_air = (state & S_AIRBORNE) || (flags & 0x100u), loose = (state & FREE_STATE) != 0;
    const num level = rn(g, f + F_Y) + N(0x1.333332p-2f);
    const uint32_t group = stage(g) == 4u || stage(g) == 1u ? 0x0C0EA1E2u : 0x0C0EA1BEu;
    uint32_t on_ground = 0, in_ground = 0, off_ring = 0;
    for (uint32_t i = 0; i < POINTS; ++i) {
        const uint32_t kind = u32(g, f + F_GROUND_KINDS + 4u * u8(g, group + i)), bit = TOP >> i;
        const num bottom = rn(g, point(g, f, i) + 4u) - rn(g, f + F_RADII + 4u * i);
        const int below = !(bottom - (rn(g, f + F_HEIGHTS + 4u * i) + N(0x1.999998p-5f)) > 0);
        w32(g, f + F_GROUND_KINDS + 4u * i, kind);
        if (kind & 2u) {
            if (!(flags & M_JUMP)) off_ring |= bit;
        } else if (!(kind & 0x2Cu) || loose) {
            if (!(bottom - level > 0) && !in_air && (!(kind & 0x20u) || loose)) on_ground |= bit;
            if (below) in_ground |= bit;
        } else if (below) off_ring |= bit;
    }
    const int over = u8(g, f + F_CHARACTER) == 9u || !(u32(g, G_STAGE_FLAGS) & 0x2000u);
    if ((over && !(f32(g, f + F_HIPS_Y) - ring_floor(g) > 0.0f))
        || (!off_ring && !(u32(g, f + F_HEADER) & 4u))) on_ground = 0;
    else {
        if (u32(g, f + F_HEADER) & M_ATTACK) on_ground &= ~limb_points(g, f);
        on_ground &= ~in_ground & ~off_ring;
    }
    w32(g, f + 0x14E0u, on_ground);
    w32(g, f + F_OVER_EDGE, in_ground);
    w32(g, f + 0x13C8u, off_ring);
    w32(g, f + 0x14D4u, as_parts(g, on_ground));
    w32(g, f + 0x13C4u, as_parts(g, in_ground));
    w32(g, f + 0x13B4u, as_parts(g, off_ring));

    /* A body in the air or lying is lifted out of the ground. */
    float x = 0.0f, y = 0.0f, z = 0.0f;
    if (flags & 0x100u) {
        int slides = 1;
        if (stage(g) == 1u) {
            const wall_point wall = fighter_wall(g, f);
            const float dx = wall.x - f32(g, f + F_HIPS), dz = wall.z - -f32(g, f + F_HIPS_Z);
            slides = !(fmaf(dz, dz, dx * dx) > 2.25f);
        }
        if (slides) {
            const float slope_x = f32(g, f + 0x2258u), slope_z = f32(g, f + 0x225Cu);
            const int front = (u8(g, f + F_RING_STATE) & 2u) != 0;
            if (u32(g, f + F_GROUND_KINDS + 4u * outer_point(g, 5)) & 4u) {
                x = slope_x;
                z = slope_z;
            }
            for (uint32_t i = 0; i < POINTS; ++i) {
                const float bottom = f32(g, point(g, f, i) + 4u) - f32(g, f + F_RADII + 4u * i);
                const float ground = f32(g, f + F_HEIGHTS + 4u * i);
                if (!(ground > bottom) || !(ground - bottom > y)) continue;
                x = slope_x;
                z = slope_z;
                if (i == 15u || front == (i < 15u)) y = ground - bottom;
            }
            if (loose) {
                x *= 2.0f;
                z *= 2.0f;
            }
        }
    }
    wf(g, f + F_SHOVE_X, x);
    wf(g, f + F_SHOVE_Y, y);
    wf(g, f + F_SHOVE_Z, z);
}

/* 0x0C0C6EAC: how far hands and feet reach up or down to an uneven ground.
 * bend_limbs() uses it on the next pose. */
void reach_ground(vf3_retail *g, uint32_t f)
{
    static const struct { uint16_t to; uint8_t point, bit, hidden; } limbs[] = {
        { 0x2308, 2, 0, 0x80 }, { 0x2090, 0, 0, 0x80 }, { 0x209C, 7, 8, 0 },
        { 0x20A8, 12, 16, 0 }, { 0x20B4, 19, 2, 0x40 }, { 0x20C0, 26, 4, 0x40 },
    };
    const uint32_t which = u8(g, f + 0x1FDDu);
    const int follows = (which & 0x20u) != 0, airborne = (u32(g, f) & S_AIRBORNE) != 0;
    const float level = f32(g, f + F_Y);
    w32(g, 0x0C2D01ACu, (uint32_t)follows);
    w32(g, 0x0C2D01A8u, (uint32_t)airborne);
    for (unsigned i = 0; i < sizeof limbs / sizeof *limbs; ++i) {
        if (which & 1u ? which & limbs[i].hidden : !(which & limbs[i].bit)) continue;
        const float ground = f32(g, f + F_HEIGHTS + 4u * limbs[i].point);
        float shift = ground - level;
        if (follows && !airborne && !(0.0f > level)) continue;
        if (follows && airborne) {
            const float bottom = f32(g, point(g, f, limbs[i].point) + 4u)
                                 - f32(g, f + F_RADII + 4u * limbs[i].point);
            if (bottom > ground) continue;
            shift = ground - bottom;
        }
        wf(g, f + limbs[i].to, shift);
    }
}

/* ---- body against wall ---- */

/* 0x0C073FB4: the world ends here; some stages have a straight edge as well. */
static void hold_inside(vf3_retail *g, uint32_t f)
{
    enum { AT_LEAST_X = 1, NOTHING = 2, AT_MOST_X = 3 };
    const float end = 13.5f;
    float hips[2] = { f32(g, f + F_HIPS), f32(g, f + F_HIPS_Z) };
    float root[2] = { f32(g, f + F_X), f32(g, f + F_Z) };
    for (unsigned i = 0; i < 2u; ++i) {
        float over = 0.0f;
        if (hips[i] > end) over = hips[i] + -end;
        /* The original forgets this one for z and uses what a register holds. */
        else if (-end > hips[i]) over = hips[i] + end;
        else continue;
        root[i] -= over;
        hips[i] -= over;
        wf(g, f + F_X + 8u * i, root[i]);
        wf(g, f + F_HIPS + 8u * i, hips[i]);
    }
    if (u32(g, f + F_RING) & 0x24u) return;
    for (uint32_t k = 0; k < 2u; ++k) {
        const uint32_t edge = 0x0C0F3418u + 8u * (2u * stage(g) + k), kind = u32(g, edge) & 7u;
        const float limit = f32(g, edge + 4u);
        if (!kind || kind == NOTHING) continue;
        const unsigned axis = kind == AT_LEAST_X || kind == AT_MOST_X ? 0u : 1u;
        float over = 0.0f;
        for (uint32_t i = 0; i < POINTS; ++i) {
            const float at = f32(g, point(g, f, i) + 8u * axis);
            if (kind == AT_LEAST_X ? limit > at : at > limit) continue;
            const float by = kind == AT_LEAST_X ? at - limit : limit - at;
            if (by > over) over = by;
        }
        if (kind == AT_LEAST_X) over = -over;
        root[axis] += over;
        hips[axis] += over;
        wf(g, f + F_X + 8u * axis, root[axis]);
        wf(g, f + F_HIPS + 8u * axis, hips[axis]);
    }
}

/* 0x0C06E51A: for the outer points, the way to the nearest wall: how deep the
 * point is in it, and how much room it has. */
static void measure_walls(vf3_retail *g, uint32_t f)
{
    num best[6];
    for (unsigned i = 0; i < 6u; ++i) best[i] = N(1000.0f);
    uint32_t corner = u32(g, u32(g, G_VIEW) + 0x3C4u), edges = u32(g, corner);
    for (corner += 4u; edges; --edges, corner += 8u) {
        const num ax = rn(g, corner), az = rn(g, corner + 4u);
        const num bx = rn(g, corner + 8u), bz = rn(g, corner + 12u);
        const num cx = rn(g, corner + 16u), cz = rn(g, corner + 20u);
        const num dx = bx - ax, dz = bz - az;
        const num length = times(dz, dz) + times(dx, dx);
        for (uint32_t i = 0; i < 6u; ++i) {
            const uint32_t p = outer_point(g, i), to = f + F_WALL_IN + 8u * p;
            const num x = rn(g, point(g, f, p)), z = -rn(g, point(g, f, p) + 8u);
            const num t = ratio(muladd(z - az, dz, times(dx, x - ax)), length);
            num wx, wz, side;
            if (0 > t || t > N(1.0f)) {
                wx = bx - x;
                wz = bz - z;
                side = muladd(z, cx - ax, muladd(x, az - cz, times(ax, cz) - times(cx, az)));
            } else {
                wx = times(dx, t) + ax - x;
                wz = times(dz, t) + az - z;
                side = muladd(z, dx, muladd(x, az - bz, times(ax, bz) - times(az, bx)));
            }
#ifdef VF3_SOFT_FLOAT
            const num distance = length2(wx, wz), unit = distance ? ratio(N(1.0f), distance) : 0;
            if (!((best[i] < 0 ? -best[i] : best[i]) > distance)) continue;
#else
            const float square = fmaf(wz, wz, wx * wx), unit = inverse_length(square);
            const float distance = square * unit;
            if (!(fabsf(best[i]) > distance)) continue;
#endif
            best[i] = 0 > side ? -distance : distance;
            if (unit == 0) {
#ifdef VF3_SOFT_FLOAT
                const num edge = ratio(N(1.0f), length2(dx, dz));
#else
                const float edge = inverse_length(length);
#endif
                wn(g, to, times(dz, edge));
                wn(g, to + 4u, -times(dx, edge));
            } else {
                wn(g, to, times(0 > side ? -wx : wx, unit));
                wn(g, to + 4u, times(0 > side ? -wz : wz, unit));
            }
        }
    }
    for (uint32_t i = 0; i < 6u; ++i) {
        const uint32_t p = outer_point(g, i), in = f + F_WALL_IN + 8u * p, room = f + F_WALL_ROOM + 8u * p;
        const num radius = rn(g, f + F_RADII + 4u * p);
        const num x = rn(g, in), z = rn(g, in + 4u);
        num deep = best[i] + radius, free = -best[i] + radius;
        if (0 > deep) deep = 0;
        if (0 > free) free = 0;
        wn(g, in, times(x, deep));
        wn(g, in + 4u, times(z, deep));
        wn(g, room, times(-x, free));
        wn(g, room + 4u, times(-z, free));
    }
}

/* 0x0C0CB51E: the widest stage is a plain square. */
static void square_walls(vf3_retail *g, uint32_t f)
{
    const float wall = 28.0f;
    float best = 0.0f, push_x = 0.0f, push_z = 0.0f;
    for (uint32_t i = 0; i < 6u; ++i) {
        const uint32_t p = outer_point(g, i);
        const float radius = f32(g, f + F_RADII + 4u * p);
        float square = 0.0f, over[2];
        for (unsigned axis = 0; axis < 2u; ++axis) {
            const float at = f32(g, point(g, f, p) + 8u * axis);
            const float low = at - radius, beyond = at + radius - wall, within = low - -wall;
            over[axis] = 0.0f;
            if (!(0.0f > beyond)) {
                over[axis] = beyond;
                square = fmaf(beyond, beyond, square);
            }
            if (!(within > 0.0f)) {
                over[axis] = within;
                square = fmaf(-wall - low, -wall - low, square);
            }
        }
        if (!(square > best)) continue;
        best = square;
        push_x = -over[0];
        push_z = -over[1];
        set32(g, f, AT_WALL);
    }
    wf(g, f + F_SHOVE_X, push_x);
    wf(g, f + F_SHOVE_Z, push_z);
}

/* 0x0C0CB67A: the round stage, 8 wide. */
static void round_walls(vf3_retail *g, uint32_t f)
{
    for (uint32_t i = 0; i < 6u; ++i) {
        const uint32_t p = outer_point(g, i);
        const uint32_t in = f + F_WALL_IN + 8u * p, room = f + F_WALL_ROOM + 8u * p;
        const float x = f32(g, point(g, f, p)), z = f32(g, point(g, f, p) + 8u);
        const float square = fmaf(z, z, x * x), unit = inverse_length(square);
        const float wall_x = 8.0f * (unit * x), wall_z = 8.0f * (unit * z);
        const int out = square > 64.0f;
        wf(g, out ? room : in, 0.0f);
        wf(g, (out ? room : in) + 4u, 0.0f);
        wf(g, out ? in : room, out ? x - wall_x : wall_x - x);
        wf(g, (out ? in : room) + 4u, out ? z - wall_z : wall_z - z);
    }
}

/* 0x0C06951A */
static float grid_height(vf3_retail *g, float x, float z)
{
    const uint32_t where = stage(g), grid = u32(g, 0x0C1B9610u);
    if (where == 2u || where == 7u) {
        x *= 0x1.89d89ep-1f;
        z *= 0x1.89d89ep-1f;
    }
    if (!grid) return fabsf(x) > 6.0f || fabsf(z) > 6.0f ? -0.5f : 0.0f;
    if (!(x > -12.0f)) x = -12.0f;
    if (!(z > -12.0f)) z = -12.0f;
    if (!(12.0f > x)) x = 12.0f;
    if (!(12.0f > z)) z = 12.0f;
    const int32_t column = (int32_t)fmaf(5.0f, x, 64.0f), row = (int32_t)fmaf(5.0f, z, 64.0f);
    const float height = f32(g, grid + 4u * (uint32_t)(column + row * 128));
    return where == 11u ? height_on_raft(g, x, z, height) : height;
}

/* 0x0C0CB4BA: the highest ground on a few steps of this way. */
static float highest_ground(vf3_retail *g, float x, float z, float step_x, float step_z)
{
    x += 0x1.a36e2ep-14f;
    float best = grid_height(g, x, -z);
    for (unsigned i = 0; i < 4u; ++i) {
        x += step_x;
        z += step_z;
        const float height = grid_height(g, x, -z);
        if (height > best) best = height;
    }
    return best + 0x1.999998p-4f;
}

#ifdef VF3_SOFT_FLOAT
/* No limb reaches a wall from here; then there is nothing to measure. */
static int far_from_walls(vf3_retail *g, uint32_t f)
{
    const num reach = N(2.25f), x = rn(g, f + F_HIPS), z = -rn(g, f + F_HIPS_Z);
    uint32_t corner = u32(g, u32(g, G_VIEW) + 0x3C4u), edges = u32(g, corner);
    num ax = rn(g, corner + 4u), az = rn(g, corner + 8u);
    for (corner += 12u; edges; --edges, corner += 8u) {
        const num bx = rn(g, corner), bz = rn(g, corner + 4u), dx = bx - ax, dz = bz - az;
        const num length = nsum2(dx, dx, dz, dz), along = nsum2(dx, x - ax, dz, z - az);
        num wx = ax - x, wz = az - z; /* to the nearest of this edge */
        if (along >= length) {
            wx = bx - x;
            wz = bz - z;
        } else if (along > 0) {
            const num t = ratio(along, length);
            wx += times(dx, t);
            wz += times(dz, t);
        }
        if (wx < reach && wx > -reach && wz < reach && wz > -reach
            && nsum2(wx, wx, wz, wz) < times(reach, reach)) return 0;
        ax = bx;
        az = bz;
    }
    for (uint32_t i = 0; i < 6u; ++i) {
        const uint32_t p = outer_point(g, i);
        for (uint32_t k = 0; k < 2u; ++k) {
            w32(g, f + F_WALL_IN + 8u * p + 4u * k, 0);
            w32(g, f + F_WALL_ROOM + 8u * p + 4u * k, 0);
        }
        w32(g, f + F_WALL_DEPTH + 4u * p, 0);
    }
    w32(g, f + F_SHOVE_X, 0);
    w32(g, f + F_SHOVE_Z, 0);
    return 1;
}
#endif

/* 0x0C0CAFEC */
void touch_walls(vf3_retail *g, uint32_t f)
{
    const uint32_t flags = u32(g, f + F_FLAGS), motion = u16(g, f + F_MOTION);
    const int flies = (flags & 0x20000u) || (flags & M_JUMP);
    const float everywhere = 100.0f, tiny = 0x1.4f8b58p-17f;
    float top = everywhere; /* of the wall; most have none */
    uint32_t state = u32(g, f);
    if (stage(g) == 13u) {
        square_walls(g, f);
        return;
    }
    if ((u32(g, G_STAGE_FLAGS) & 0x8000u) && !(flags & 0x208u) && flies
        && motion != 0xAF7u && motion != 0x424u) {
        const wall_point wall = fighter_wall(g, f);
        const float step = 0x1.999998p-3f;
        const float s = turn_sin((uint32_t)wall.angle), c = turn_cos((uint32_t)wall.angle);
        top = highest_ground(g, wall.x, -wall.z, -s * step, c * step);
        wf(g, f + F_WALL_TOP, top);
    }
#ifdef VF3_SOFT_FLOAT
    if (far_from_walls(g, f)) return;
#endif
    measure_walls(g, f);
    float push_x = 0.0f, push_z = 0.0f, most_x = 0.0f, most_z = 0.0f;
    float way_x = 0.0f, way_z = 0.0f, at_x = 0.0f, at_z = 0.0f;
    int climbs = 0;
    for (uint32_t i = 0; i < 6u; ++i) {
        const uint32_t p = outer_point(g, i), in = f + F_WALL_IN + 8u * p;
        const float deep_x = f32(g, in), deep_z = f32(g, in + 4u);
        const float radius = f32(g, f + F_RADII + 4u * p);
        const float x = f32(g, point(g, f, p)), y = f32(g, point(g, f, p) + 4u);
        const float z = f32(g, point(g, f, p) + 8u);
        const float square = fmaf(deep_z, deep_z, deep_x * deep_x);
        wf(g, f + F_WALL_DEPTH + 4u * p, square);
        if (y - radius > top) continue;
        if (tiny > deep_x && deep_x > -tiny && tiny > deep_z && deep_z > -tiny) continue;
        const float unit = inverse_length(square);
        const float out_x = -(unit * deep_x), out_z = unit * deep_z;
        const float edge_x = fmaf(radius, out_x, x), edge_z = fmaf(radius, out_z, z);
        const int shifted = stage(g) == 9u && f32(g, f + F_HIPS) > -7.5f;
        const uint32_t ground = ground_below(g, edge_x, shifted ? edge_z + -0x1.999998p-3f : edge_z, 0);
        if (!(ground & 0x68u)) {
            w32(g, f + F_WALL_DEPTH + 4u * p, 0);
            continue;
        }
        const int more_x = fabsf(deep_x) - most_x > 0.0f, more_z = fabsf(deep_z) - most_z > 0.0f;
        if (more_x) {
            push_x = deep_x;
            most_x = fabsf(deep_x);
        }
        if (more_z) {
            push_z = deep_z;
            most_z = fabsf(deep_z);
        }
        if (!more_x && !more_z) continue;
        way_x = out_x;
        way_z = out_z;
        at_x = deep_x + x;
        at_z = deep_z + z;
        climbs = stage(g) != 6u && !(ground & 0x48u);
        state |= AT_WALL;
    }
    push_z = -push_z;
    if (99.0f > top) {
        if ((flags & M_JUMP) && (u32(g, f + F_RING) & 0x20u)) {
            const float deep = f32(g, f + F_WALL_DEPTH + 4u * 13u);
            const float pushed = fmaf(-push_z, -push_z, push_x * push_x);
            if (!(0x1.70a3d6p-4f > deep * deep - pushed)) state |= FREE_STATE;
        }
        if (climbs && flies && !(u32(g, f + F_ENDED_STATE) & AT_WALL)) {
            int low = 0;
            if (!(state & S_RING_OUT) && !(state & FREE_STATE) && !(flags & 0x100u)) {
                const float step = 0x1.999998p-3f;
                top = highest_ground(g, at_x, at_z, step * way_x, step * way_z);
                wf(g, f + F_WALL_TOP, top);
                for (uint32_t i = 0; i < 6u; ++i) {
                    const uint32_t p = outer_point(g, i);
                    low |= !(f32(g, point(g, f, p) + 4u) - f32(g, f + F_RADII + 4u * p) > top);
                }
            }
            if (!low) { /* over it */
                push_x = push_z = 0.0f;
                state &= ~AT_WALL;
            }
        }
    }
    wf(g, f + F_SHOVE_X, push_x);
    wf(g, f + F_SHOVE_Z, push_z);
    w32(g, f, state);
}

/* 0x0C0CAF5E: both, and two that hold each other move as one. */
static void touch_both_walls(vf3_retail *g, uint32_t pair, uint32_t a, uint32_t b)
{
    touch_walls(g, a);
    touch_walls(g, b);
    if (!((u32(g, a + F_FLAGS) | u32(g, b + F_FLAGS)) & 0x2000u) || !u8(g, pair + PAIR_COUNT)) return;
    for (uint32_t axis = 0; axis < 12u; axis += 8u) {
        const float from_a = f32(g, a + F_SHOVE_X + axis), from_b = f32(g, b + F_SHOVE_X + axis);
        const float by = 0.0f > fabsf(from_a) - fabsf(from_b) ? from_b : from_a;
        wf(g, a + F_SHOVE_X + axis, by);
        wf(g, b + F_SHOVE_X + axis, by);
    }
}

/* ---- who hits ---- */

/* 0x0C074E7C: a strike of this class does not reach a fighter in that state. */
static void note_reach(vf3_retail *g, uint32_t f, uint32_t other)
{
    const uint32_t flags = u32(g, f + F_FLAGS), from = u32(g, other + F_FLAGS);
    const uint32_t class = u8(g, other + F_HIT_CLASS);
    const int down = (flags & 0x20000u) != 0, jumps = (flags & M_JUMP) != 0;
    int misses = 0;
    if ((from & M_ATTACK) && !(from & M_STARTUP)) {
        if (down && !jumps && class != 4u && class != 5u) misses = 1;
        else misses = !u32(g, f + 0x14CCu) && !down && (class == 2u || class == 5u)
                      && (jumps || (flags & 0x80000u));
    }
    w32(g, f + F_OUT_OF_REACH, misses ? 0xFFFFFFFFu : 0u);
}

/* 0x0C074EE0: does this fighter's strike touch the other now? */
static int strike_lands(vf3_retail *g, uint32_t f, uint32_t other)
{
    enum { HAS_HIT = 0x1000 };
    const uint32_t motion = u16(g, f + F_MOTION), last = u16(g, f + 0x2004u);
    const int strikes = (u32(g, f + F_FLAGS) & M_ATTACK) != 0;
    w16(g, f + 0x2004u, motion);
    if (!strikes || last != motion) clear32(g, f, HAS_HIT);
    if (!strikes || (u32(g, f) & HAS_HIT) || u16(g, f + F_FRAME) < u16(g, f + F_STARTUP_END)) return 0;
    const uint32_t limb = limb_points(g, f);
    uint32_t touched = 0;
    for (uint32_t i = 0; i < 32u; ++i)
        if (limb & (TOP >> i)) touched |= u32(g, f + F_TOUCHED + 4u * i);
    touched &= ~u32(g, other + F_OUT_OF_REACH);
    w32(g, other + F_PARTS, touched);
    if (touched) set32(g, f, HAS_HIT);
    return touched != 0;
}

/* 0x0C074E1C and 0x0C074FEE: when both land at once, one wins or both are hit. */
void exchange_strikes(vf3_retail *g)
{
    const uint32_t a = u32(g, G_PLAYER_A), b = u32(g, G_PLAYER_B);
    if (paused(g)) return;
    note_reach(g, a, b);
    note_reach(g, b, a);
    const int from_a = strike_lands(g, a, b), from_b = strike_lands(g, b, a);
    int order = from_a - from_b; /* above 0: a hits, below: b, 0: both */
    if (!from_a && !from_b) return;
    if (from_a && from_b) {
        order = (int)(u32(g, a + F_FLAGS) >> 16 & 1u) - (int)(u32(g, b + F_FLAGS) >> 16 & 1u);
        if (!order) order = (int)u8(g, a + F_DAMAGE) - (int)u8(g, b + F_DAMAGE);
        if (!order) {
            const int healthier = (int)u16(g, a + F_HEALTH) - (int)u16(g, b + F_HEALTH);
            if (healthier < -50 || healthier > 50) order = -healthier;
        }
        if (!order) order = (int)u16(g, b + F_STARTUP_END) - (int)u16(g, a + F_STARTUP_END);
    }
    if (order >= 0) strike(g, a, b);
    if (order <= 0) strike(g, b, a);
}

/* ---- the task ---- */

static void clear_pushes(vf3_retail *g, uint32_t a, uint32_t b, uint32_t field)
{
    no_push(g, a, field);
    no_push(g, b, field);
}

static void steer_both(vf3_retail *g, uint32_t a, uint32_t b) /* 0x0C0C674A */
{
    find_footing(g, a, b);
    find_footing(g, b, a);
}

#ifdef VF3_SOFT_FLOAT
/* The same pose, higher or lower. */
static void lift_pose(vf3_retail *g, uint32_t f, float by)
{
    static const uint16_t more[] = { 0x6F4, 0x774, 0x22C4, 0x22D0, 0x22DC, 0x22F0, 0x22FC };
    const uint32_t points = u32(g, f + F_POINTS) + 4u;
    if (by == 0.0f) return;
    for (uint32_t i = 0; i < POINTS; ++i) wf(g, points + 12u * i, f32(g, points + 12u * i) + by);
    for (uint32_t at = 0x1B4u; at < 0x600u; at += 64u) wf(g, f + at, f32(g, f + at) + by);
    for (uint32_t at = 0x1F00u; at < 0x1F50u; at += 12u) wf(g, f + at, f32(g, f + at) + by);
    for (unsigned i = 0; i < sizeof more / sizeof *more; ++i) wf(g, f + more[i], f32(g, f + more[i]) + by);
}
#endif

static void drop_both(vf3_retail *g, uint32_t a, uint32_t b) /* 0x0C074800, 0x0C0C6E7E */
{
    wf(g, a + F_Y, f32(g, a + F_Y) + f32(g, a + F_SHOVE_Y));
    wf(g, b + F_Y, f32(g, b + F_Y) + f32(g, b + F_SHOVE_Y));
    w32(g, a + F_SHOVED_Y, 0);
    for (unsigned i = 0; i < 2u; ++i) {
        const uint32_t f = i ? b : a;
        reach_ground(g, f);
#ifdef VF3_SOFT_FLOAT /* see new_pose() */
        if (!(u8(g, f + 0x1FDDu) & 0x20u)) {
            lift_pose(g, f, f32(g, f + F_SHOVE_Y));
            continue;
        }
#endif
        pose_body(g, f, u32(g, f + F_POINTS));
    }
}

/* 0x0C073850: the first time, before anybody moved. */
void begin_contact(vf3_retail *g, uint32_t pair)
{
    const uint32_t a = u32(g, G_PLAYER_A), b = u32(g, G_PLAYER_B);
    if (paused(g)) return;
    w32(g, a + 0x2320u, 4);
    w32(g, b + 0x2320u, 4);
    clear_pushes(g, a, b, F_SHOVE_X);
    clear_pushes(g, a, b, F_SHOVED_X);
    touch_ground_points(g, a);
    touch_ground_points(g, b);
    steer_both(g, a, b);
    drop_both(g, a, b);
    face_pair(g, pair, a, b);
}

/* 0x0C0738EA */
void run_contact(vf3_retail *g, uint32_t pair)
{
    const uint32_t a = u32(g, G_PLAYER_A), b = u32(g, G_PLAYER_B);
    if (paused(g)) return;
    clear32(g, a, AT_WALL);
    clear32(g, b, AT_WALL);
    clear_pushes(g, a, b, F_SHOVE_X);
    if (stage(g) != 13u) {
        hold_inside(g, a);
        hold_inside(g, b);
    }
    const int walls = (u32(g, G_STAGE_FLAGS) & 2u) != 0;
    if (stage(g) == 15u) {
        round_walls(g, a);
        round_walls(g, b);
    } else if (walls) {
        touch_both_walls(g, pair, a, b);
        push_level(g, a);
        push_level(g, b);
        move_root(g, a);
        move_root(g, b);
    }
    steer_both(g, a, b);
    drop_both(g, a, b);
    clear_pushes(g, a, b, F_SHOVED_X);
    touch_ground_points(g, a);
    touch_ground_points(g, b);
    push(g, a);
    push(g, b);
    w32(g, a + F_SHOVE_Y, 0);
    w32(g, b + F_SHOVE_Y, 0);
    if (u32(g, a) & u32(g, b) & 1u) {
        if (f32(g, a + F_DISTANCE) > 3.0f) {
            keep_near(g, a, b);
            face_pair(g, pair, a, b);
        } else {
            touch_bodies(g, pair, a, b);
            part_bodies(g, pair, a, b);
            push(g, a);
            push(g, b);
            for (uint32_t axis = 0; axis < 12u; axis += 8u) {
                w32(g, a + F_SHOVE_X + axis, 0);
                w32(g, b + F_SHOVE_X + axis, 0);
            }
        }
    }
    if (walls) touch_both_walls(g, pair, a, b);
    push_level(g, a);
    push_level(g, b);
    move_fighter(g, a);
    move_fighter(g, b);
    exchange_strikes(g);
    w32(g, a + 0x2320u, u32(g, a + F_RING));
}
