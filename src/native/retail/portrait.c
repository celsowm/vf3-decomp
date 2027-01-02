#include "portrait.h"

#include "fighter_core.h"
#include "fighter_hair.h"
#include "fighter_pieces.h"

#include <math.h>
#include <stdlib.h>

enum {
    PROGRAM = 0x0C010000, RECORD_A = 0x0C1FEFE4, RECORD_B = 0x0C20138C,
    HAIR_TASK = 0x0C29BBF4, HAIR_BLOCK = 0x0C300000, VIEW_BLOCK = 0x0C310000, /* free memory */
    PLACES = 0x0C10FFB0, PLACE_SIZE = 20, /* x, y, z, then the turns about x, z and y */
    SUITS = 13, HEAD_JOINT = 0x1C0, SEED = 0x0C29BD74,
    FIRST_PUSH = 0x7000, DRAG = 7, LIGHT_STEP = 0x100,
    AKIRA_2 = 13, JACKY = 1, KAGE = 3, WOLF = 7, AOI = 11,
    FACE = 2, TAKEN_FACE = 8, REST = 3, REST_OF_AOI = 17
};

typedef struct {
    bool taken;
    int16_t push, spin, tilt;
    uint16_t light;
    uint8_t blink; /* place in the list of eyelids */
    uint8_t wait;  /* frames to the next blink */
    uint8_t face;
} head;

struct vf3_portraits {
    vf3_retail g;
    head heads[2];
};

static uint32_t record(unsigned side) { return side ? RECORD_B : RECORD_A; }

vf3_portraits *vf3_portraits_create(const void *program, size_t size)
{
    vf3_portraits *p = program && size && size < RECORD_A - PROGRAM ? calloc(1, sizeof *p) : NULL;
    if (!p) return NULL;
    vf3_retail *g = &p->g;
    g->ram = calloc(1, VF3_RAM_SIZE);
    if (!g->ram) {
        free(p);
        return NULL;
    }
    memcpy(ram_at(g, PROGRAM), program, size);
    w32(g, G_PLAYER_A, RECORD_A);
    w32(g, G_PLAYER_B, RECORD_B);
    w32(g, HAIR_TASK, HAIR_BLOCK);
    w32(g, G_VIEW, VIEW_BLOCK);
    w32(g, SEED, 1);
    for (unsigned side = 0; side < 2u; ++side) {
        w32(g, record(side), 1);
        w8(g, record(side) + F_SIDE, side);
        vf3_portraits_show(p, side, side * SUITS);
    }
    return p;
}

void vf3_portraits_destroy(vf3_portraits *portraits)
{
    if (!portraits) return;
    free(portraits->g.ram);
    free(portraits);
}

static void multiply(const float a[16], const float b[16], float out[16])
{
    for (unsigned column = 0; column < 4u; ++column)
        for (unsigned row = 0; row < 4u; ++row) {
            out[4u * column + row] = 0.0f;
            for (unsigned k = 0; k < 4u; ++k) out[4u * column + row] += a[4u * k + row] * b[4u * column + k];
        }
}

/* The joint that the hair hangs from is the head itself. */
static void place_head(vf3_portraits *p, unsigned side)
{
    vf3_retail *g = &p->g;
    const head *h = &p->heads[side];
    const uint32_t f = record(side);
    const uint32_t place = PLACES + PLACE_SIZE * (u8(g, f + F_CHARACTER) + side * SUITS);
    const int mirror = side ? -1 : 1; /* the two heads turn in opposite ways */
    const uint32_t rx = u16(g, place + 12u);
    const uint32_t rz = u16(g, place + 14u) - (uint32_t)(mirror * h->spin);
    const uint32_t ry = (uint32_t)(mirror * (s16(g, place + 16u) - h->tilt));
    const float sx = turn_sin(rx), cx = turn_cos(rx), sy = turn_sin(ry), cy = turn_cos(ry);
    const float sz = turn_sin(rz), cz = turn_cos(rz);
    const float x[16] = { 1, 0, 0, 0, 0, cx, sx, 0, 0, -sx, cx, 0,
                          f32(g, place), f32(g, place + 4u), f32(g, place + 8u), 1 };
    const float y[16] = { cy, 0, -sy, 0, 0, 1, 0, 0, sy, 0, cy, 0, 0, 0, 0, 1 };
    const float z[16] = { cz, sz, 0, 0, -sz, cz, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    float tilted[16], out[16];
    multiply(x, y, tilted);
    multiply(tilted, z, out);
    for (uint32_t i = 0; i < 16u; ++i) wf(g, f + HEAD_JOINT + 4u * i, out[i]);
}

void vf3_portraits_show(vf3_portraits *portraits, unsigned side, unsigned costume)
{
    vf3_retail *g = &portraits->g;
    head *h = &portraits->heads[side];
    const fight_float last = fight_float_begin();
    h->push = FIRST_PUSH;
    h->spin = h->tilt = 0;
    h->light = 0;
    h->taken = false;
    h->face = FACE;
    w8(g, record(side) + F_COSTUME, costume);
    w8(g, record(side) + F_CHARACTER, costume % SUITS);
    place_head(portraits, side);
    hair_begin(g, record(side), 1);
    fight_float_end(last);
}

void vf3_portraits_take(vf3_portraits *portraits, unsigned side, bool taken)
{
    portraits->heads[side].taken = taken;
}

static uint32_t dice(vf3_retail *g) /* 0x0C0C9CE6 */
{
    w32(g, SEED, u32(g, SEED) * 0x5D588B65u + 1u);
    return u32(g, SEED) >> 16 & 0x7FFFu;
}

/* 0x0C0C4DAC while choosing and 0x0C0C4D14 once the fighter is taken: a blink
 * that has begun ends, and then the face changes. */
static void blink(vf3_portraits *p, unsigned side)
{
    static const uint8_t eyelids[] = { FACE, 4, 5, 6, 7, 7, 6, 5, 4, 4 };
    head *h = &p->heads[side];
    const uint32_t costume = u8(&p->g, record(side) + F_COSTUME), kind = costume % SUITS;
    h->face = FACE;
    if (h->taken || !h->wait) {
        if (h->blink < sizeof eyelids) {
            h->face = eyelids[h->blink++];
            if (costume == AKIRA_2 && h->face == 7u) h->face = 6;
            return;
        }
        if (h->taken) { /* two of them hide it */
            h->face = kind == KAGE || kind == WOLF ? FACE : TAKEN_FACE;
            return;
        }
        h->blink = 0;
        const uint32_t next = dice(&p->g) & 0x7Fu;
        h->wait = (uint8_t)(next < 0x21u ? next + 0x20u : next);
    }
    --h->wait;
}

void vf3_portraits_step(vf3_portraits *portraits)
{
    vf3_retail *g = &portraits->g;
    const fight_float last = fight_float_begin();
    for (unsigned side = 0; side < 2u; ++side) {
        head *h = &portraits->heads[side];
        const uint32_t place = PLACES + PLACE_SIZE * (u8(g, record(side) + F_CHARACTER) + side * SUITS);
        h->push = (int16_t)(h->push - DRAG);
        h->spin = (int16_t)(h->spin + (h->push >> 12));
        if (u16(g, place + 16u)) ++h->tilt;
        if (!h->taken) h->light += LIGHT_STEP;
        blink(portraits, side);
        place_head(portraits, side);
    }
    hair_step(g);
    fight_float_end(last);
}

typedef struct { vf3_portrait_view *view; unsigned costume; } taker;

static void take_piece(void *user, uint32_t model, const float matrix[16])
{
    taker *t = user;
    vf3_fighter_piece piece;
    if (t->view->count == VF3_PORTRAIT_PIECES || !vf3_fighter_piece_find(t->costume, model, &piece)
        || !piece.head)
        return;
    vf3_portrait_piece *to = &t->view->pieces[t->view->count++];
    to->slot = piece.slot;
    memcpy(to->matrix, matrix, sizeof to->matrix);
}

void vf3_portraits_view(vf3_portraits *portraits, unsigned side, vf3_portrait_view *view)
{
    vf3_retail *g = &portraits->g;
    const head *h = &portraits->heads[side];
    const uint32_t f = record(side), kind = u8(g, f + F_CHARACTER);
    /* 0x0C0955B0: 45 degrees up, and around from where 0x0C1101B8 says. */
    const uint32_t around = side ? 0xD000u + h->light : 0x2000u - h->light;
    const float level = turn_cos(0x2000u);
    const fight_float last = fight_float_begin();
    taker t = { view, u8(g, f + F_COSTUME) };
    for (uint32_t i = 0; i < 16u; ++i) view->matrix[i] = f32(g, f + HEAD_JOINT + 4u * i);
    view->light[0] = -level * turn_sin(around);
    view->light[1] = turn_sin(0x2000u);
    view->light[2] = level * turn_cos(around);
    view->face = h->face;
    view->rest = kind == AOI ? REST_OF_AOI : REST;
    view->count = 0;
    if (kind != JACKY) accessories_draw(g, f, take_piece, &t);
    hair_draw(g, f, take_piece, &t);
    fight_float_end(last);
}
