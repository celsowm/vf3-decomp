/* Differential replay of the two-global clear helper 0x0c035bc6
 * (src/fight/scene_clear.c) against the retained generated translation
 * (vf3_matrix_adapter, the matrix_adapters copy).
 *
 * The leaf reads pool[0x0c035d64]'s global; if it is null it returns without
 * touching anything; otherwise it drives two helpers (the /+20 function
 * pointer of the object behind pool[0x0c035d60], then pool[0x0c035d74]) and
 * clears the two globals, then restores pr.  The two helpers go through
 * vf3_matrix_family, so they are stubbed with vf3_family_override and the
 * test compares the whole register file, SR, pc, failed/lost PC, the OOB
 * counter and every RAM byte, and also asserts which helpers ran and that the
 * globals are cleared only on the non-null path.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/family_hooks.h"
#include "fight/matrix_family.h"
#include "fight/native_tick.h"

int vf3_scene_clear_c(vf3_matrix_state *, const vf3_ram_map *);

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

#define ENTRY    0x0c035bc6u
#define P_G1     0x0c035d64u     /* pool slot: address of the first global  */
#define P_G2     0x0c035d60u     /* pool slot: address of the second global */
#define P_H2     0x0c035d74u     /* pool slot: second helper's target       */
#define P_A4     0x0c035d68u     /* pool slot: r4 for the second helper      */

static uint32_t g1_val, g2_obj;
static uint32_t h1_target, h2_target, a4_val;
static int helper_calls;

static int stub_helper(uint32_t entry, vf3_matrix_state *s,
                       const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    switch (entry & 0x1fffffffu) {
    case 0x0c0371e6u: s->pc = 0x0c035bdau; break;  /* the first jsr's return */
    case 0x0c035a4eu: s->pc = 0x0c035be2u; break;  /* the second jsr's return */
    default: return 0;
    }
    ++helper_calls;
    *handled = 1;
    return 1;
}

static void seed_ram(uint8_t *ram, uint32_t base)
{
    uint32_t g1 = 0x0c2f0100u, g2 = 0x0c2f0200u;
    memcpy(ram + (P_G1 - base), &g1, 4);
    memcpy(ram + (P_G2 - base), &g2, 4);
    memcpy(ram + (P_H2 - base), &h2_target, 4);
    memcpy(ram + (P_A4 - base), &a4_val, 4);
    memcpy(ram + (g1 - base), &g1_val, 4);
    memcpy(ram + (g2 - base), &g2_obj, 4);
    /* non-zero bytes just past each global: a word write leaves them, a
     * doubleword write clears them - tells the write widths apart. */
    memset(ram + (g1 + 4u - base), 0xAB, 4);
    memset(ram + (g2 + 4u - base), 0xAB, 4);
    if (g2_obj != 0) {
        uint32_t t = h1_target;
        memcpy(ram + (g2_obj + 20u - base), &t, 4);
    }
}

static int run_differential(uint32_t g1v, uint32_t g2o, uint32_t h1,
                            uint32_t h2, uint32_t a4, uint32_t pr,
                            uint32_t sr)
{
    vf3_matrix_state readable, generated;
    uint8_t *ram_r = malloc(VF3_NATIVE_RAM_LEN);
    uint8_t *ram_g = malloc(VF3_NATIVE_RAM_LEN);
    if (!ram_r || !ram_g) { free(ram_r); free(ram_g); return 2; }

    g1_val = g1v; g2_obj = g2o; h1_target = h1; h2_target = h2; a4_val = a4;

    memset(&readable, 0, sizeof readable);
    memset(&generated, 0, sizeof generated);
    memset(ram_r, 0, VF3_NATIVE_RAM_LEN);
    memset(ram_g, 0, VF3_NATIVE_RAM_LEN);
    seed_ram(ram_r, VF3_NATIVE_RAM_BASE);
    seed_ram(ram_g, VF3_NATIVE_RAM_BASE);

    readable.budget = generated.budget = 4000000u;
    readable.v[15] = generated.v[15] = 0x0c1f0000u;
    readable.v[16] = generated.v[16] = pr;
    readable.v[17] = generated.v[17] = sr;
    readable.gbr = generated.gbr = 0x0c16b880u;
    readable.gbr_known = generated.gbr_known = 1;

    vf3_ram_win wr = {.data = ram_r, .base = VF3_NATIVE_RAM_BASE,
                      .len = VF3_NATIVE_RAM_LEN};
    vf3_ram_win wg = {.data = ram_g, .base = VF3_NATIVE_RAM_BASE,
                      .len = VF3_NATIVE_RAM_LEN};
    vf3_ram_map map_r = {.wins = &wr, .n = 1};
    vf3_ram_map map_g = {.wins = &wg, .n = 1};

    vf3_family_hook_fn old = vf3_family_override;
    helper_calls = 0;
    vf3_family_override = stub_helper;

    const int gen_ok = vf3_matrix_adapter(ENTRY, &generated, &map_g);
    const int rd_ok = vf3_scene_clear_c(&readable, &map_r);

    vf3_family_override = old;

    int failed = !gen_ok || !rd_ok || map_r.oob != map_g.oob ||
                 readable.pc != generated.pc ||
                 readable.failed_pc != generated.failed_pc ||
                 readable.lost_pc != generated.lost_pc;
    if (failed)
        fprintf(stderr, "ok read/gen=%d/%d pc %08x/%08x oob %u/%u\n",
                rd_ok, gen_ok, readable.pc, generated.pc, map_r.oob, map_g.oob);
    for (unsigned i = 0; i < 37; ++i)
        if (readable.v[i] != generated.v[i]) {
            fprintf(stderr, "register %u: readable %08x generated %08x\n",
                    i, readable.v[i], generated.v[i]);
            failed = 1;
        }
    if (memcmp(ram_r, ram_g, VF3_NATIVE_RAM_LEN)) {
        unsigned n = 0; const uint8_t *a = ram_r, *b = ram_g;
        for (unsigned i = 0; i < VF3_NATIVE_RAM_LEN; ++i)
            if (a[i] != b[i]) { if (n < 3)
                fprintf(stderr, "RAM differs at %08x: %02x %02x\n",
                        VF3_NATIVE_RAM_BASE + i, a[i], b[i]); ++n; }
        fprintf(stderr, "RAM differs in %u bytes\n", n);
        failed = 1;
    }
    /* Independent check against the fixture: on the non-null path both globals
     * must end up zero (the body clears them; the null path leaves them). */
    {
        uint32_t g1 = 0x0c2f0100u, g2 = 0x0c2f0200u, v1, v2;
        memcpy(&v1, ram_r + (g1 - VF3_NATIVE_RAM_BASE), 4);
        memcpy(&v2, ram_r + (g2 - VF3_NATIVE_RAM_BASE), 4);
        if (g1_val != 0 && (v1 != 0 || v2 != 0)) {
            fprintf(stderr, "fixture: globals not cleared (g1=%08x g2=%08x)\n",
                    v1, v2);
            failed = 1;
        }
        if (g1_val == 0 && v1 != 0) {
            fprintf(stderr, "fixture: null path changed the global\n");
            failed = 1;
        }
    }
    free(ram_r); free(ram_g);
    return failed;
}

int main(void)
{
    const uint32_t H1 = 0x0c0371e6u;   /* the first helper's /+20 pointer */
    const uint32_t H2 = 0x0c035a4eu;   /* the second helper (pool[0x0c035d74]) */

    /* Null first global: no helper, no clears, globals unchanged. */
    CHECK(run_differential(0, 0, H1, H2, 0x0c234000u, 0x0c0a8024u,
                           0x60000000u) == 0);
    CHECK(helper_calls == 0);

    /* Non-null first global: both helpers run, both globals cleared. */
    CHECK(run_differential(0x0c2f1000u, 0x0c2f2000u, H1, H2, 0x0c234000u,
                           0x0c0a8024u, 0x60000000u) == 0);
    CHECK(helper_calls == 4);   /* 2 helpers x 2 sides */

    printf("scene two-global clear child C/generated replay: PASS\n");
    return 0;
}
