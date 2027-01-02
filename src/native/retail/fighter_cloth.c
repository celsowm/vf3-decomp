#include "fighter_cloth.h"

#include "fighter_core.h"
#include "fighter_pieces.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

enum {
    TASK_A = 0x0C29BBCC, TASK_B = 0x0C29BBE0, /* where each fighter's state is */
    T_ACTIVE = 0x40000000, T_COUNT = 0x10, T_PANELS = 0x14,
    POINTS = 0x0C2B05F4, BACKS = 0x0C2B34D4, POINTS_SIZE = CLOTH_VERTICES * CLOTH_VERTEX_SIZE,
    COSTUMES = 0x0C0F30D4, /* a list of panels and how many, for each costume */
    /* a panel */
    P_COUNT = 0, P_POINTS = 4, P_BACK = 8, P_JOINT = 0x0C, P_LAST = 0x10 /* the joint a frame ago */,
    P_SIDE = 0x50, P_FOLLOW = 0x54, P_COLUMNS = 0x58, P_ROWS = 0x5C, P_WIDE = 0x60, P_LONG = 0x64,
    P_STEP = 0x68, P_LEGS = 0x6C, P_WAYS = 0x74, P_ENDS = 0x8C, P_START = 0xA4, P_LENGTH = 0xA8,
    P_RADIUS = 0xAC, P_MODEL = 0xB0, P_HIDDEN = 0xB4, PANEL_SIZE = 0xB8,
    /* the program's record of a panel */
    R_SHEET = 0, R_MODEL = 4, R_LEGS = 6, R_JOINT = 10, R_START = 12, R_LENGTH = 16,
    R_RADIUS = 20, R_FOLLOW = 36,
    /* the fighter */
    F_FRAMES = 0x3E, F_LYING = 0x48,
    LAID_OUT = 0x00021000,
    LAU = 4, SHUN = 8, TAKA = 12, LION_2 = 21
};

typedef struct { float x, y, z; } vec;
typedef struct { float m[16]; } frame; /* columns */

static vec load(const vf3_retail *g, uint32_t a) { return (vec){ f32(g, a), f32(g, a + 4u), f32(g, a + 8u) }; }
static void store(vf3_retail *g, uint32_t a, vec v)
{
    wf(g, a, v.x);
    wf(g, a + 4u, v.y);
    wf(g, a + 8u, v.z);
}
static vec add(vec a, vec b) { return (vec){ a.x + b.x, a.y + b.y, a.z + b.z }; }
static vec sub(vec a, vec b) { return (vec){ a.x - b.x, a.y - b.y, a.z - b.z }; }
static vec scale(vec a, float k) { return (vec){ a.x * k, a.y * k, a.z * k }; }
static float dot(vec a, vec b) { return (float)((double)a.x * b.x + (double)a.y * b.y + (double)a.z * b.z); }
static float length(vec a) { return sqrtf(dot(a, a)); }
static vec sized(vec a, float size) { return scale(a, inverse_length(dot(a, a)) * size); }
static vec cross(vec a, vec b)
{
    return (vec){ fmaf(a.y, b.z, -(a.z * b.y)), fmaf(a.z, b.x, -(a.x * b.z)), fmaf(a.x, b.y, -(a.y * b.x)) };
}

static frame matrix_at(const vf3_retail *g, uint32_t a)
{
    frame out;
    for (uint32_t i = 0; i < 16u; ++i) out.m[i] = f32(g, a + 4u * i);
    return out;
}

static vec turned(const frame *a, vec v, float w)
{
    float out[3];
    for (unsigned i = 0; i < 3u; ++i)
        out[i] = (float)((double)a->m[i] * v.x + (double)a->m[4u + i] * v.y + (double)a->m[8u + i] * v.z
                         + (double)a->m[12u + i] * w);
    return (vec){ out[0], out[1], out[2] };
}

/* For a matrix that only turns and moves (0x0C03C5B0). */
static frame undone(const frame *a)
{
    frame out = { { 0 } };
    const vec moved = { a->m[12], a->m[13], a->m[14] };
    for (unsigned i = 0; i < 3u; ++i) {
        for (unsigned j = 0; j < 3u; ++j) out.m[4u * j + i] = a->m[4u * i + j];
        out.m[12u + i] = 0.0f - dot(moved, (vec){ a->m[4u * i], a->m[4u * i + 1u], a->m[4u * i + 2u] });
    }
    out.m[15] = 1.0f;
    return out;
}

static frame joined(const frame *a, const frame *b)
{
    frame out;
    for (unsigned column = 0; column < 4u; ++column)
        for (unsigned i = 0; i < 4u; ++i) {
            double sum = 0;
            for (unsigned k = 0; k < 4u; ++k) sum += (double)a->m[4u * k + i] * b->m[4u * column + k];
            out.m[4u * column + i] = (float)sum;
        }
    return out;
}

static uint32_t state_of(const vf3_retail *g, uint32_t f) { return u32(g, u8(g, f + F_SIDE) ? TASK_B : TASK_A); }

/* ---- sewing ---- */

static uint32_t word(const uint8_t *data, size_t size, uint32_t at)
{
    if (size < 4u || at > size - 4u) return 0;
    return data[at] | (uint32_t)data[at + 1u] << 8 | (uint32_t)data[at + 2u] << 16 | (uint32_t)data[at + 3u] << 24;
}

/* The points of a sheet in ROB_xxx.POL. */
static bool find_sheet(const uint8_t *model, size_t size, unsigned costume, uint32_t number,
                       uint32_t *at, uint32_t *count)
{
    vf3_fighter_piece piece;
    if (!vf3_fighter_piece_find(costume, number, &piece) || piece.head) return false;
    const uint32_t slot = word(model, size, word(model, size, 16) + 4u * piece.slot);
    if (!slot || (slot & 1u)) return false;
    const uint32_t block = word(model, size, word(model, size, slot) + 4u);
    *at = word(model, size, block + 4u);
    *count = word(model, size, block + 8u);
    return *at && *count <= CLOTH_VERTICES && *at <= size && *count * CLOTH_VERTEX_SIZE <= size - *at;
}

static bool sew(vf3_retail *g, uint32_t f, uint32_t panel, uint32_t record, uint32_t points, uint32_t room,
                const uint8_t *model, size_t size)
{
    const uint32_t sheet = u32(g, record + R_SHEET), number = u16(g, record + R_MODEL);
    uint32_t at, count;
    w32(g, panel + P_JOINT, f + u16(g, record + R_JOINT));
    memcpy(ram_at(g, panel + P_LAST), ram_at(g, u32(g, panel + P_JOINT)), 64);
    w32(g, panel + P_SIDE, u32(g, sheet + 20u));
    w32(g, panel + P_FOLLOW, u32(g, record + R_FOLLOW));
    for (uint32_t i = 0; i < 4u; ++i) w32(g, panel + P_COLUMNS + 4u * i, u32(g, sheet + 4u * i));
    for (uint32_t i = 0; i < 2u; ++i) w32(g, panel + P_LEGS + 4u * i, f + u16(g, record + R_LEGS + 2u * i));
    w32(g, panel + P_START, u32(g, record + R_START));
    w32(g, panel + P_LENGTH, u32(g, record + R_LENGTH));
    w32(g, panel + P_RADIUS, u32(g, record + R_RADIUS));
    w32(g, panel + P_MODEL, number);
    w32(g, panel + P_HIDDEN, 0);
    if (!find_sheet(model, size, u8(g, f + F_COSTUME), number, &at, &count) || count > room
        || u32(g, panel + P_COLUMNS) * u32(g, panel + P_ROWS) > count)
        return false;
    w32(g, panel + P_COUNT, count);
    w32(g, panel + P_POINTS, points);
    memcpy(ram_at(g, points), model + at, count * CLOTH_VERTEX_SIZE);
    return true;
}

bool cloth_begin(vf3_retail *g, uint32_t f, const uint8_t *model, size_t size)
{
    const uint32_t state = state_of(g, f), row = COSTUMES + 8u * u8(g, f + F_COSTUME);
    const uint32_t start = POINTS_SIZE * u8(g, f + F_SIDE);
    uint32_t used = 0, record = u32(g, row);
    w32(g, state + T_COUNT, 0);
    w32(g, state, T_ACTIVE | 1u);
    if (!record) return true;
    for (uint32_t i = 0; i < u32(g, row + 4u) && i < CLOTH_PANELS; ++i, record += 12u) {
        const uint32_t panel = state + T_PANELS + i * PANEL_SIZE;
        w32(g, panel + P_STEP, u32(g, record));
        if (!sew(g, f, panel, u32(g, record + 4u), POINTS + start + used * CLOTH_VERTEX_SIZE,
                 CLOTH_VERTICES - used, model, size))
            return false;
        w32(g, panel + P_BACK, BACKS + start + used * CLOTH_VERTEX_SIZE);
        used += u32(g, panel + P_COUNT);
        w32(g, state + T_COUNT, i + 1u);
    }
    return true;
}

/* ---- keeping it out of the legs ---- */

typedef struct { vec way, end; float length, radius; } capsule;

/* `inward` is how the first point of a row is treated: the original moves it
 * toward the end of the capsule by what it is inside, and not out of it. */
static void leave(vf3_retail *g, uint32_t point, const capsule *leg, int inward)
{
    const vec at = load(g, point);
    vec from = sub(at, leg->end);
    const float away = length(from);
    if (!(away > 0.0f)) return;
    const float aside = length(cross(from, leg->way));
    if (!(leg->radius > aside)) return;
    const float along = dot(from, leg->way);
    if (0.0f > along) {
        if (!(leg->radius > away)) return;
        if (inward) {
            store(g, point, add(at, sized(from, away - leg->radius)));
            return;
        }
        from = sized(from, leg->radius);
    } else {
        if (!(leg->length > along)) return;
        from = add(from, sized(sub(from, scale(leg->way, along)), leg->radius - aside));
    }
    store(g, point, add(from, leg->end));
}

static void keep_near(vf3_retail *g, uint32_t point, uint32_t beside, float wide)
{
    const vec to = load(g, beside), from = sub(load(g, point), to);
    if (length(from) > 0.0f) store(g, point, add(to, sized(from, wide)));
}

/* A row, from its middle to both sides (0x0C070008). */
static void clear_legs(vf3_retail *g, uint32_t f, uint32_t panel, uint32_t after, uint32_t row,
                       const capsule legs[2])
{
    enum { V = CLOTH_VERTEX_SIZE };
    const uint32_t columns = u32(g, panel + P_COLUMNS);
    const float wide = f32(g, panel + P_WIDE);
    uint32_t half = columns >> 1;
    const int even = !(columns & 1u);
    uint32_t left = after - (even ? half : half + 1u) * V;
    uint32_t right = even ? left - V : left;
    uint32_t left_from = left, right_from = right;
    /* These two are tight at the waist. */
    if (!(row <= 4u && u8(g, f + F_CHARACTER) == LAU) && !(row <= 3u && u8(g, f + F_COSTUME) == SHUN)) {
        leave(g, left, &legs[0], 1);
        leave(g, left, &legs[1], 0);
    }
    if (even)
        for (unsigned i = 0; i < 2u; ++i) leave(g, right, &legs[i], 0);
    for (; half; --half) {
        left -= V;
        right += V;
        for (unsigned i = 0; i < 2u; ++i) leave(g, left, &legs[i], 0);
        keep_near(g, left, left_from, wide);
        for (unsigned i = 0; i < 2u; ++i) leave(g, right, &legs[i], 0);
        keep_near(g, right, right_from, wide);
        left_from -= V;
        right_from += V;
    }
}

/* ---- the sheet's light ---- */

/* Here the original also takes the direction of the shortest of vectors. */
static vec unit(vec a)
{
    const float square = dot(a, a);
    return square > 0.0f ? scale(a, (float)(1.0 / sqrt((double)square))) : a;
}
static vec both(vec a, vec b) { return unit(add(unit(a), unit(b))); }

/* Each point looks the way its neighbours span (0x0C071694).  The first point
 * of the first row keeps the normal of the file. */
static void light_sheet(vf3_retail *g, uint32_t panel)
{
    const uint32_t columns = u32(g, panel + P_COLUMNS), rows = u32(g, panel + P_ROWS);
    const uint32_t line = columns * CLOTH_VERTEX_SIZE;
    for (uint32_t row = 0; row < rows; ++row)
        for (uint32_t column = row ? 0u : 1u; column < columns; ++column) {
            const uint32_t at = u32(g, panel + P_POINTS) + row * line + column * CLOTH_VERTEX_SIZE;
            const int first = !column, last = column + 1u == columns;
            const vec here = load(g, at);
            vec left = { 0 }, right = { 0 }, above = { 0 }, below = { 0 }, normal;
            if (!first) left = sub(load(g, at - CLOTH_VERTEX_SIZE), here);
            if (!last) right = sub(load(g, at + CLOTH_VERTEX_SIZE), here);
            if (row) above = sub(load(g, at - line), here);
            if (row + 1u < rows) below = sub(load(g, at + line), here);
            if (!row)
                normal = last ? unit(cross(below, left)) : both(cross(below, left), cross(right, below));
            else if (row + 1u == rows)
                normal = first ? unit(cross(above, right))
                       : last ? unit(cross(left, above))
                              : both(cross(above, right), cross(left, above));
            else
                normal = first ? both(cross(right, below), cross(above, right))
                       : last ? both(cross(left, above), cross(below, left))
                              : both(cross(below, left), cross(above, right));
            store(g, at + 12u, normal);
        }
}

/* ---- one step ---- */

static void swing(vf3_retail *g, uint32_t f, uint32_t panel) /* 0x0C06F450 */
{
    const uint32_t joint_at = u32(g, panel + P_JOINT), columns = u32(g, panel + P_COLUMNS);
    const uint32_t lying = u32(g, f + F_LYING), character = u8(g, f + F_CHARACTER);
    const float gravity = f32(g, G_GRAVITY), drop = f32(g, panel + P_LONG);
    const frame joint = matrix_at(g, joint_at), into = undone(&joint);
    float follow = f32(g, panel + P_FOLLOW) * 0x1.999998p-4f;
    vec fall = { 0.0f, -(gravity * 8.0f), 0.0f };
    capsule legs[2];

    for (uint32_t i = 0; i < 2u; ++i) {
        const frame leg = matrix_at(g, u32(g, panel + P_LEGS + 4u * i)), here = joined(&into, &leg);
        const vec start = { f32(g, panel + P_START), 0.0f, 0.0f };
        legs[i] = (capsule){ turned(&here, (vec){ 1.0f, 0.0f, 0.0f }, 0.0f), turned(&here, start, 1.0f),
                             f32(g, panel + P_LENGTH), f32(g, panel + P_RADIUS) };
        store(g, panel + P_WAYS + 12u * i, legs[i].way);
        store(g, panel + P_ENDS + 12u * i, legs[i].end);
    }
    if (lying & LAID_OUT) {
        const float aside = gravity * 5.0f;
        fall = (vec){ u8(g, f + F_COSTUME) == LION_2 ? -aside : aside, -gravity, 0.0f };
    } else {
        fall = turned(&into, fall, 0.0f);
    }
    if (u16(g, f + F_FRAMES) >= 2u) {
        const frame last = matrix_at(g, panel + P_LAST), moved = joined(&into, &last);
        uint32_t row = character == SHUN || character == TAKA ? 1u : 2u;
        uint32_t above = u32(g, panel + P_POINTS) + (row - 1u) * columns * CLOTH_VERTEX_SIZE;
        uint32_t point = above + columns * CLOTH_VERTEX_SIZE;
        for (; row < u32(g, panel + P_ROWS); ++row) {
            /* The lower it is, the less the sheet follows the joint. */
            follow += 0x1.47ae14p-6f;
            if (follow > 1.0f) follow = 1.0f;
            for (uint32_t i = 0; i < columns; ++i, above += CLOTH_VERTEX_SIZE, point += CLOTH_VERTEX_SIZE) {
                const vec top = load(g, above);
                vec hang = sub(load(g, point), top);
                hang = 0x1.ad7f28p-24f > length(hang) ? (vec){ drop, 0.0f, 0.0f } : sized(hang, drop);
                const vec here = add(hang, top);
                vec push = add(scale(sub(turned(&moved, here, 1.0f), here), follow), fall);
                push = sub(push, sized(hang, dot(hang, push)));
                store(g, point, add(top, sized(add(hang, push), drop)));
            }
            clear_legs(g, f, panel, point, row, legs);
        }
        light_sheet(g, panel);
        for (uint32_t i = 0; i < u32(g, panel + P_COUNT); ++i) { /* 0x0C072B02 */
            const uint32_t at = u32(g, panel + P_POINTS) + i * CLOTH_VERTEX_SIZE;
            const uint32_t back = u32(g, panel + P_BACK) + i * CLOTH_VERTEX_SIZE;
            const vec normal = load(g, at + 12u);
            store(g, back, load(g, at));
            store(g, back + 12u, (vec){ -normal.x, -normal.y, -normal.z });
        }
    }
    memcpy(ram_at(g, panel + P_LAST), ram_at(g, joint_at), 64);
}

void cloth_step(vf3_retail *g, uint32_t f)
{
    const uint32_t state = state_of(g, f);
    if (u32(g, G_PAUSE) & 0x80001u) return;
    for (uint32_t i = 0; i < u32(g, state + T_COUNT); ++i) swing(g, f, state + T_PANELS + i * PANEL_SIZE);
}

bool cloth_get(const vf3_retail *g, uint32_t f, unsigned index, cloth_panel *panel)
{
    const uint32_t state = state_of(g, f), at = state + T_PANELS + index * PANEL_SIZE;
    if (index >= u32(g, state + T_COUNT)) return false;
    *panel = (cloth_panel){ u32(g, at + P_MODEL), u32(g, at + P_JOINT), u32(g, at + P_POINTS), u32(g, at + P_COUNT) };
    return true;
}
