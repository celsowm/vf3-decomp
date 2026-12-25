/* native_port_engine_moves.c - see native_port_engine_moves.h. */
#include "native_port_engine_moves.h"

#include <string.h>

#include "native/move_task.h"

#define PAIR_STEP   0x0C076B92u
#define GAME_WORD   0x0C29B864u /* bits 0x0C00: both pads are read */
#define GAME_FLAGS  0x0C29B868u
#define PADS        0x0C29B99Du /* one byte a player */
#define MOTIONS     0x0C29B9F4u /* where MOTHEAD.BIN was loaded */
#define VIEW        0x0C29BBA4u
#define PAIR_BLOCK  0x0C29BB84u /* +16 the fighters, +40 their control words */
#define CLOCK       0x0C29BCD8u
#define STAGE_FLAGS 0x0C29BD5Cu
#define COURSE      0x0C11E50Eu
#define WALL_HELPER 0x0C06E8A2u
#define IMAGE       0x0C010000u
#define IMAGE_SIZE  0x120000u /* 1ST_READ.BIN */
#define CONTEXT     28u /* the task's record the interpreter shares */

static unsigned steps, requests;
static uint32_t context_seen;

uint32_t vf3_port_engine_move_context(void) { return context_seen; }

unsigned vf3_port_engine_move_steps(void) { return steps; }
unsigned vf3_port_engine_move_requests(void) { return requests; }

/* The engine maps the whole of main RAM in one window. */
static uint8_t *host(const vf3_ram_map *ram, uint32_t address)
{
    return ram->wins[0].data + ((address & 0x1FFFFFFFu) - ram->wins[0].base);
}

static int inside(const vf3_ram_map *ram, uint32_t address, uint32_t bytes)
{
    const uint32_t at = (address & 0x1FFFFFFFu) - ram->wins[0].base;
    return at < ram->wins[0].len && bytes <= ram->wins[0].len - at;
}

static uint32_t word(const vf3_ram_map *ram, uint32_t address)
{
    uint32_t value;
    memcpy(&value, host(ram, address), sizeof value);
    return value;
}

static uint16_t half(const vf3_ram_map *ram, uint32_t address)
{
    uint16_t value;
    memcpy(&value, host(ram, address), sizeof value);
    return value;
}

typedef struct {
    const vf3_matrix_state *caller;
    const vf3_ram_map *ram;
    uint32_t fighter; /* whose turn it is */
    int failed;
} wall_query;

/* 0x8C06E8A2 is still the translation: it runs on a copy of the registers,
 * with its arguments and answers in the unused stack below the caller.  It
 * takes the fighter, three places for other answers, and on the stack the
 * place for the angle. */
static uint32_t wall_angle(void *user, const uint8_t *self)
{
    wall_query *query = user;
    vf3_matrix_state state = *query->caller;
    const uint32_t frame = state.v[15] - 64u;
    const uint32_t angle_at = frame + 16u;
    uint32_t angle;

    (void)self;
    state.v[4] = query->fighter;
    state.v[5] = frame + 4u;
    state.v[6] = frame + 8u;
    state.v[7] = frame + 12u;
    state.v[15] = frame;
    memcpy(host(query->ram, frame), &angle_at, sizeof angle_at);
    if (!vf3_matrix_family(WALL_HELPER, &state, query->ram))
        query->failed = 1;
    memcpy(&angle, host(query->ram, angle_at), sizeof angle);
    return angle;
}

int vf3_port_engine_moves_watch(uint32_t entry, vf3_matrix_state *s,
                                const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    (void)handled;
    if (entry == PAIR_STEP)
        context_seen = s->v[4];
    return 0;
}

int vf3_port_engine_moves_hook(uint32_t entry, vf3_matrix_state *s,
                               const vf3_ram_map *ram, int *handled)
{
    static uint8_t before[2][VF3_MOVE_ACTOR_SIZE], context_before[CONTEXT];

    if (entry != PAIR_STEP)
        return 0;

    const uint32_t context = s->v[4];
    context_seen = context;
    const uint32_t fighter[2] = { word(ram, PAIR_BLOCK + 16u), word(ram, PAIR_BLOCK + 20u) };
    const uint32_t control[2] = { word(ram, PAIR_BLOCK + 40u), word(ram, PAIR_BLOCK + 44u) };
    const uint32_t motions = word(ram, MOTIONS), view = word(ram, VIEW);
    /* Anything unexpected leaves the call to the translation, untouched. */
    if (!inside(ram, context, CONTEXT) || !inside(ram, motions, 4u) || !inside(ram, view, 32u))
        return 0;
    for (unsigned side = 0; side < 2u; ++side)
        if (!inside(ram, fighter[side], VF3_MOVE_ACTOR_SIZE) || !inside(ram, control[side], 4u))
            return 0;

    uint8_t *shared = host(ram, context);
    memcpy(context_before, shared, CONTEXT);
    for (unsigned side = 0; side < 2u; ++side)
        memcpy(before[side], host(ram, fighter[side]), VF3_MOVE_ACTOR_SIZE);

    wall_query wall = { s, ram, 0, 0 };
    vf3_move_env env = {
        .image = host(ram, IMAGE),
        .image_size = IMAGE_SIZE,
        .motion = host(ram, motions),
        /* the game has no bound of its own: the end of RAM is the limit */
        .motion_size = ram->wins[0].len - ((motions & 0x1FFFFFFFu) - ram->wins[0].base),
        /* one record for both fighters, so these carry from one to the other */
        .history_end = shared[24],
        .edge_mask = shared[25],
        .edge_test = shared[26],
        .value_locked = shared[27],
        .wall_angle = wall_angle,
        .user = &wall,
    };
    unsigned changed = 0;

    for (unsigned side = 0; side < 2u; ++side) {
        uint8_t *const self = host(ram, fighter[side]);
        if ((word(ram, GAME_WORD) & 0x0C00u) || (word(ram, control[side]) & 2u))
            self[VF3_MOVE_PAD] = *host(ram, PADS + side);

        uint32_t request, request_after;
        memcpy(&request, self + VF3_MOVE_REQUEST, sizeof request);
        env.self = self;
        env.other = host(ram, fighter[side ^ 1u]);
        env.game_flags = word(ram, GAME_FLAGS);
        env.stage_flags = word(ram, STAGE_FLAGS);
        env.clock = word(ram, CLOCK);
        env.course = half(ram, COURSE);
        wall.fighter = fighter[side];
        vf3_move_task(&env, half(ram, view + 30u));
        memcpy(&request_after, self + VF3_MOVE_REQUEST, sizeof request_after);
        changed += request != request_after;
    }
    shared[24] = env.history_end;
    shared[25] = env.edge_mask;
    shared[26] = env.edge_test;
    shared[27] = env.value_locked;

    if (env.errors || wall.failed) { /* the translation does the whole step */
        memcpy(shared, context_before, CONTEXT);
        for (unsigned side = 0; side < 2u; ++side)
            memcpy(host(ram, fighter[side]), before[side], VF3_MOVE_ACTOR_SIZE);
        return 0;
    }
    ++steps;
    requests += changed;
    *handled = 1;
    s->pc = s->v[16];
    return 1;
}
