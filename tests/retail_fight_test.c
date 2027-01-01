/* The readable fight code against the game's own 1ST_READ.BIN.
 *   retail_fight_test ASSETS [PACK FIRST SECOND [FRAMES [SEED]]] */
#include "retail/fighter_core.h"
#include "move_task.h"
#include "retail_shadow.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t get(const uint8_t *ram, uint32_t address, unsigned size)
{
    uint32_t value = 0;
    memcpy(&value, ram + (address & 0x00FFFFFFu), size);
    return value;
}

static uint32_t run_move_task(shadow *s, uint8_t *ram, const sh4_runner *cpu)
{
    uint8_t *small = ram + (cpu->r[4] & 0x00FFFFFFu) + 24;
    vf3_move_env env = {
        .image = ram + 0x10000, .image_size = 0x1F0000,
        .motion = ram + (RIG_MOTHEAD & 0x00FFFFFFu), .motion_size = s->rig->mothead_size,
        .self = ram + (cpu->r[5] & 0x00FFFFFFu), .other = ram + (cpu->r[6] & 0x00FFFFFFu),
        .history_end = small[0], .edge_mask = small[1], .edge_test = small[2],
        .value_locked = small[3],
        .game_flags = get(ram, 0x0C29B868u, 4), .stage_flags = get(ram, 0x0C29BD5Cu, 4),
        .clock = get(ram, 0x0C29BCD8u, 4), .course = (uint16_t)get(ram, 0x0C11E50Eu, 2),
    };
    vf3_move_task(&env, (uint16_t)get(ram, get(ram, 0x0C29BBA4u, 4) + 30u, 2));
    small[0] = env.history_end;
    small[1] = env.edge_mask;
    small[2] = env.edge_test;
    small[3] = env.value_locked;
    return 0;
}

/* The fight code works on the whole memory, as the game does. */
static vf3_retail game(uint8_t *ram)
{
    return (vf3_retail){ .ram = ram };
}

#define CASE(name, call) \
    static uint32_t name(shadow *s, uint8_t *ram, const sh4_runner *cpu) \
    { \
        vf3_retail memory = game(ram), *g = &memory; \
        const uint32_t *r = cpu->r; \
        (void)s; \
        (void)r; \
        const fight_float last = fight_float_begin(); \
        call; \
        fight_float_end(last); \
        return 0; \
    }
CASE(run_install, install_motion(g, r[4], r[5], r[6] & 0xFFFFu))
CASE(run_sample, sample_pose(g, r[4], (int32_t)r[5]))
CASE(run_swap, swap_motion(g, r[4], r[5], r[6] == 1u))
CASE(run_play, play_motion(g, r[4], r[5]))

static const shadow_case cases[] = {
    { "move task", 0x0C076BFAu, run_move_task, 0 },
    { "install motion", 0x0C0AD390u, run_install, 0 },
    { "sample pose", 0x0C09EE18u, run_sample, 0 },
    { "swap motion", 0x0C0AD1AAu, run_swap, 0 },
    { "play motion", 0x0C0AE0ECu, run_play, 0 },
};

int main(int argc, char **argv)
{
    const char *assets = argc > 1 ? argv[1] : "extract/gamedata";
    const char *pack = argc > 4 ? argv[2] : "MTAKIWOL.BIN";
    const unsigned first = argc > 4 ? (unsigned)atoi(argv[3]) : 0u;
    const unsigned second = argc > 4 ? (unsigned)atoi(argv[4]) : 7u;
    const unsigned frames = argc > 5 ? (unsigned)atoi(argv[5]) : 3000u;
    const unsigned seed = argc > 6 ? (unsigned)atoi(argv[6]) : 1u;
    static retail_rig rig;
    shadow s = { 0 };
    if (rig_load(&rig, assets, pack)) return 1;
    if (shadow_open(&s, &rig, cases, sizeof cases / sizeof *cases)) return 1;
    const int stopped = shadow_play(&rig, first, second, frames, seed);
    printf("%s %u-%u, %u frames\n", pack, first, second, rig.frame);
    const unsigned bad = shadow_report(&s);
    shadow_close(&s);
    rig_close(&rig);
    return stopped || bad;
}
