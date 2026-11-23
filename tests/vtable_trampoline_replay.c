/* Differential replay of the vtable trampoline (0x8C035CBA) against the
 * retained generated translation.  This is the regression test for the
 * disagreement recorded in docs/re/matrix_op_dispatch.md: the readable port
 * used to read the global 0x8C0EA314 directly instead of the pool slot at
 * 0x0C035D60, and never restored r14 before the tail jump.
 *
 * The fixture deliberately relocates the pointer word away from the image's
 * value, so a hard-coded global reads a different object, and seeds r14 with
 * a value whose restore is observable. */
#include "fight/matrix_family.h"
#include "fight/readable.h"
#include "fight/family_hooks.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int vf3_vtable_trampoline_entry(vf3_matrix_state *s, const vf3_ram_map *ram);

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define POOL 0x0C035D60u
#define POINT_WORD 0x0C200000u
#define OBJECT 0x0C200100u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c035cceu

struct scenario {
    const char *name;
    uint32_t object;              /* 0 = the null arm */
    uint32_t target;              /* the value at object + 0x44 */
    uint32_t point_word;          /* the address the pool names */
};

static const struct scenario scenarios[] = {
    { "null object", 0u, 0u, POINT_WORD },
    { "matrix_identity tail", OBJECT, 0x0c03ccb0u, POINT_WORD },
    { "matrix_identity tail, second object", OBJECT + 0x80u, 0x0c03ccb0u, POINT_WORD },
    { "relocated pointer word", OBJECT, 0x0c03ccb0u, POINT_WORD + 0x40u },
    { "zero target", OBJECT, 0u, POINT_WORD },
};

static void w32(uint8_t *ram, uint32_t addr, uint32_t v)
{
    memcpy(ram + (addr - RAM_BASE), &v, 4);
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    if (!ram) return NULL;
    w32(ram, POOL, sc->point_word);
    w32(ram, sc->point_word, sc->object);
    if (sc->object) {
        w32(ram, sc->object + 0x44u, sc->target);
        w32(ram, sc->object, 0x5a5a5a5au);
    }
    w32(ram, SP0 - 4u, 0xdeadbeefu);         /* overwritten by the prologue */
    return ram;
}

static void seed_state(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = 0x0c200400u;                    /* an unused argument */
    s->v[14] = 0x11223344u;
    s->v[15] = SP0;
    s->v[16] = RETURN_PC;
    s->v[17] = 0x60000001u;
    s->v[18] = 0x00040001u;
    s->budget = 4000000u;
    memset(map, 0, sizeof *map);
    win->base = RAM_BASE;
    win->len = RAM_SIZE;
    win->data = ram;
    map->wins = win;
    map->n = 1;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    uint8_t *g_ram = seed(sc), *gold_ram = seed(sc);
    if (!g_ram || !gold_ram) return 2;
    vf3_matrix_state gs, gold;
    vf3_ram_map gmap, goldmap;
    vf3_ram_win gwin, goldwin;
    seed_state(&gs, &gmap, &gwin, g_ram);
    seed_state(&gold, &goldmap, &goldwin, gold_ram);

    vf3_family_override = vf3_readable_override;
    const int ok_readable = vf3_vtable_trampoline_entry(&gs, &gmap);
    vf3_family_override = NULL;
    const int ok_generated = vf3_matrix_family(0x8c035cbau, &gold, &goldmap);

    int bad = 0;
    if (!ok_readable || gmap.oob || !ok_generated || goldmap.oob) {
        fprintf(stderr, "  run failed: readable %d/%u generated %d/%u\n",
                ok_readable, gmap.oob, ok_generated, goldmap.oob);
        bad++;
    }
    /* r0 and r3 are set by the trampoline; r14 and pr are its return state.
     * The other registers are untouched by the body itself. */
    const int regs[] = { 0, 1, 3, 14, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int n = regs[i];
        if (gs.v[n] != gold.v[n]) {
            fprintf(stderr, "  r%d: readable %08x generated %08x\n",
                    n, gs.v[n], gold.v[n]); bad++;
        }
    }
    if (gs.pc != gold.pc) {
        fprintf(stderr, "  pc: readable %08x generated %08x\n", gs.pc, gold.pc);
        bad++;
    }
    if (memcmp(g_ram, gold_ram, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && g_ram[at] == gold_ram[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: readable %02x generated %02x\n",
                at, g_ram[at], gold_ram[at]);
        bad++;
    }
    printf("  pc = %08x, r0 = %u\n", gold.pc, gold.v[0]);
    free(g_ram); free(gold_ram);
    return bad ? 1 : 0;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    int bad = 0;
    for (size_t i = 0; i < sizeof scenarios / sizeof scenarios[0]; ++i)
        bad += compare_one(&scenarios[i]);
    printf("%s: %d/%d cases\n", bad ? "FAIL" : "PASS",
           (int)(sizeof scenarios / sizeof scenarios[0]) - bad,
           (int)(sizeof scenarios / sizeof scenarios[0]));
    return bad ? 1 : 0;
}
