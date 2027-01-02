/* From joint angles to a body: the skeleton's matrices and the 28 points that
 * the rest of the fight measures with (0x0C09EA66, 0x0C09EAE2 and their parts).
 * The limbs do not follow the angles alone.  The animation says where a hand
 * or a foot goes and the two bones in between are bent to reach it. */
#include "fight_number.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

typedef struct { num m[16]; } matrix; /* columns; the fourth is the place */
typedef struct { num x, y, z; } point;

enum { PLACE = 12 };

#define ONE N(1.0f)
static const matrix identity = { { ONE, 0, 0, 0, 0, ONE, 0, 0, 0, 0, ONE, 0, 0, 0, 0, ONE } };

/* Replaces two columns of a by their turns into each other.  The last line of
 * a matrix is always 0, 0, 0, 1. */
static void rotate(matrix *a, unsigned from, unsigned to, num s, num c)
{
    num *first = a->m + 4u * from, *second = a->m + 4u * to;
    for (unsigned i = 0; i < 3u; ++i) {
        const num x = first[i], y = second[i];
        first[i] = nsum2(x, c, y, s);
        second[i] = nsum2(x, -s, y, c);
    }
}

static void turn_x(matrix *a, uint32_t angle)
{
    num s, c;
    nsine_cosine(angle, &s, &c);
    rotate(a, 1, 2, s, c);
}

static void turn_y(matrix *a, uint32_t angle)
{
    num s, c;
    nsine_cosine(angle, &s, &c);
    rotate(a, 2, 0, s, c);
}

static void turn_z(matrix *a, uint32_t angle)
{
    num s, c;
    nsine_cosine(angle, &s, &c);
    rotate(a, 0, 1, s, c);
}

/* Three angles of the record, about z, y and x. */
static void turn(const vf3_retail *g, matrix *a, uint32_t angles)
{
    turn_z(a, u16(g, angles));
    turn_y(a, u16(g, angles + 2u));
    turn_x(a, u16(g, angles + 4u));
}

static num line(const matrix *a, unsigned i, num x, num y, num z)
{
    return nsum3(a->m[i], x, a->m[4u + i], y, a->m[8u + i], z, a->m[PLACE + i]);
}

static point at(const matrix *a, num x, num y, num z)
{
    return (point){ line(a, 0, x, y, z), line(a, 1, x, y, z), line(a, 2, x, y, z) };
}

static void move(matrix *a, num x, num y, num z)
{
    const point to = at(a, x, y, z);
    a->m[PLACE] = to.x;
    a->m[PLACE + 1] = to.y;
    a->m[PLACE + 2] = to.z;
}

static point place(const matrix *a) { return (point){ a->m[12], a->m[13], a->m[14] }; }

static void set_place(matrix *a, point p)
{
    a->m[12] = p.x;
    a->m[13] = p.y;
    a->m[14] = p.z;
}

/* Further along one of its own axes; bones lie along the first. */
static void slide(matrix *a, unsigned axis, num length)
{
    for (unsigned i = 0; i < 3u; ++i)
        a->m[PLACE + i] = muladd(length, a->m[4u * axis + i], a->m[PLACE + i]);
}

static matrix facing_of(const matrix *a, const matrix *where)
{
    matrix out = *a;
    set_place(&out, place(where));
    return out;
}

/* p as seen from a, which has no scale. */
static num seen_along(const num *axis, const num *from, point p)
{
    const num start = nsum3(axis[0], from[0], axis[1], from[1], axis[2], from[2], 0);
    return nsum3(axis[0], p.x, axis[1], p.y, axis[2], p.z, 0 - start);
}

static point seen_from(const matrix *a, point p)
{
    return (point){ seen_along(a->m, a->m + PLACE, p), seen_along(a->m + 4, a->m + PLACE, p),
                    seen_along(a->m + 8, a->m + PLACE, p) };
}

void turn_by(const vf3_retail *g, uint32_t part, uint32_t vector, float out[3])
{
    const float x = f32(g, vector), y = f32(g, vector + 4u), z = f32(g, vector + 8u);
    for (uint32_t i = 0; i < 3u; ++i)
        out[i] = sum3(f32(g, part + 4u * i), x, f32(g, part + 16u + 4u * i), y,
                      f32(g, part + 32u + 4u * i), z, 0.0f);
}

static point read_point(const vf3_retail *g, uint32_t from)
{
    return (point){ rn(g, from), rn(g, from + 4u), rn(g, from + 8u) };
}

static void write_point(vf3_retail *g, uint32_t to, point p)
{
    wn(g, to, p.x);
    wn(g, to + 4u, p.y);
    wn(g, to + 8u, p.z);
}

static void write_matrix(vf3_retail *g, uint32_t to, const matrix *a)
{
    for (uint32_t i = 0; i < 16u; ++i) wn(g, to + 4u * i, a->m[i]);
}

/* The directions alone; the place in memory stays. */
static void write_facing(vf3_retail *g, uint32_t to, const matrix *a)
{
    for (uint32_t i = 0; i < 16u; ++i)
        if (i < 12u || i == 15u) wn(g, to + 4u * i, a->m[i]);
}

/* 0x0C09DC34: a's first axis points at p.  Returns how far that is. */
static num aim(matrix *a, point p)
{
    p = seen_from(a, p);
#ifdef VF3_SOFT_FLOAT
    const num flat = vf3_length(p.x, p.y, 0), full = vf3_length(p.x, p.y, p.z);
    if (flat) rotate(a, 0, 1, ratio(p.y, flat), ratio(p.x, flat));
    if (full) rotate(a, 2, 0, -ratio(p.z, full), ratio(flat, full));
    return full;
#else
    const float flat = fmaf(p.x, p.x, p.y * p.y), full = fmaf(p.z, p.z, flat);
    const float per_flat = inverse_length(flat), per_full = inverse_length(full);
    rotate(a, 0, 1, per_flat * p.y, per_flat * p.x);
    rotate(a, 2, 0, -(per_full * p.z), nroot(flat) * per_full);
    return nroot(full);
#endif
}

static num within_one(num v) { return v > ONE ? ONE : -ONE > v ? -ONE : v; }

/* The sine that goes with a cosine. */
static num beside(num cosine) { return nroot(ONE - times(cosine, cosine)); }

typedef struct { num shoulder, half_sine, half_cosine; } bend;

/* Two bones, a and b long, that have to span a distance: the cosine at the
 * near joint and half of the far joint's angle.  Zero when out of reach. */
static int bend_to(num a, num b, num distance, bend *out)
{
    if (!(a + b > distance)) return 0;
#ifdef VF3_SOFT_FLOAT /* four more bits, as both lengths are short */
    a *= 16;
    b *= 16;
    distance *= 16;
#endif
    const num aa = times(a, a), bb = times(b, b), dd = times(distance, distance);
    out->shoulder = within_one(ratio(dd - aa + bb, times(b, distance) * 2));
    const num cosine = within_one(ratio(bb + aa - dd, times(a, b) * 2)), half = times(cosine, N(0.5f));
    out->half_sine = nroot(half + N(0.5f));
    out->half_cosine = nroot(N(0.5f) - half);
    return 1;
}

static uint32_t shape(const vf3_retail *g, uint32_t f)
{
    return 0x0C10D3C4u + 108u * u8(g, f + F_CHARACTER);
}

/* 0x0C09DA72: where the animation puts the seven goals, in the world. */
static void place_goals(vf3_retail *g, uint32_t f)
{
    enum { FROM = 0x1D04, TO = 0x1EFC };
    const uint32_t state = u32(g, f), flags = u32(g, f + F_FLAGS);
    point root = read_point(g, f + F_X), origin = { 0, 0, 0 };
    if (!(flags & 0x29000u)) {
        switch (u8(g, f + F_CHARACTER)) {
        case 6: root.y -= N(0x1.eb851ep-6f); break;
        case 8: root.y -= N(0x1.eb851ep-5f); break;
        case 11: root.y -= N(0x1.c28f5cp-5f); break;
        case 12: root.y -= N(0x1.47ae14p-6f); break;
        default: break;
        }
    }
    if (state & 0x20000000u) origin = read_point(g, f + FROM);
    matrix body = identity;
    move(&body, root.x, root.y, root.z);
    turn_y(&body, u16(g, f + F_ANGLE));
    const int flat = (u32(g, G_EVENTS) & 0x800u) && !(state & 0x8000u) && (state & 0x40000u)
                     && (flags & 0x21000u);
    for (uint32_t i = 0; i < 7u; ++i) {
        const point p = read_point(g, f + FROM + 12u * i);
        write_point(g, f + TO + 12u * i,
                    at(&body, p.x - origin.x, flat ? 0 : p.y - origin.y, p.z - origin.z));
    }
}

static int32_t clamped(int32_t v, int32_t low, int32_t high)
{
    return v > high ? high : v < low ? low : v;
}

/* A quarter of the way. */
static num eased(num last, num there)
{
#ifdef VF3_SOFT_FLOAT
    return (3 * last + there) >> 2;
#else
    return fmaf(3.0f, last, there) * 0.25f;
#endif
}

/* 0x0C09DCDC: the head looks at the other one's, within what a neck allows. */
static void turn_head(vf3_retail *g, uint32_t f, uint32_t sizes, matrix *chest)
{
    enum { LOOK = 0x1FC8, SIDE = 0x1FD4, NOD = 0x1FD8 };
    const uint32_t state = u32(g, f), character = u8(g, f + F_CHARACTER), motion = u16(g, f + F_MOTION);
    const uint32_t other = u32(g, u8(g, f + F_SIDE) ? 0x0C29BB94u : 0x0C29BB98u);
    point look = read_point(g, f + 0x1F14u);
    int as_animated = 1; /* looks where the motion says, at once */
    if (state & 0x400u) {
        w32(g, f, state & ~0x400u);
    } else if (!(state & 0x100u)) {
        if (u32(g, f + F_FLAGS) & 0x88836020u) {
            look.y += rn(g, f + 0x2308u);
        } else {
            const point there = read_point(g, other + 0x1F0u), last = read_point(g, f + LOOK);
            look.x = eased(last.x, there.x);
            look.y = eased(last.y, there.y);
            look.z = eased(last.z, there.z);
            as_animated = 0;
        }
    }
    write_point(g, f + LOOK, look);
    matrix neck = *chest;
    slide(&neck, 0, rn(g, f + 0xC0u));
    move(chest, rn(g, sizes), 0, 0);
    turn(g, chest, f + 0x1F5Cu);
    const point p = seen_from(chest, look);

    const int free_neck = motion == 0x886u || motion == 0x88Du;
    int32_t side = (int16_t)nheading(g, p.y, p.x);
    if (!free_neck) {
        const int32_t most = character == 12u ? 0x2800 : 0x3800;
        if (as_animated && motion == 0x48u && side < 0) side = 0x4000;
        side = clamped((int16_t)(side - 0x4000), -most, most) + 0x4000;
    }
    const int32_t last_side = (int32_t)u32(g, f + SIDE), last_nod = (int32_t)u32(g, f + NOD);
    int32_t change = (int16_t)(side - last_side);
    if (!as_animated) change = clamped(change, -0x300, 0x300);
    side = last_side + change;
    w32(g, f + SIDE, (uint32_t)side);

    int32_t nod = -(int16_t)nheading(g, p.z, length2(p.x, p.y));
    if (!as_animated) nod += (int32_t)u16(g, 0x0C10DAD0u + 2u * character);
    change = nod - last_nod;
    if (!as_animated) change = clamped(change, -0x100, 0x100);
    nod = last_nod + change;
    if (!free_neck) nod = clamped(nod, -0x2000, character == 12u ? 0x800 : 0x1000);
    w32(g, f + NOD, (uint32_t)nod);

    turn_z(chest, (uint32_t)side);
    turn_y(chest, (uint32_t)nod);
    const matrix head = facing_of(chest, &neck);
    write_matrix(g, f + 0x1C0u, &head);
}

typedef struct {
    uint32_t bones;  /* lengths measured on the model */
    uint32_t out;    /* matrices, 0x40 bytes each */
    uint32_t sizes;  /* lengths of the animation's own skeleton */
    uint32_t goal;   /* where the hand or foot goes */
    uint32_t elbow;  /* matrix of the middle joint */
    uint32_t angles;
    uint32_t marks;  /* points along the limb, in the limb's frame */
    uint32_t points;
} limb;

/* 0x0C09E060: collar, upper arm, forearm, hand.  Leaves a at the hand. */
static void pose_arm(vf3_retail *g, const limb *l, uint32_t shift, matrix a)
{
    const uint32_t s = l->bones;
    const point joint = at(&a, rn(g, s), 0, -rn(g, s + 8u));
    move(&a, rn(g, l->sizes), 0, rn(g, l->sizes + 4u));
    turn(g, &a, l->angles);
    matrix collar = a;
    set_place(&collar, joint);
    write_matrix(g, l->out, &collar);
    matrix upper = collar;
    move(&upper, rn(g, s + 12u), 0, -rn(g, s + 20u));

    slide(&a, 2, rn(g, l->sizes + 8u));
    turn(g, &a, l->angles + 6u);
    const point goal = read_point(g, l->goal), by = read_point(g, shift);
    const num distance = aim(&a, (point){ goal.x + by.x, goal.y + by.y, goal.z + by.z });
    write_facing(g, l->out + 0xC0u, &a);
    matrix fore;
    bend b;
    num low = 0;
    if (bend_to(rn(g, l->sizes + 12u), rn(g, l->sizes + 16u), distance, &b)) {
        rotate(&a, 0, 1, beside(b.shoulder), b.shoulder);
        fore = a;
        low = -b.half_sine;
        rotate(&a, 0, 1, low, b.half_cosine);
        write_facing(g, l->elbow, &a);
        rotate(&a, 0, 1, low, b.half_cosine);
    } else {
        fore = a;
        write_facing(g, l->elbow, &a);
    }
    upper = facing_of(&a, &upper);
    write_matrix(g, l->out + 0x40u, &upper);
    a = upper;
    write_point(g, l->points, place(&a));
    write_point(g, l->points + 12u, at(&a, rn(g, l->marks), 0, 0));
    slide(&a, 0, rn(g, s + 24u));
    wn(g, l->elbow + 0x30u, low);
    fore = facing_of(&fore, &a);
    write_matrix(g, l->out + 0x80u, &fore);
    a = fore;
    write_point(g, l->points + 24u, place(&a));
    write_point(g, l->points + 36u, at(&a, rn(g, l->marks + 4u), 0, 0));
    move(&a, rn(g, s + 36u), 0, 0);
    turn(g, &a, l->angles + 12u);
    write_matrix(g, l->out + 0xC0u, &a);
    write_point(g, l->points + 48u, at(&a, rn(g, l->marks + 8u), 0, 0));
}

/* 0x0C09E6B2: thigh, shin, foot.  The foot keeps to the body's own facing. */
static void pose_leg(vf3_retail *g, uint32_t f, const limb *l, num lift, uint32_t twist,
                     uint32_t heel, matrix a)
{
    const uint32_t s = l->bones;
    matrix thigh = a;
    move(&thigh, rn(g, s), 0, -rn(g, s + 8u));
    move(&a, rn(g, l->sizes), 0, rn(g, l->sizes + 4u));
    turn(g, &a, l->angles);
    const point goal = read_point(g, l->goal);
    const num distance = aim(&a, (point){ goal.x, goal.y + lift, goal.z });
    matrix shin;
    bend b;
    if (bend_to(rn(g, l->sizes + 8u), rn(g, l->sizes + 12u), distance, &b)) {
        rotate(&a, 0, 1, -beside(b.shoulder), b.shoulder);
        shin = a;
        rotate(&a, 0, 1, b.half_sine, b.half_cosine);
        write_facing(g, l->elbow, &a);
        rotate(&a, 0, 1, b.half_sine, b.half_cosine);
    } else {
        shin = a;
        write_facing(g, l->elbow, &a);
    }
    a = facing_of(&a, &thigh);
    write_matrix(g, l->out, &a);
    write_point(g, l->points, place(&a));
    write_point(g, l->points + 12u, at(&a, rn(g, l->marks), 0, 0));
    slide(&a, 0, rn(g, s + 12u));
    write_point(g, l->elbow + 0x30u, place(&a));
    a = facing_of(&shin, &a);
    write_matrix(g, l->out + 0x40u, &a);
    write_point(g, l->points + 24u, place(&a));
    write_point(g, l->points + 36u, at(&a, rn(g, l->marks + 4u), 0, 0));
    write_point(g, l->points + 48u, at(&a, rn(g, l->marks + 8u), 0, 0));
    move(&a, rn(g, s + 24u), 0, 0);
    const point ankle = place(&a);
    a = identity;
    turn_y(&a, u16(g, f + F_ANGLE));
    turn_z(&a, u16(g, l->angles + 6u));
    turn_y(&a, u16(g, l->angles + 8u));
    turn_x(&a, u16(g, l->angles + 10u) + twist);
    set_place(&a, ankle);
    write_matrix(g, l->out + 0x80u, &a);
    write_point(g, heel, at(&a, 0, N(-0x1.999998p-4f), N(-0x1.999998p-3f)));
    write_point(g, l->points + 60u, at(&a, 0, rn(g, l->marks + 12u), 0));
    write_point(g, l->points + 72u, at(&a, 0, rn(g, l->marks + 16u), rn(g, l->marks + 20u)));
}

static uint32_t halfway(const vf3_retail *g, uint32_t a, uint32_t b)
{
    const uint32_t from = u16(g, a);
    return from + (uint32_t)((int16_t)(u16(g, b) - from) >> 1);
}

/* 0x0C09E4C8: the hips, and two points beside them.  The legs hang from here. */
static void pose_hips(vf3_retail *g, uint32_t f, matrix *a)
{
    turn(g, a, f + 0x1F86u);
    turn_z(a, u16(g, 0x0C10DAEAu + 2u * u8(g, f + F_CHARACTER)));
    turn_y(a, u16(g, f + 0x22BCu));
    turn_z(a, 0u - u16(g, f + 0x22BEu));
    for (unsigned i = 0; i < 3u; ++i) { /* a quarter turn about z */
        const num across = a->m[i];
        a->m[i] = -a->m[4u + i];
        a->m[4u + i] = across;
    }
    write_matrix(g, f + 0x440u, a);
    write_point(g, f + 0x22C0u, (point){ muladd(N(0.25f), a->m[0], a->m[12]), muladd(N(0.25f), a->m[1], a->m[13]),
                                         muladd(N(0.25f), a->m[2], a->m[14]) });
    write_point(g, f + 0x22CCu, at(a, N(0x1.999998p-4f), 0, N(0x1.999998p-3f)));
    write_point(g, f + 0x22D8u, at(a, N(0x1.999998p-4f), 0, N(-0x1.999998p-3f)));
}

/* 0x0C09EAE2 */
void pose_body(vf3_retail *g, uint32_t f, uint32_t points)
{
    const uint32_t k = shape(g, f);
    const uint32_t sizes = u32(g, 0x0C10DABCu + 4u * (u8(g, f + F_CHARACTER) == 12u ? 2u : u8(g, f + 0x1FBFu)));
    place_goals(g, f);
    matrix root = identity;
    turn_y(&root, u16(g, f + F_ANGLE));
    turn(g, &root, f + 0x1F50u);
    set_place(&root, read_point(g, f + 0x1EFCu));

    matrix chest = root;
    turn_z(&chest, u16(g, f + 0x1F56u));
    turn_y(&chest, u16(g, f + 0x1F58u) + u16(g, f + 0x22E4u));
    turn_x(&chest, u16(g, f + 0x1F5Au));
    const point up = read_point(g, f + 0x1F08u), by = read_point(g, f + 0x208Cu);
    aim(&chest, (point){ up.x + by.x, up.y + by.y, up.z + by.z });
    write_matrix(g, f + 0x180u, &chest);
    write_point(g, points + 12u, at(&chest, rn(g, k), rn(g, k + 8u), rn(g, k + 4u)));
    write_point(g, points, at(&chest, rn(g, k), rn(g, k + 8u), -rn(g, k + 4u)));
    matrix head = chest;
    turn_head(g, f, sizes, &head);
    write_point(g, points + 24u, at(&head, rn(g, k + 12u), rn(g, k + 16u), rn(g, k + 20u)));

    const limb left_arm = { f + 0xCCu, f + 0x200u, sizes + 4u, f + 0x1F20u,
                            f + 0x640u, f + 0x1F62u, k + 24u, points + 0x24u };
    const limb right_arm = { f + 0xFCu, f + 0x300u, sizes + 24u, f + 0x1F2Cu,
                             f + 0x680u, f + 0x1F74u, k + 36u, points + 0x60u };
    pose_arm(g, &left_arm, f + 0x2098u, chest);
    pose_arm(g, &right_arm, f + 0x20A4u, chest);
    write_point(g, points + 0x9Cu, at(&root, rn(g, k + 48u), rn(g, k + 52u), rn(g, k + 56u)));

    matrix waist = root; /* between chest and hips */
    turn_z(&waist, halfway(g, f + 0x1F86u, f + 0x1F56u));
    turn_y(&waist, halfway(g, f + 0x1F88u, f + 0x1F58u));
    turn_x(&waist, halfway(g, f + 0x1F8Au, f + 0x1F5Au));
    turn_z(&waist, 0x4000u);
    write_matrix(g, f + 0x400u, &waist);
    pose_hips(g, f, &root);

    const limb left_leg = { f + 0x138u, f + 0x480u, sizes + 44u, f + 0x1F38u,
                            f + 0x6C0u, f + 0x1F8Cu, k + 60u, points + 0xA8u };
    const limb right_leg = { f + 0x15Cu, f + 0x540u, sizes + 60u, f + 0x1F44u,
                             f + 0x740u, f + 0x1F98u, k + 84u, points + 0xFCu };
    w16(g, f + 0x22E6u, u16(g, f + 0x22E8u));
    pose_leg(g, f, &left_leg, rn(g, f + 0x20B4u), u16(g, f + 0x22E8u), f + 0x22ECu, root);
    w16(g, f + 0x22E6u, u16(g, f + 0x22EAu));
    pose_leg(g, f, &right_leg, rn(g, f + 0x20C0u), u16(g, f + 0x22EAu), f + 0x22F8u, root);
}

/* 0x0C09EA66: a new frame's body; the last one's points stay for comparison. */
void new_pose(vf3_retail *g, uint32_t f)
{
    const uint32_t points = u32(g, f + 0x1390u);
    w32(g, f + 0x1390u, u32(g, f + F_POINTS));
    w32(g, f + F_POINTS, points);
#ifdef VF3_SOFT_FLOAT
    /* The original makes the pose again once it knows what the ground asks of
     * it.  Here the next frame's pose does as the last one's ground asked. */
    const int follows = (u8(g, f + 0x1FDDu) & 0x20u) != 0;
    if (!follows) pose_body(g, f, points);
#endif
    for (uint32_t at = 0x208Cu; at < 0x20C8u; at += 4u) w32(g, f + at, 0);
    w32(g, f + 0x22BCu, 0);
    for (uint32_t at = 0x22E4u; at < 0x22ECu; at += 2u) w16(g, f + at, 0);
    w32(g, f + 0x2308u, 0);
#ifdef VF3_SOFT_FLOAT
    if (!follows) return;
#endif
    pose_body(g, f, points);
}

/* 0x0C09532C: what bends a limb this frame besides its motion: a blow or a
 * guard that reaches for its height, and the recoil of a body that was hit. */
void bend_limbs(vf3_retail *g, uint32_t f)
{
    static const uint16_t limb_shift[4] = { 0x2098, 0x20A4, 0x20B0, 0x20BC };
    enum { AIMED = 0x1A73, FADING = 0x1A2E, FADE = 0x193E, RECOIL = 0x203A };
    if (u32(g, G_PAUSE) & 0x80001u) return;
    const uint32_t limbs = u8(g, f + AIMED);
    if ((u32(g, f + F_HEADER) & 0x00800000u) && limbs) {
        const uint32_t step = u8(g, f + 0x63u);
        if (!step) {
            w8(g, f + AIMED, 0);
        } else {
            int32_t time = (int32_t)(u16(g, f + F_FRAME) << 16 | u16(g, f + F_FRACTION)) >> 8;
            uint32_t rate = 0x1A88u;
            if (step != 1u) {
                time = (int32_t)(u16(g, f + F_RECOVERY_END) << 8) - time;
                rate = 0x1A8Cu;
            }
            const float height = f32(g, f + rate) * (float)time;
            const uint32_t fading = u8(g, f + FADING);
            if (fading) {
                const int32_t left = s16(g, f + FADE) - 1;
                w16(g, f + FADE, (uint32_t)left);
                if (left < 1) w8(g, f + FADING, 0);
                for (uint32_t i = 0; left >= 1 && i < 4u; ++i)
                    if (fading >> i & 1u)
                        wf(g, f + limb_shift[i] + 4u, f32(g, f + 0x1A90u) * (float)(left * 256));
            }
            for (uint32_t i = 0; i < 4u; ++i)
                if (limbs >> i & 1u) wf(g, f + limb_shift[i] + 4u, height);
        }
    }
    const uint32_t left = u8(g, f + RECOIL), moved = u8(g, f + RECOIL + 1u);
    if (!left) return;
    const float part = (float)left;
    for (uint32_t i = 0; i < 4u; ++i) {
        if (!(moved >> i & 1u)) continue;
        const uint32_t at = f + limb_shift[i];
        const float up = f32(g, f + 0x1920u) * part;
        wf(g, at, f32(g, f + 0x191Cu) * part);
        wf(g, at + 8u, f32(g, f + 0x1924u) * part);
        wf(g, at + 4u, up + f32(g, at + 4u));
    }
    wf(g, f + 0x208Cu, part * f32(g, f + 0x1928u));
    wf(g, f + 0x2094u, part * f32(g, f + 0x192Cu));
    w8(g, f + RECOIL, left - 1u);
    if (left == 1u) {
        w16(g, f + F_RATE, 0x100);
        w16(g, f + F_FRACTION, 0);
    }
}
