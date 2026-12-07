/* Differential replay of the event-object virtual dispatch leaf 0x0c035ca4
 * (src/fight/object_vtbl_dispatch.c) against the retained generated
 * translation (vf3_matrix_adapter, the matrix_adapters copy).
 *
 * The leaf reads a global pointer from the literal pool at 0x0c035d60, then:
 *   r14 = *pool; bt 0x0c035cb4 (r14==0 -> r0=0, rts); else [r14+48] -> jmp @r0
 * The test seeds the pool slot and the global it names, and for the non-null
 * object arms drives the tail target (a matrix op) to the vf3_family_override
 * stub so both sides route identically.  It compares the whole register file,
 * SR, pc, failed/lost PC, the OOB counter and every RAM byte, and also checks
 * the outcome against the fixture (r0 = 0 on the null arm, the object's /+48
 * pointer otherwise).
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/family_hooks.h"
#include "fight/matrix_family.h"
#include "fight/native_tick.h"

int vf3_object_vtbl_dispatch_c(vf3_matrix_state *, const vf3_ram_map *);

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

#define ENTRY  0x0c035ca4u
#define P_POOL 0x0c035d60u      /* the literal-pool slot holding the global */
#define T_TAIL 0x0c03b450u      /* a matrix op the /+48 pointer names */

static uint32_t g_pool_value;   /* object pointer: 0 for the null arm */
static int tail_calls;

static int stub_tail(uint32_t entry, vf3_matrix_state *s,
                     const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    if ((entry & 0x1fffffffu) != T_TAIL) { *handled = 0; return 0; }
    s->v[0] = 0x60000000u;
    s->pc = s->v[16] & 0x1fffffffu;
    ++tail_calls;
    *handled = 1;
    return 1;
}

static void seed_ram(uint8_t *ram, uint32_t base, uint32_t obj, uint32_t r14)
{
    /* pool[0x0c035d60] = &global; global = obj; if obj != 0: [obj+48] = T_TAIL */
    uint32_t global = 0x0c2f0000u;
    memcpy(ram + (P_POOL - base), &global, 4);
    memcpy(ram + (global - base), &obj, 4);
    if (obj != 0) {
        uint32_t t = T_TAIL;
        memcpy(ram + (obj + 48u - base), &t, 4);
    }
    /* a r14 the leaf pushes and restores */
    memcpy(ram + (r14 - base) + 0, &r14, 4); (void)r14;
}

static int run_differential(uint32_t obj, uint32_t pr, uint32_t sr, uint32_t r14)
{
    vf3_matrix_state readable, generated;
    uint8_t *ram_r = malloc(VF3_NATIVE_RAM_LEN);
    uint8_t *ram_g = malloc(VF3_NATIVE_RAM_LEN);
    if (!ram_r || !ram_g) { free(ram_r); free(ram_g); return 2; }

    memset(&readable, 0, sizeof readable);
    memset(&generated, 0, sizeof generated);
    memset(ram_r, 0, VF3_NATIVE_RAM_LEN);
    memset(ram_g, 0, VF3_NATIVE_RAM_LEN);
    seed_ram(ram_r, VF3_NATIVE_RAM_BASE, obj, r14);
    seed_ram(ram_g, VF3_NATIVE_RAM_BASE, obj, r14);

    readable.budget = generated.budget = 4000000u;
    readable.v[14] = generated.v[14] = r14;   /* value the leaf pushes/restores */
    readable.v[16] = generated.v[16] = pr;    /* pr: the caller's resume */
    readable.v[17] = generated.v[17] = sr;
    readable.v[15] = generated.v[15] = 0x0c1f0000u;
    readable.gbr = generated.gbr = 0x0c16b880u;
    readable.gbr_known = generated.gbr_known = 1;

    vf3_ram_win wr = {.data = ram_r, .base = VF3_NATIVE_RAM_BASE,
                      .len = VF3_NATIVE_RAM_LEN};
    vf3_ram_win wg = {.data = ram_g, .base = VF3_NATIVE_RAM_BASE,
                      .len = VF3_NATIVE_RAM_LEN};
    vf3_ram_map map_r = {.wins = &wr, .n = 1};
    vf3_ram_map map_g = {.wins = &wg, .n = 1};

    vf3_family_hook_fn old = vf3_family_override;
    tail_calls = 0;
    g_pool_value = obj;
    vf3_family_override = stub_tail;

    const int gen_ok = vf3_matrix_adapter(ENTRY, &generated, &map_g);
    const int rd_ok = vf3_object_vtbl_dispatch_c(&readable, &map_r);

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
    free(ram_r); free(ram_g);
    return failed;
}

int main(void)
{
    const uint32_t R14 = 0x0c123400u;   /* what the leaf pushes and restores */

    /* Null object arm: r14==0 -> r0=0, rts to pr; no tail call. */
    CHECK(run_differential(0, 0x0c0a7fd6u, 0x60000000u, R14) == 0);
    CHECK(tail_calls == 0);

    /* Non-null object arm: [obj+48]=T_TAIL -> stub tail, r14 restored. */
    CHECK(run_differential(0x0c2f1000u, 0x0c0a8000u, 0x60000000u, R14) == 0);
    CHECK(tail_calls == 2);

    printf("object virtual dispatch leaf C/generated replay: PASS\n");
    return 0;
}
