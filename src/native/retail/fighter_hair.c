#include "fighter_hair.h"

#include "fight_number.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

enum {
    HAIR = 0x0C29BBF4, /* where the state is */
    MATRICES = 0x180, HEAD = 0x1C0,
    /* the state */
    H_PORTRAIT = 0x10, H_UNPLACED = 0x2C,
    H_WIND = 0x34, H_TURNED_WIND = 0x44, H_WIND_SPEED = 0x50, H_WIND_UNIT = 0x54,
    H_WAY = 0x5C, H_TIP = 0x68, H_TIP_WAY = 0x74,
    H_GROUND = 0x80, H_HEAD_GROUND = 0x84, H_FLOOR = 0x88,
    H_GUST_TURN = 0x94, H_GUST_SWELL = 0x96, H_SIDES = 0xA8, H_WAVES = 0xD0,
    H_CAPSULES = 0x1F0, H_BALLS = 0x5F0, H_LINKS = 0x8F0, H_KEPT = 0x68F0,
    SIDE_SIZE = 0x14, WAVE_SIZE = 0x24, CAPSULES_SIZE = 0x200, BALLS_SIZE = 0x180,
    LINKS_SIZE = 0x3000,
    /* a link, and what a root has after it */
    L_END = 0, L_START = 0x0C, L_SPEED = 0x18, L_LENGTH = 0x24, L_PER_LENGTH = 0x28,
    L_MODEL = 0x2C, L_ROLL = 0x2E, L_YAW = 0x30, L_PITCH = 0x32, L_FLAGS = 0x34,
    L_TOUCHES = 0x36, L_KIND = 0x37, LINK_SIZE = 0x38,
    R_FROM = 0x38, R_TOWARD = 0x44, R_JOINT = 0x54, R_WAVE = 0x56, R_WEIGHTS = 0x57,
    ROOT_SIZE = 0x58,
    /* flags of a link */
    USED = 1, ROOT = 2, FIXED = 4, LAST = 8, STIFF = 0x10, KEEP_TIP = 0x20, FROM_TIP = 0x40,
    HIDDEN = 0x80, TOUCHING = 0x100, LAID = 0x200, ROLLED = 0x400, ALTERNATES = 0x800,
    ON_GROUND = 0x1000, KEPT = 0x2000, RIGHT = 0x4000, THIN = 0x8000,
    /* the program's tables */
    STRANDS = 0x0C026EA4, BODY_BALLS = 0x0C028BE0, KINDS = 0x0C0FBB98,
    STAGE_WIND = 0x0C0FBA90, WEIGHTS = 0x0C0FC26C, FIXED_ANGLES = 0x0C0FB9FE,
    CAPSULE_LISTS = 0x0C0FC4D0, CAPSULES = 0x0C0FC5A0, TOUCH_LISTS = 0x0C0FC660,
    WIND_SCALES = 0x0C0FC820, EXTRAS = 0x0C0FC958, ACCESSORIES = 0x0C10F940,
    /* fields of KINDS */
    K_KEEP = 0, K_GRAVITY = 4, K_FOLLOW = 0x0C, K_STRAIGHTEN = 0x10, K_PULL = 0x14,
    SARAH = 2, LION = 10, AOI = 11, SHUN = 8, SARAH_2 = 15
};

#define ONE N(1.0f)

typedef struct { num x, y, z; } vec;
typedef struct { num m[16]; } frame;

static vec load(const vf3_retail *g, uint32_t a) { return (vec){ own(g, a), own(g, a + 4u), own(g, a + 8u) }; }
/* The strands' own memory, which store() writes. */
static vec have(const vf3_retail *g, uint32_t a) { return (vec){ own(g, a), own(g, a + 4u), own(g, a + 8u) }; }
static void store(vf3_retail *g, uint32_t a, vec v)
{
    put(g, a, v.x);
    put(g, a + 4u, v.y);
    put(g, a + 8u, v.z);
}
static vec add(vec a, vec b) { return (vec){ a.x + b.x, a.y + b.y, a.z + b.z }; }
static vec sub(vec a, vec b) { return (vec){ a.x - b.x, a.y - b.y, a.z - b.z }; }
static vec scale(vec a, num k) { return (vec){ times(a.x, k), times(a.y, k), times(a.z, k) }; }
static num dot(vec a, vec b) { return nsum3(a.x, b.x, a.y, b.y, a.z, b.z, 0); }
#ifdef VF3_SOFT_FLOAT
static num size_of(vec a) { return vf3_length(a.x, a.y, a.z); }
/* One over the length; too short a vector gives 0. */
static num per_size(vec a) { return ratio(ONE, size_of(a)); }
static num per_size2(num x, num y) { return ratio(ONE, vf3_length(x, y, 0)); }
#else
static num size_of(vec a) { return sqrtf(dot(a, a)); }
static num per_size(vec a) { return inverse_length(dot(a, a)); }
static num per_size2(num x, num y) { return inverse_length(fmaf(x, x, y * y)); }
#endif
static vec unit(vec a) { return scale(a, per_size(a)); }

static vec place(const vf3_retail *g, uint32_t matrix, vec p)
{
    num out[3];
    for (uint32_t i = 0; i < 3u; ++i)
        out[i] = nsum3(rn(g, matrix + 4u * i), p.x, rn(g, matrix + 16u + 4u * i), p.y,
                      rn(g, matrix + 32u + 4u * i), p.z, rn(g, matrix + 48u + 4u * i));
    return (vec){ out[0], out[1], out[2] };
}

static uint32_t side_at(const vf3_retail *g, uint32_t f, uint32_t at, uint32_t size)
{
    return u32(g, HAIR) + at + u8(g, f + F_SIDE) * size;
}

/* ---- hanging the strands ---- */

/* Sarah's second costume ties its hair for one opponent and not for another;
 * Aoi, Lion and Taka have another set. */
static uint32_t strands_of(const vf3_retail *g, uint32_t f, int portrait)
{
    const uint32_t costume = u8(g, f + F_COSTUME);
    if (portrait) return costume == SARAH_2 ? 0x1Bu : costume == 11u ? 0x1Cu : costume == 24u ? 0x1Du : costume;
    if (costume == 12u && u8(g, 0x0C29B947u)) return 0x1Au;
    if (costume == 11u && u8(g, 0x0C29B948u)) return 0x1Eu;
    if (costume == 24u && u8(g, 0x0C29B948u)) return 0x1Fu;
    if (costume != SARAH_2) return costume;
    const uint32_t other = u32(g, u8(g, f + F_SIDE) ? G_PLAYER_A : G_PLAYER_B);
    return u8(g, (u32(g, 0x0C29BB60u) ? 0x0C0FBA54u : 0x0C0FBA3Au) + u8(g, other + F_COSTUME));
}

/* The common part of a root and a link; returns where its record goes on. */
static void hang_link(vf3_retail *g, uint32_t link, uint32_t model, num length, uint32_t kind,
                      uint32_t touches, uint32_t flags)
{
    length = times(length, N(0x1.999998p-4f));
    w16(g, link + L_MODEL, model);
    put(g, link + L_LENGTH, length);
    put(g, link + L_PER_LENGTH, ratio(ONE, length));
    w8(g, link + L_KIND, kind);
    w8(g, link + L_TOUCHES, touches);
    w16(g, link + L_FLAGS, flags);
    store(g, link + L_SPEED, (vec){ 0, 0, 0 });
    store(g, link + L_END, (vec){ 0, 0, 0 });
}

static uint32_t shown(uint32_t flags, uint32_t joint, int portrait)
{
    if (!portrait) return flags;
    return flags | LAID | (joint == HEAD ? 0u : HIDDEN);
}

void hair_begin(vf3_retail *g, uint32_t f, int portrait)
{
    const uint32_t state = u32(g, HAIR), row = STRANDS + 8u * strands_of(g, f, portrait);
    const uint32_t side = side_at(g, f, H_SIDES, SIDE_SIZE);
    uint32_t link = side_at(g, f, H_LINKS, LINKS_SIZE), from = u32(g, row + 4u);
    uint32_t count = u16(g, row), wave = 0;
    int32_t roll = 0;

    w16(g, state + H_PORTRAIT, (u16(g, state + H_PORTRAIT) & ~1u) | (portrait ? 1u : 0u));
    w16(g, state + H_UNPLACED + 2u * u8(g, f + F_SIDE), 1);
    uint32_t habits = u16(g, 0x0C0FBA88u + 2u * (u8(g, 0x0C0FBA6Eu + u8(g, f + F_COSTUME)) >> 1));
    if (!portrait && rn(g, STAGE_WIND + 8u * stage(g)) != 0) habits |= 0x10u;
    w16(g, side, habits);
    w16(g, side + 4u, count);
    w16(g, side + 6u, u16(g, row + 2u));

    for (; count; --count) {
        const uint32_t joint = u16(g, from + 0x20u);
        uint32_t kind = u8(g, from + 0x22u), flags = u16(g, from + 0x24u), at = from + 0x26u;
        const vec start = load(g, from + 4u), way = sub(load(g, from + 16u), start);
        const num length = size_of(way);
        if (flags & ROLLED) {
            w16(g, link + L_ROLL, u16(g, at));
            at += 4u;
        }
        if (flags & ALTERNATES) {
            roll = flags & RIGHT ? 0x1000 : -0x1000;
            w16(g, link + L_ROLL, (uint32_t)roll);
        }
        if (!portrait && u8(g, f + F_CHARACTER) == SARAH && (flags & STIFF)) {
            kind = 8;
            flags = (flags & ~(uint32_t)STIFF) | FIXED;
        }
        if (flags & FIXED)
            for (uint32_t i = 0; i < 3u; ++i)
                w16(g, link + L_ROLL + 2u * i, u16(g, FIXED_ANGLES + 6u * kind + 2u * i));
        hang_link(g, link, u32(g, from), rn(g, from + 0x1Cu), kind, u8(g, from + 0x23u),
                  shown(flags, joint, portrait));
        store(g, link + R_FROM, start);
        store(g, link + R_TOWARD, length != 0 ? add(scale(way, ratio(ONE, length)), start) : load(g, from + 16u));
        w16(g, link + R_JOINT, joint);
        w8(g, link + R_WAVE, wave);
        w8(g, link + R_WEIGHTS, u8(g, at + 1u));
        if (u8(g, f + F_COSTUME) != SARAH) wave = (wave + 1u) & 7u;
        link += ROOT_SIZE;

        uint32_t links = u8(g, at);
        for (at += 2u; links; --links) {
            const uint32_t record = at;
            flags = u16(g, record + 8u);
            at += 10u;
            if (flags & ALTERNATES) {
                roll += flags & RIGHT ? 0x800 : -0x800;
                w16(g, link + L_ROLL, (uint32_t)roll);
            }
            if (flags & ROLLED) {
                w16(g, link + L_ROLL, u16(g, at));
                at += 4u;
            }
            hang_link(g, link, u32(g, record), rn(g, record + 4u), u8(g, at), u8(g, at + 1u),
                      shown(flags, joint, portrait));
            at += 2u;
            link += LINK_SIZE;
        }
        from = at;
    }
    w16(g, link + L_FLAGS, 0);
    set32(g, state, 1);
}

/* ---- the air ---- */

static void blow(vf3_retail *g, uint32_t state) /* 0x0C092294 */
{
    float speed, x, z, turns, swell;
    if (u16(g, state + H_PORTRAIT) & 1u) {
        speed = f32(g, 0x0C29BEB0u) * 0.125f;
        if (speed < 0x1.70a3d6p-5f) speed = 0x1.70a3d6p-5f;
        x = z = speed;
        turns = 38333.0f;
        swell = 0x1.4cccccp-1f;
    } else {
        float way = f32(g, STAGE_WIND + 8u * stage(g) + 4u);
        speed = f32(g, STAGE_WIND + 8u * stage(g));
        if (stage(g) == 2u && u32(g, G_CLOCK) == 0x6A4u) {
            speed = 0x1.26e978p-6f;
            way = 49152.0f;
        }
        if ((u32(g, G_PHASE) & 0x04000000u) || speed == 0.0f) {
            for (uint32_t i = 0; i < 4u; ++i) wf(g, state + H_WIND + 4u * i, 0.0f);
            return;
        }
        const uint32_t turn = u16(g, state + H_GUST_TURN) + 0x60u;
        const uint32_t gust = u16(g, state + H_GUST_SWELL) + 0x130u;
        w16(g, state + H_GUST_TURN, turn);
        w16(g, state + H_GUST_SWELL, gust);
        const uint32_t angle = turn + (uint32_t)(int32_t)(turn_sin(gust) * 30000.0f);
        speed = fmaf(turn_sin(angle), 0x1.999998p-3f, 0x1.999998p-1f) * speed;
        const uint32_t heading_now = (uint32_t)(int32_t)fmaf(turn_cos(angle), 8192.0f, way);
        x = speed * turn_cos(heading_now);
        z = speed * turn_sin(heading_now);
        turns = 153333.0f;
        swell = 1.5f;
    }
    wf(g, state + H_WIND, x);
    wf(g, state + H_WIND + 4u, speed);
    wf(g, state + H_WIND + 8u, z);
    wf(g, state + H_WIND + 12u, speed);

    /* Eight waves run down the strands, one link in a frame. */
    const uint32_t first = u16(g, state + H_WAVES) + (uint32_t)(int32_t)(speed * turns);
    w16(g, state + H_WAVES, first);
    for (uint32_t i = 0; i < 8u; ++i) {
        const uint32_t wave = state + H_WAVES + WAVE_SIZE * i;
        for (uint32_t j = 2; j < 9u; ++j) w32(g, wave + 4u * j, u32(g, wave + 4u));
        wf(g, wave + 4u, swell * turn_sin(i ? u16(g, wave) + first : first));
    }
}

/* What the wind is for this fighter: its costume decides how much of it. */
static void face_wind(vf3_retail *g, uint32_t state, uint32_t f) /* 0x0C0931C8 */
{
    const int portrait = u16(g, state + H_PORTRAIT) & 1u;
    const num share = rn(g, WIND_SCALES + 12u * u8(g, f + F_COSTUME) + (portrait ? 4u : 8u));
    vec wind = load(g, state + H_WIND);
    num speed = rn(g, state + H_WIND + 12u);
    if (speed != 0) {
        if (portrait && u8(g, f + F_SIDE)) wind.x = -wind.x;
        if (portrait && u8(g, f + F_CHARACTER) == AOI) {
            wind.x = -wind.x;
            wind.z = -wind.z;
        }
        wind = scale(wind, share);
        speed = times(speed, share);
    }
    store(g, state + H_TURNED_WIND, wind);
    put(g, state + H_WIND_SPEED, speed);
    #ifdef VF3_SOFT_FLOAT
    put(g, state + H_WIND_UNIT, per_size2(wind.x, wind.z));
#else
    wf(g, state + H_WIND_UNIT, inverse_length(wind.x * wind.x + wind.z * wind.z));
#endif
}

/* ---- what the strands cannot enter ---- */

static void place_body(vf3_retail *g, uint32_t f) /* 0x0C092540, 0x0C0925EC */
{
    const uint32_t balls = side_at(g, f, H_BALLS, BALLS_SIZE), kind = u8(g, f + F_CHARACTER);
    uint32_t from = u32(g, BODY_BALLS + 4u * kind), capsule = side_at(g, f, H_CAPSULES, CAPSULES_SIZE);
    for (uint32_t ball = balls; u32(g, from); from += 20u, ball += 24u) {
        const num radius = rn(g, from + 16u);
        store(g, ball, place(g, f + u32(g, from), load(g, from + 4u)));
        put(g, ball + 12u, radius);
        put(g, ball + 16u, times(radius, radius));
    }
    const uint32_t list = CAPSULE_LISTS + 16u * kind;
    for (uint32_t i = 1; i <= u16(g, list); ++i, capsule += 64u) {
        const uint32_t shape = CAPSULES + 12u * u16(g, list + 2u * i);
        const uint32_t a = balls + 24u * u16(g, shape), b = balls + 24u * u16(g, shape + 2u);
        const num length = rn(g, shape + 8u), radius = own(g, a + 12u);
        store(g, capsule, have(g, a));
        store(g, capsule + 12u, have(g, b));
        store(g, capsule + 24u, scale(sub(have(g, b), have(g, a)), rn(g, shape + 4u)));
        put(g, capsule + 36u, radius);
        put(g, capsule + 40u, own(g, a + 16u));
        put(g, capsule + 44u, times(length, length));
        put(g, capsule + 48u, times(radius + length, radius + length));
    }
}

static void leave_ball(vec *p, vec ball, num radius, uint32_t *flags) /* 0x0C093A9C */
{
    const vec out = sub(*p, ball);
    const num distance = size_of(out);
    if (radius <= distance) return;
    *p = add(scale(out, ratio(radius, distance)), ball);
    *flags |= TOUCHING;
}

static void leave_capsule(const vf3_retail *g, vec *p, uint32_t capsule, uint32_t *flags) /* 0x0C09382A */
{
    const vec a = have(g, capsule), axis = have(g, capsule + 24u);
    const num radius = own(g, capsule + 36u), along = dot(sub(*p, a), axis);
    const vec foot = add(scale(axis, along), a), out = sub(*p, foot);
    const num square = dot(out, out);
    if (own(g, capsule + 40u) <= square) return;
    if (dot(sub(foot, a), axis) < 0) {
        if (!(own(g, capsule + 40u) < times(along, along))) leave_ball(p, a, radius, flags);
    } else if (own(g, capsule + 44u) <= times(along, along)) {
        if (times(along, along) <= own(g, capsule + 48u)) leave_ball(p, have(g, capsule + 12u), radius, flags);
    } else {
        *p = add(scale(out, times(radius, per_size(out))), foot);
        *flags |= TOUCHING;
    }
}

static void leave_body(const vf3_retail *g, uint32_t state, uint32_t f, uint32_t link, vec *end, vec start,
                       uint32_t *flags) /* 0x0C09363A */
{
    uint32_t touches = u8(g, link + L_TOUCHES);
    *flags &= ~(uint32_t)(TOUCHING | ON_GROUND);
    if (!(u16(g, state + H_PORTRAIT) & 1u)) {
        const num ground = rn(g, state + H_FLOOR);
        if (end->y < ground) { /* lies on it, as far as its length goes */
            const num length = own(g, link + L_LENGTH), down = start.y - ground;
            const num across = nroot(times(length, length) - times(down, down));
            const num x = end->x - start.x, z = end->z - start.z;
            const num per = times(across, per_size2(z, x));
            *end = (vec){ times(x, per) + start.x, ground, times(z, per) + start.z };
            *flags |= ON_GROUND;
            return;
        }
    } else if (touches != 9u && touches) {
        touches = 6;
    }
    for (uint32_t at = TOUCH_LISTS + 32u * touches; s16(g, at) >= 0; at += 4u) {
        const uint32_t which = u16(g, at + 2u);
        if (s16(g, at)) {
            leave_capsule(g, end, side_at(g, f, H_CAPSULES, CAPSULES_SIZE) + which, flags);
        } else {
            const uint32_t ball = side_at(g, f, H_BALLS, BALLS_SIZE) + which;
            leave_ball(end, have(g, ball), own(g, ball + 12u), flags);
        }
    }
}

/* ---- a frame of a strand ---- */

/* Where a root is now; leaves the way it points in the state. */
static vec hold_root(vf3_retail *g, uint32_t state, uint32_t f, uint32_t link, uint32_t side,
                     uint32_t *flags) /* 0x0C09341E */
{
    const uint32_t joint = f + u16(g, link + R_JOINT);
    if (*flags & FROM_TIP) { /* goes on where another strand ended */
        const vec way = add(place(g, joint, have(g, link + R_TOWARD)), have(g, state + H_TIP_WAY));
        store(g, state + H_WAY, unit(sub(way, load(g, joint + 48u))));
        return have(g, state + H_TIP);
    }
    if (u16(g, side) & 4u) { /* two strands for the same place: one shows */
        const uint32_t hide = u16(g, side) & 8u;
        *flags &= ~(uint32_t)HIDDEN;
        if (*flags & ALTERNATES) {
            if (!hide) *flags |= HIDDEN;
        } else {
            const uint32_t next = link + ROOT_SIZE + L_FLAGS;
            if (hide) *flags |= HIDDEN;
            w16(g, next, (u16(g, next) & ~(uint32_t)HIDDEN) | (hide ? HIDDEN : 0u));
        }
    }
    w32(g, state + H_FLOOR, u32(g, state + (u16(g, link + R_JOINT) == HEAD ? H_HEAD_GROUND : H_GROUND)));
    const vec from = place(g, joint, have(g, link + R_FROM));
    store(g, state + H_WAY, sub(place(g, joint, have(g, link + R_TOWARD)), from));
    return from;
}

/* Brings the end to the link's length; returns the way it points. */
static vec keep_length(const vf3_retail *g, uint32_t link, vec *end, vec start) /* 0x0C093768 */
{
    const vec way = sub(*end, start);
    const num per = per_size(way);
    *end = add(scale(way, times(per, own(g, link + L_LENGTH))), start);
    return scale(way, per);
}

static vec catch_wind(const vf3_retail *g, uint32_t state, uint32_t f, uint32_t link, uint32_t kind,
                      uint32_t *wave, uint32_t *weight) /* 0x0C092F1C */
{
    const vec wind = have(g, state + H_TURNED_WIND);
    const num speed = own(g, state + H_WIND_SPEED);
    vec push = { 0, 0, 0 };
    if (!*wave || speed == 0) return push;
    *wave += 4u;
    num lift = times(rn(g, *wave), speed) - rn(g, kind + K_GRAVITY), open;
    const vec end = have(g, link + L_END), start = have(g, link + L_START);
    if (!(u16(g, state + H_PORTRAIT) & 1u)) {
        if (u32(g, f + 0x48u) & 0x04000000u) return push;
        /* the more it lies along the wind, the less it catches */
        const num along = times(times(muladd(wind.z, end.z - start.z, times(end.x - start.x, wind.x)),
                                  own(g, link + L_PER_LENGTH)), own(g, state + H_WIND_UNIT));
        open = ONE - times(along, along);
        open = open > 0 ? nroot(open) : ONE;
    } else {
        const num drop = end.y - start.y;
        const num along = times(times(muladd(drop, lift, ONE), per_size2(lift, ONE)), per_size2(drop, ONE));
        open = nroot(ONE - times(along, along));
        lift = times(lift, open);
    }
    *weight += 4u;
    const num share = rn(g, *weight);
    return (vec){ times(times(share, wind.x), open), times(share, lift), times(times(share, wind.z), open) };
}

static int16_t way_angle(vf3_retail *g, num x, num z) { return (int16_t)nheading(g, z, x); }

/* The angles of a flat piece that does not simply follow its link. */
static void lay(vf3_retail *g, uint32_t state, uint32_t f, uint32_t link, vec end, vec start,
                uint32_t flags) /* 0x0C092C3E */
{
    const vec way = have(g, state + H_WAY), now = sub(end, start);
    if (flags & STIFF) {
        const uint32_t kind = u8(g, f + F_CHARACTER);
        if (kind == LION) {
            const int32_t hangs = way_angle(g, length2(way.z, way.x), way.y);
            int32_t open = hangs - way_angle(g, length2(now.z, now.x), now.y) - 0x400;
            if (open < 0) open = 0;
            if (open > 0x1000) open = 0x1000;
            w16(g, link + L_ROLL, 0);
            w16(g, link + L_YAW, 0);
            w16(g, link + L_PITCH, (uint32_t)(0x8400 - open));
            return;
        }
        const uint32_t turned = (uint32_t)(way_angle(g, way.x, way.z) - way_angle(g, now.x, now.z));
        const uint32_t raised = (uint32_t)(way_angle(g, way.x, way.y) - way_angle(g, now.x, now.y));
        if (kind == SARAH) {
            w16(g, link + L_PITCH, turned + 0x2000u);
            w16(g, link + L_ROLL, 0x2000);
            w16(g, link + L_YAW, raised + 0x4000u);
        } else {
            w16(g, link + L_YAW, turned);
            w16(g, link + L_ROLL, turned);
            w16(g, link + L_PITCH, raised);
        }
    } else if (flags & LAID) {
        const num down = times(own(g, link + L_PER_LENGTH), start.y - end.y);
        if (down > N(0x1.ffffdep-1f)) {
            w16(g, link + L_PITCH, 0xC000);
        } else {
#ifdef VF3_SOFT_FLOAT
            w16(g, link + L_PITCH, (uint32_t)nheading(g, -down, nroot(ONE - times(down, down))));
#else
            w16(g, link + L_PITCH, (uint32_t)(int32_t)(asinf(-down) * 0x1.45f306p+13f));
#endif
            w16(g, link + L_YAW, (uint32_t)-way_angle(g, now.x, now.z));
        }
    }
}

static void swing(vf3_retail *g, uint32_t state, uint32_t f, uint32_t strands) /* 0x0C0927E6 */
{
    const uint32_t side = side_at(g, f, H_SIDES, SIDE_SIZE);
    const int floats = (u32(g, G_PHASE) & 0x04000000u) && u8(g, f + F_CHARACTER) == AOI;
    uint32_t last = 0, last_kind = 0, wave = 0, weight = 0;
    vec start = { 0, 0, 0 };
    for (uint32_t link = side_at(g, f, H_LINKS, LINKS_SIZE), size;; link += size) {
        uint32_t flags = u16(g, link + L_FLAGS);
        const uint32_t kind = KINDS + 24u * u8(g, link + L_KIND);
        if (!(flags & USED)) return;
        size = flags & ROOT ? ROOT_SIZE : LINK_SIZE;
        if (flags & ROOT) {
            if (!strands--) return;
            if (flags & FIXED) continue;
            wave = own(g, state + H_WIND_SPEED) == 0
                       ? 0u : state + H_WAVES + WAVE_SIZE * u8(g, link + R_WAVE);
            weight = WEIGHTS + 32u * u8(g, link + R_WEIGHTS);
            if (flags & KEEP_TIP) {
                store(g, state + H_TIP_WAY, have(g, state + H_WAY));
                store(g, state + H_TIP, start);
                continue;
            }
            start = hold_root(g, state, f, link, side, &flags);
        }
        const vec before = have(g, link + L_END), way = have(g, state + H_WAY);
        vec goal = before;
        /* carried along with what it hangs from */
        const num follow = (flags & TOUCHING) && u8(g, f + F_CHARACTER) == SARAH
                                 ? N(0x1.999998p-1f) : rn(g, kind + K_FOLLOW);
        if (follow != 0) goal = add(goal, scale(sub(start, have(g, link + L_START)), follow));
        goal = add(goal, catch_wind(g, state, f, link, kind, &wave, &weight));
        /* straightens */
        num straighten = rn(g, kind + K_STRAIGHTEN);
        if (straighten != 0) {
            if (u32(g, f + 0x48u) & 0x04000000u) {
                goal = add(goal, scale(way, times(straighten, N(0x1.199998p+0f))));
            } else if ((u16(g, state + H_PORTRAIT) & 1u) || !(flags & ON_GROUND)) {
                straighten = times(straighten, N(0.75f));
                if (!(u16(g, state + H_PORTRAIT) & 1u) && (flags & TOUCHING)) straighten = times(straighten, N(0x1.ccccccp-2f));
                goal = add(goal, scale(way, straighten));
            }
        }
        vec end = goal;
        if (!floats) end = add(end, have(g, link + L_SPEED));
        end.y += rn(g, kind + K_GRAVITY);
        leave_body(g, state, f, link, &end, start, &flags);
        const vec points = keep_length(g, link, &end, start);

        if (!(flags & LAST))
            store(g, state + H_WAY, u16(g, side) & 0x10u ? points : unit(add(way, points)));
        num keep = rn(g, kind + K_KEEP);
        if (flags & TOUCHING) keep = times(keep, N(0x1.4cccccp-1f));
        store(g, link + L_SPEED, scale(sub(end, goal), keep));
        const num pull = last ? 2 * rn(g, last_kind + K_PULL) : 0;
        if (!(flags & ROOT) && pull != 0) /* the link before feels this one */
            store(g, last + L_SPEED, add(have(g, last + L_SPEED), scale(points, pull)));
        lay(g, state, f, link, end, start, flags);
        store(g, link + L_END, end);
        store(g, link + L_START, start);
        w16(g, link + L_FLAGS, flags);
        start = end;
        last = link;
        last_kind = kind;
    }
}

/* The first frame: the links straight down, or the way they point. */
static void hang(vf3_retail *g, uint32_t state, uint32_t f) /* 0x0C093266 */
{
    const uint32_t side = side_at(g, f, H_SIDES, SIDE_SIZE), kind = u8(g, f + F_CHARACTER);
    vec start = { 0, 0, 0 };
    for (uint32_t link = side_at(g, f, H_LINKS, LINKS_SIZE), size;; link += size) {
        uint32_t flags = u16(g, link + L_FLAGS);
        if (!(flags & USED)) return;
        size = flags & ROOT ? ROOT_SIZE : LINK_SIZE;
        if (flags & ROOT) {
            if (flags & FIXED) continue;
            if (flags & KEEP_TIP) {
                store(g, state + H_TIP_WAY, have(g, state + H_WAY));
                store(g, state + H_TIP, start);
                continue;
            }
            start = hold_root(g, state, f, link, side, &flags);
        }
        vec end = start;
        if (kind == 1u || kind == 5u) end = add(start, have(g, state + H_WAY));
        else end.y -= own(g, link + L_LENGTH);
        leave_body(g, state, f, link, &end, start, &flags);
        keep_length(g, link, &end, start);
        store(g, link + L_END, end);
        store(g, link + L_START, start);
        start = end;
    }
}

void hair_step(vf3_retail *g)
{
    const uint32_t state = u32(g, HAIR);
    w16(g, state + 0x30u, u16(g, state + 0x30u) + 1u);
    if (u32(g, G_PAUSE) & 0x80001u) return;
    blow(g, state);
    if ((u32(g, G_MODE) & 0x03000000u) && (u32(g, G_PHASE) & 0xC0000000u)) return;
    for (uint32_t i = 0; i < 2u; ++i) {
        const uint32_t f = u32(g, i ? G_PLAYER_B : G_PLAYER_A);
        const uint32_t side = side_at(g, f, H_SIDES, SIDE_SIZE), unplaced = state + H_UNPLACED + 2u * i;
        if (rests(g, f) && !u16(g, unplaced)) continue;
        place_body(g, f);
        wf(g, state + H_GROUND, ground_height(g, f32(g, f + 0x470u), -f32(g, f + 0x478u)));
        wf(g, state + H_HEAD_GROUND, ground_height(g, f32(g, f + 0x1F0u), -f32(g, f + 0x1F8u)));
        face_wind(g, state, f);
        const uint32_t strands = u16(g, side + (u32(g, G_PHASE) & 0x00030000u ? 4u : 6u));
        w16(g, side + 2u, strands);
        if (u16(g, side) & 4u) { /* hides one of two while nothing was knocked off */
            const uint32_t habits = u16(g, side) | 8u;
            w16(g, side, u32(g, f + 0x2070u) ? habits & ~8u : habits);
        }
        if (u16(g, unplaced)) {
            w16(g, unplaced, 0);
            hang(g, state, f);
        }
        swing(g, state, f, strands);
    }
}

/* ---- drawing ---- */

static void give(hair_piece piece, void *user, uint32_t model, const frame *a)
{
#ifdef VF3_SOFT_FLOAT
    union { float f[16]; uint32_t bits[16]; } m;
    for (unsigned i = 0; i < 16u; ++i) m.bits[i] = vf3_bits(a->m[i]);
    piece(user, model, m.f);
#else
    piece(user, model, a->m);
#endif
}

static frame at_point(vec p)
{
    return (frame){ { ONE, 0, 0, 0, 0, ONE, 0, 0, 0, 0, ONE, 0, p.x, p.y, p.z, ONE } };
}

static frame joint_frame(const vf3_retail *g, uint32_t matrix)
{
    frame a;
    for (uint32_t i = 0; i < 16u; ++i) a.m[i] = rn(g, matrix + 4u * i);
    return a;
}

/* Turns two columns into each other. */
static void turn(frame *a, unsigned from, unsigned to, uint32_t angle)
{
    num s, c;
    nsine_cosine(angle, &s, &c);
    for (unsigned i = 0; i < 4u; ++i) {
        const num x = a->m[4u * from + i], y = a->m[4u * to + i];
        a->m[4u * from + i] = nsum2(x, c, y, s);
        a->m[4u * to + i] = nsum2(y, c, x, -s);
    }
}

static void turn_all(frame *a, uint32_t z, uint32_t y, uint32_t x)
{
    turn(a, 0, 1, z);
    turn(a, 2, 0, y);
    turn(a, 1, 2, x);
}

static void slide(frame *a, vec p)
{
    for (unsigned i = 0; i < 4u; ++i)
        a->m[12u + i] = nsum3(a->m[i], p.x, a->m[4u + i], p.y, a->m[8u + i], p.z, a->m[12u + i]);
}

static void thin(frame *a)
{
    for (unsigned i = 0; i < 4u; ++i) a->m[i] = times(a->m[i], N(0.5f));
}

/* Turns x toward this unit vector by the shortest way (0x0C03CAC0). */
static void point_along(frame *a, vec way)
{
    vec axis = { 0, -way.z, way.y };
    num s = size_of(axis), c = way.x;
    if (s == 0) {
        if (!(c < 0)) return;
        axis = (vec){ 0, 0, ONE };
        c = N(-1.0f);
    } else {
        axis = scale(axis, ratio(ONE, s));
    }
    const num y = axis.y, z = axis.z, rest = ONE - c;
    const num turned[9] = { c, times(z, s), times(-y, s), times(-z, s),
                            times(y, y) + times(ONE - times(y, y), c), times(times(y, z), rest),
                            times(y, s), times(times(y, z), rest), times(z, z) + times(ONE - times(z, z), c) };
    for (unsigned i = 0; i < 3u; ++i)
        for (unsigned j = 0; j < 3u; ++j) a->m[4u * i + j] = turned[3u * i + j];
}

/* Sarah's tied hair has more pieces, which turn with the links of the strands
 * marked for it. */
static void draw_extras(vf3_retail *g, uint32_t f, hair_piece piece, void *user) /* 0x0C094368 */
{
    const uint32_t kept = u32(g, HAIR) + H_KEPT;
    for (uint32_t row = u32(g, 0x0C29BB60u) ? 0x0C0FCA30u : EXTRAS; u16(g, row); row += 24u) {
        uint32_t turned = kept + u16(g, row + 2u);
        vec at = place(g, f + HEAD, load(g, row + 12u));
        for (uint32_t left = u16(g, row); left; --left, turned += 36u) {
            frame a = at_point(at);
            for (uint32_t i = 0; i < 9u; ++i) a.m[i + i / 3u] = own(g, turned + 4u * i);
            at = add(at, scale((vec){ a.m[0], a.m[1], a.m[2] }, N(0x1.0624dcp-4f)));
            give(piece, user, u32(g, row + (left > 1u ? 4u : 8u)), &a);
        }
    }
}

void hair_draw(vf3_retail *g, uint32_t f, hair_piece piece, void *user)
{
    const uint32_t state = u32(g, HAIR), portrait = u16(g, state + H_PORTRAIT) & 1u;
    uint32_t strands = u16(g, side_at(g, f, H_SIDES, SIDE_SIZE) + 2u), kept = state + H_KEPT;
    if (!(u32(g, state) & 1u)) return;
    const fight_float last = fight_float_begin();
    if (u8(g, f + F_COSTUME) == SARAH_2 && !portrait) draw_extras(g, f, piece, user);
    for (uint32_t link = side_at(g, f, H_LINKS, LINKS_SIZE), size;; link += size) {
        const uint32_t flags = u16(g, link + L_FLAGS), model = u16(g, link + L_MODEL);
        const uint32_t roll = u16(g, link + L_ROLL), yaw = u16(g, link + L_YAW), pitch = u16(g, link + L_PITCH);
        size = flags & ROOT ? ROOT_SIZE : LINK_SIZE;
        if (!(flags & USED) || ((flags & ROOT) && !strands--)) break;
        if (flags & HIDDEN) continue;
        if (flags & (FIXED | STIFF)) {
            frame a = joint_frame(g, f + u16(g, link + R_JOINT));
            slide(&a, have(g, link + R_FROM));
            turn_all(&a, pitch, yaw, roll);
            give(piece, user, model, &a);
            continue;
        }
        frame a = at_point(have(g, link + L_START));
        if (flags & LAID) {
            if ((flags & KEPT) && (u32(g, f) & 0x10u)) continue; /* the gourd is in the hand */
            uint32_t x = yaw;
            if (flags & ALTERNATES) x += roll;
            if (flags & ROLLED) x += roll + 0x7000u;
            turn(&a, 2, 0, yaw);
            turn(&a, 0, 1, pitch);
            if (flags & THIN) thin(&a);
            turn(&a, 1, 2, x);
        } else {
            point_along(&a, unit(sub(have(g, link + L_END), have(g, link + L_START))));
            if (flags & THIN) {
                thin(&a);
            } else if (flags & KEPT) {
                for (uint32_t i = 0; i < 9u; ++i) put(g, kept + 4u * i, a.m[i + i / 3u]);
                kept += 36u;
            }
        }
        give(piece, user, model, &a);
    }
    fight_float_end(last);
}

void accessories_draw(vf3_retail *g, uint32_t f, hair_piece piece, void *user)
{
    static const uint16_t joints[5] = { 0, HEAD, 0x440, 0x3C0, 0x2C0 };
    const uint32_t kind = u8(g, f + F_CHARACTER), costume = u8(g, f + F_COSTUME);
    uint32_t row = u32(g, ACCESSORIES + 4u * costume);
    const fight_float last = fight_float_begin();
    for (uint32_t left = u16(g, row); left; --left, row += 24u) {
        if (kind == SHUN && left == 2u && costume == 21u) continue; /* part of his strands */
        if (kind == SHUN && left != 2u) { /* drinks: the gourd in one hand or the other */
            if (!(u32(g, f) & 0x10u)) break;
            const int other = ((u32(g, f + 0x48u) << 15 ^ u32(g, f)) & 0x02000000u) != 0;
            if (other != (u16(g, f + F_MOTION) == 0x697u)) row += 24u;
        }
        if (!(kind == SHUN && left == 1u) && (u32(g, f + 0x2070u) & 7u)) continue; /* knocked off */
        frame a = joint_frame(g, f + joints[u16(g, row + 2u) <= 4u ? u16(g, row + 2u) : 0u]);
        slide(&a, load(g, row + 12u));
        turn_all(&a, u16(g, row + 10u), u16(g, row + 8u), u16(g, row + 6u));
        give(piece, user, u16(g, row + 4u), &a);
    }
    fight_float_end(last);
}
