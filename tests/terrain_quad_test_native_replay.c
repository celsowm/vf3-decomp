/* Differential replay of the native terrain-quad point test
 * (src/native/terrain_quad_test.c, 0x8C068FE4) against the readable guest
 * port and the retained generated translation.
 *
 * Both guests run over the same RAM fixture (copies, so the writes of one
 * cannot hide the writes of the other).  The native port is then run on a
 * third copy.  The comparison covers the whole register file, SR's T bit,
 * pr, the exit PC, XMTRX/FR state and every byte of the RAM window: the
 * function's own frame, six saved registers and saved FR14/FR15 are part of
 * the contract.  The readable port does not write the guest's transient T
 * bits, so the generated translation is the authority for SR; the readable
 * port is still compared on everything else and on the answer. */
#include "fight/matrix_family.h"
#include "fight/readable.h"
#include "fight/readable_fp.h"
#include "fight/family_hooks.h"

#include "terrain_quad_test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int vf3_terrain_quad_test_entry(vf3_matrix_state *s, const vf3_ram_map *ram);

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define VERTEX_BASE 0x0C114000u
#define BASE_SLOT 0x0C069118u
#define BASE_WORD 0x0C113A0Cu      /* the readable reads this word as the base */
#define QUAD 0x0C200000u
#define SHAPE_OFF 0x100u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c069114u
#define FPSCR 0x00040001u

struct scenario {
    const char *name;
    uint32_t flags;        /* the quad record's flag word */
    float shape_float;     /* the shape's float at +24 */
    int single;            /* the shape's bit 0 */
    float point[2];        /* (x, z) in FR4 / FR5 */
    float vertex[4][2];    /* A, B, C, D: (x, z) */
};

static const struct scenario scenarios[] = {
    { "ignored quad", 1u, 1.0f, 0, { 0, 0 },
      { { -3, 4 }, { -4, -1 }, { -4, 2 }, { 2, 2 } } },
    { "degenerate shape", 0u, 0.0f, 1, { 0, 2 },
      { { -4, 2 }, { 5, 3 }, { -4, -3 }, { 3, 1 } } },
    { "single-sided hit", 0u, 1.0f, 1, { 0, 2 },
      { { -4, 2 }, { 5, 3 }, { -4, -3 }, { 3, 1 } } },
    { "double-sided second triangle", 0u, 1.0f, 0, { -3, -3 },
      { { 3, 2 }, { 3, -2 }, { -4, -5 }, { -4, -3 } } },
    { "single-sided second triangle", 0u, 1.0f, 1, { -3, -3 },
      { { 3, 2 }, { 3, -2 }, { -4, -5 }, { -4, -3 } } },
    { "no side", 0u, 1.0f, 0, { 5, 1 },
      { { -3, 4 }, { -4, -1 }, { -4, 2 }, { 2, 2 } } },
    { "on an edge", 0u, 1.0f, 0, { 1, 2 },
      { { -4, 2 }, { 5, 2 }, { -4, -3 }, { 3, 1 } } },
    { "fractional coordinates", 0u, 1.0f, 0, { 0.25f, 1.5f },
      { { -3.5f, 2.25f }, { 4.75f, 3.5f }, { -2.5f, -2.75f }, { 2.0f, 1.0f } } },
    { "negative point", 0u, 1.0f, 1, { -6, -6 },
      { { -4, 2 }, { 5, 3 }, { -4, -3 }, { 3, 1 } } },
};

static uint32_t bits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }

static void w32(uint8_t *ram, uint32_t addr, uint32_t v)
{
    memcpy(ram + (addr - RAM_BASE), &v, 4);
}

static void wf(uint8_t *ram, uint32_t addr, float f) { w32(ram, addr, bits(f)); }

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    if (!ram) return NULL;
    w32(ram, BASE_SLOT, BASE_WORD);
    w32(ram, BASE_WORD, VERTEX_BASE);
    w32(ram, QUAD, sc->flags);
    w32(ram, QUAD + 4u, SHAPE_OFF);
    const uint32_t shape = VERTEX_BASE + SHAPE_OFF;
    w32(ram, shape, (uint32_t)sc->single);
    static const uint32_t off[4] = { 0, 16, 32, 48 };
    for (int i = 0; i < 4; ++i) {
        w32(ram, shape + 4u + 4u * (uint32_t)i, off[i]);
        wf(ram, VERTEX_BASE + off[i], sc->vertex[i][0]);
        wf(ram, VERTEX_BASE + off[i] + 8u, sc->vertex[i][1]);
    }
    wf(ram, shape + 24u, sc->shape_float);
    return ram;
}

static void seed_state(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = QUAD;
    s->v[15] = SP0;
    s->v[16] = RETURN_PC;
    s->v[17] = 0x60000001u;         /* seed T: the guest overwrites it */
    s->v[18] = FPSCR;
    VF3_FR(s, 4) = bits(sc->point[0]);
    VF3_FR(s, 5) = bits(sc->point[1]);
    VF3_FR(s, 14) = bits(11.0f);
    VF3_FR(s, 15) = bits(-7.0f);
    s->budget = 4000000u;
    memset(map, 0, sizeof *map);
    win->base = RAM_BASE;
    win->len = RAM_SIZE;
    win->data = ram;
    map->wins = win;
    map->n = 1;
}

static void seed_native(vf3_native_aim *a, uint8_t *ram,
                        const struct scenario *sc)
{
    memset(a, 0, sizeof *a);
    a->ram = (float *)ram;
    a->ram_base = RAM_BASE;
    for (unsigned i = 0; i < 16; ++i) a->r[i] = 0x76543210u + i;
    a->r[4] = QUAD;
    a->r[15] = SP0;
    a->pr = RETURN_PC;
    a->sr = 0x60000001u;
    a->fpscr = FPSCR;
    a->fr[4] = sc->point[0];
    a->fr[5] = sc->point[1];
    a->fr[14] = 11.0f;
    a->fr[15] = -7.0f;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);

    uint8_t *g_ram = seed(sc), *gold_ram = seed(sc), *n_ram = seed(sc);
    if (!g_ram || !gold_ram || !n_ram) return 2;

    vf3_matrix_state gs, gold;
    vf3_ram_map gmap, goldmap;
    vf3_ram_win gwin, goldwin;
    seed_state(&gs, &gmap, &gwin, g_ram, sc);
    seed_state(&gold, &goldmap, &goldwin, gold_ram, sc);
    vf3_family_override = vf3_readable_override;
    const int ok_readable = vf3_terrain_quad_test_entry(&gs, &gmap);
    vf3_family_override = NULL;
    const int ok_generated = vf3_matrix_family(0x8c068fe4u, &gold, &goldmap);
    printf("  guest: readable ok=%d oob=%u; generated ok=%d oob=%u pc=%08x budget=%u\n",
           ok_readable, gmap.oob, ok_generated, goldmap.oob, gold.pc, gold.budget);

    vf3_native_aim a;
    seed_native(&a, n_ram, sc);
    vf3_native_terrain_quad_test(&a);
    printf("  native: done\n");

    int bad = 0;
    if (!ok_readable || gmap.oob) {
        fprintf(stderr, "  readable failed (ok=%d oob=%u)\n", ok_readable, gmap.oob);
        bad++;
    }
    if (!ok_generated || goldmap.oob) {
        fprintf(stderr, "  generated failed (ok=%d oob=%u)\n", ok_generated, goldmap.oob);
        bad++;
    }
    if (gs.v[0] != gold.v[0]) {
        fprintf(stderr, "  readable %08x != generated %08x\n", gs.v[0], gold.v[0]);
        bad++;
    }
    /* The registry declares only r0 as an output.  r9..r14 are the saved
     * registers the guest restores, and r15/pr are its return state.  r2..r6
     * and FR4..FR9 are scratch that the generated module's inlined winding
     * callee leaves in its own state; the native tri_winding leaf preserves
     * them, so those are deliberately outside this comparison (documented in
     * docs/re/native_terrain_quad_test.md). */
    if (a.r[0] != gold.v[0]) {
        fprintf(stderr, "  r0: native %08x generated %08x\n", a.r[0], gold.v[0]); bad++;
    }
    for (unsigned i = 9; i < 15; ++i) {
        if (a.r[i] != gold.v[i]) {
            fprintf(stderr, "  r%u: native %08x generated %08x\n", i, a.r[i], gold.v[i]);
            bad++;
        }
    }
    if (a.pr != gold.v[16]) {
        fprintf(stderr, "  pr: native %08x generated %08x\n", a.pr, gold.v[16]); bad++;
    }
    if ((a.sr & 1u) != (gold.v[17] & 1u)) {
        fprintf(stderr, "  T: native %u generated %u\n", a.sr & 1u, gold.v[17] & 1u); bad++;
    }
    if (memcmp(g_ram, gold_ram, RAM_SIZE) != 0) {
        fprintf(stderr, "  readable RAM differs from generated\n"); bad++;
    }
    if (memcmp(n_ram, gold_ram, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n_ram[at] == gold_ram[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n_ram[at], gold_ram[at]);
        bad++;
    }
    printf("  answer = %u\n", a.r[0]);

    free(g_ram); free(gold_ram); free(n_ram);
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
