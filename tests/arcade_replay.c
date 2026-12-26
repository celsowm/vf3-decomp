/* arcade_replay.c - src/native/arcade.c against the translated retail
 * routines, run on one captured frame: the ladder (0x8C0C7558) and the
 * opponent's costume and stage (0x8C0C72D4).  The run's screen flow, which is
 * the port's, is checked case by case.
 *
 *   vf3arcade <snapshot> [cases]
 *
 * <snapshot> is an engine snapshot (tools/engine_snapshots.py); it holds game
 * memory and stays outside the repository. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/family_hooks.h"
#include "fight/native_tick.h"
#include "native/arcade.h"

#define GBR      0x0C16B880u
#define GAME     0x0C29BCC4u
#define SEED     (GAME + 0xB0u)
#define LADDER   (GAME + 0x41Fu)
#define BUILDER  0x8C0C7558u
#define SETUP    0x8C0C72D4u
#define MODE     (GAME + 41u)
#define FIGHT    (GAME + 43u)
#define FLAGS    (GAME + 8u)
#define ACTOR1   0x0C29BB94u
#define ACTOR2   0x0C29BB98u
#define IMAGE    0x0C010000u
#define IMAGE_LEN 0x120000u

/* tests/arcade_setup_ref.c: 0x8C0C72D4 translated for this test only, from
 *   python tools/oracle/translate_adapters.py extract/analysis/_empty_caps \
 *     --watch <file holding "pc 0x8c0c72d4"> --out tests/arcade_setup_ref.c \
 *     --function vf3_arcade_setup_ref --reuse-adapter "src/fight/*.c" */
int vf3_arcade_setup_ref(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram);

static int serve_setup(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram,
                       int *handled)
{
    *handled = (entry & 0x1FFFFFFFu) == (SETUP & 0x1FFFFFFFu);
    return *handled ? vf3_arcade_setup_ref(entry, s, ram) : 0;
}

static uint32_t word(const uint8_t *ram, uint32_t address)
{
    uint32_t value;
    memcpy(&value, ram + (address - VF3_NATIVE_RAM_BASE), 4);
    return value;
}

static uint8_t *byte(uint8_t *ram, uint32_t address)
{
    return ram + ((address & 0x00FFFFFFu) | VF3_NATIVE_RAM_BASE) - VF3_NATIVE_RAM_BASE;
}

#define CHECK(x) do { if (!(x)) { printf("flow: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

/* Step until the screen changes or an action comes out; returns the ticks. */
static unsigned until(vf3_arcade_run *run, bool confirm, vf3_arcade_action *action)
{
    const vf3_arcade_screen screen = run->screen;
    unsigned ticks = 0;
    do {
        *action = vf3_arcade_run_step(run, false, false, confirm);
        ++ticks;
    } while (run->screen == screen && *action == VF3_ARCADE_NOTHING && ticks < 100000u);
    return ticks;
}

static int flow(void)
{
    vf3_arcade_run run;
    vf3_arcade_action action;

    vf3_arcade_run_start(&run, 1);
    CHECK(run.screen == VF3_ARCADE_FIGHTING && run.fight == 1);
    CHECK(run.ladder[VF3_ARCADE_FIGHTS - 1] == VF3_ARCADE_DURAL);
    CHECK(vf3_arcade_run_step(&run, false, false, true) == VF3_ARCADE_NOTHING);
    CHECK(run.screen == VF3_ARCADE_FIGHTING);

    /* a win waits, then loads the next opponent */
    CHECK(vf3_arcade_run_step(&run, true, true, true) == VF3_ARCADE_NOTHING);
    CHECK(run.screen == VF3_ARCADE_WON && run.won && run.fight == 1);
    CHECK(until(&run, false, &action) == VF3_ARCADE_WON_TICKS);
    CHECK(action == VF3_ARCADE_LOAD_FIGHT && run.screen == VF3_ARCADE_FIGHTING);
    CHECK(run.fight == 2);

    /* a button cuts the wait short, but not at once */
    vf3_arcade_run_step(&run, true, true, false);
    CHECK(until(&run, true, &action) == VF3_ARCADE_CONFIRM_TICKS);
    CHECK(action == VF3_ARCADE_LOAD_FIGHT && run.fight == 3);

    /* a loss offers the same fight again */
    vf3_arcade_run_step(&run, true, false, false);
    CHECK(run.screen == VF3_ARCADE_CONTINUE && !run.won);
    CHECK(vf3_arcade_continue_count(&run) == VF3_ARCADE_CONTINUE_SECONDS);
    CHECK(until(&run, true, &action) == VF3_ARCADE_CONFIRM_TICKS);
    CHECK(action == VF3_ARCADE_LOAD_FIGHT && run.fight == 3);

    /* unanswered it ends the run, and the game over screen leaves */
    vf3_arcade_run_step(&run, true, false, false);
    for (unsigned i = 0; i < VF3_ARCADE_CONFIRM_TICKS + 1u; ++i)
        vf3_arcade_run_step(&run, false, false, false);
    CHECK(vf3_arcade_continue_count(&run) == VF3_ARCADE_CONTINUE_SECONDS);
    for (unsigned i = 0; i < 60u; ++i)
        vf3_arcade_run_step(&run, false, false, false);
    CHECK(vf3_arcade_continue_count(&run) == VF3_ARCADE_CONTINUE_SECONDS - 1u);
    until(&run, false, &action);
    CHECK(action == VF3_ARCADE_NOTHING && run.screen == VF3_ARCADE_GAME_OVER);
    CHECK(run.ticks == 0);
    CHECK(until(&run, false, &action) == VF3_ARCADE_END_TICKS);
    CHECK(action == VF3_ARCADE_LEAVE && run.screen == VF3_ARCADE_OFF);
    CHECK(vf3_arcade_run_step(&run, true, true, true) == VF3_ARCADE_NOTHING);

    /* the ninth match ends the run, won or lost */
    for (unsigned won = 0; won < 2; ++won) {
        vf3_arcade_run_start(&run, 2);
        for (unsigned fight = 1; fight < VF3_ARCADE_FIGHTS; ++fight) {
            vf3_arcade_run_step(&run, true, true, false);
            CHECK(run.screen == VF3_ARCADE_WON);
            until(&run, false, &action);
            CHECK(action == VF3_ARCADE_LOAD_FIGHT && run.fight == fight + 1u);
        }
        vf3_arcade_run_step(&run, true, won != 0, false);
        CHECK(run.screen == VF3_ARCADE_ENDED && run.won == (won != 0));
        until(&run, false, &action);
        CHECK(action == VF3_ARCADE_LEAVE);
    }
    puts("arcade flow: ok");
    return 0;
}

int main(int argc, char **argv)
{
    uint32_t regs[37], xf[16];
    uint8_t *start, *ram;
    static vf3_native_tick_result result;

    if (argc < 2) {
        fputs("usage: vf3arcade <snapshot> [cases]\n", stderr);
        return 2;
    }
    const unsigned cases = argc > 2 ? (unsigned)strtoul(argv[2], NULL, 0) : 500u;
    if (!vf3_native_load_snapshot(argv[1], 0, regs, &start) ||
        !(ram = malloc(VF3_NATIVE_RAM_LEN))) {
        fprintf(stderr, "cannot read %s\n", argv[1]);
        return 2;
    }
    vf3_native_get_xf(xf);
    uint32_t state = 1u;
    for (unsigned n = 0; n < cases; ++n) {
        state = state * 1664525u + 1013904223u;
        uint32_t seed = state, after;
        uint8_t port[VF3_ARCADE_FIGHTS];

        memcpy(ram, start, VF3_NATIVE_RAM_LEN);
        memcpy(ram + (SEED - VF3_NATIVE_RAM_BASE), &seed, 4);
        vf3_native_set_xf(xf);
        vf3_native_tick_run(ram, regs, BUILDER, GBR, &result);
        if (!result.ok || result.unowned_calls) {
            printf("case %u: the translation failed at %08x\n", n, result.failed_pc);
            return 1;
        }
        vf3_arcade_ladder(&seed, port);
        memcpy(&after, ram + (SEED - VF3_NATIVE_RAM_BASE), 4);
        if (after != seed || memcmp(port, ram + (LADDER - VF3_NATIVE_RAM_BASE), sizeof port)) {
            printf("case %u (seed %08x): seed %08x/%08x\n  retail", n, state, after, seed);
            for (unsigned i = 0; i < VF3_ARCADE_FIGHTS; ++i)
                printf(" %u", ram[LADDER - VF3_NATIVE_RAM_BASE + i]);
            printf("\n  port  ");
            for (unsigned i = 0; i < VF3_ARCADE_FIGHTS; ++i)
                printf(" %u", port[i]);
            printf("\n");
            return 1;
        }
    }
    printf("arcade ladder: %u cases equal to the translated routine\n", cases);

    const uint8_t *image = start + (IMAGE - VF3_NATIVE_RAM_BASE);
    vf3_native_tick_override = serve_setup;
    for (unsigned n = 0; n < cases; ++n) {
        state = state * 1664525u + 1013904223u;
        uint32_t seed = state, after;
        uint8_t ladder[VF3_ARCADE_FIGHTS];
        const unsigned fight = 1u + n % VF3_ARCADE_FIGHTS;
        const uint8_t costume = (uint8_t)(n / VF3_ARCADE_FIGHTS % 26u);

        vf3_arcade_ladder(&seed, ladder);
        memcpy(ram, start, VF3_NATIVE_RAM_LEN);
        *byte(ram, MODE) = 1;
        *byte(ram, FIGHT) = (uint8_t)fight;
        *byte(ram, FLAGS) &= (uint8_t)~4u;
        *byte(ram, word(ram, ACTOR1) + 96u) = costume;
        memcpy(byte(ram, LADDER), ladder, sizeof ladder);
        memcpy(byte(ram, SEED), &seed, 4);
        vf3_native_set_xf(xf);
        vf3_native_tick_run(ram, regs, SETUP, GBR, &result);
        if (!result.ok || result.unowned_calls) {
            printf("case %u: the translation failed at %08x\n", n, result.failed_pc);
            return 1;
        }
        const uint8_t kind = ladder[fight - 1u];
        const uint8_t stage = kind == VF3_ARCADE_DURAL ?
            vf3_arcade_dural_stage(image, IMAGE_LEN, costume, &seed) : vf3_arcade_stage(kind);
        const uint32_t cpu = word(ram, ACTOR2);
        memcpy(&after, byte(ram, SEED), 4);
        if (result.regs[0] != stage || *byte(ram, cpu + 97u) != kind ||
            *byte(ram, cpu + 96u) != vf3_arcade_costume(costume, kind) || after != seed) {
            printf("case %u (fight %u, costume %u): retail stage %u kind %u costume %u seed %08x\n"
                   "  port stage %u kind %u costume %u seed %08x\n",
                   n, fight, costume, result.regs[0], *byte(ram, cpu + 97u),
                   *byte(ram, cpu + 96u), after, stage, kind,
                   vf3_arcade_costume(costume, kind), seed);
            return 1;
        }
    }
    printf("arcade opponent setup: %u cases equal to the translated routine\n", cases);
    free(ram);
    free(start);
    return flow();
}
