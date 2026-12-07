/* Differential replay of the matrix-op jump leaf 0x0c0371e6
 * (src/fight/matrix_op_jump.c) against the retained generated translation
 * (vf3_matrix_adapter, the matrix_adapters copy).
 *
 * The leaf reads the matrix operation's entry straight from the literal pool
 * slot 0x0c037234 and tail-transfers to it (jmp @r3); no r14 save, no node
 * indirection.  The generated translation routes the 18 known ops to
 * vf3_matrix_family; the test seeds the pool slot with a known op and stubs
 * the router with vf3_family_override so both sides route identically, then
 * compares the whole register file, SR, pc, failed/lost PC, the OOB counter
 * and every RAM byte, and asserts that the routed op is the one the pool
 * named.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/family_hooks.h"
#include "fight/matrix_family.h"
#include "fight/native_tick.h"

int vf3_matrix_op_jump_c(vf3_matrix_state *, const vf3_ram_map *);

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

#define ENTRY  0x0c0371e6u
#define P_OP   0x0c037234u     /* the literal-pool slot holding the op entry */
#define T_OP   0x0c03b450u     /* a known matrix op the pool names */

static uint32_t g_pool_value;
static uint32_t routed_target;
static int tail_calls;

static int stub_tail(uint32_t entry, vf3_matrix_state *s,
                     const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    static const uint32_t known[] = {
        0x0c03b450u, 0x0c03b4b0u, 0x0c03b530u, 0x0c03b620u,
        0x0c03b820u, 0x0c03bd80u, 0x0c03c0e0u, 0x0c03c4a0u,
        0x0c03c4f0u, 0x0c03c610u, 0x0c03c6c0u, 0x0c03c880u,
        0x0c03c940u, 0x0c03c970u, 0x0c03cbd0u, 0x0c03cc60u,
        0x0c03cc90u, 0x0c03ccb0u,
    };
    const uint32_t e = entry & 0x1fffffffu;
    unsigned i;
    for (i = 0; i < sizeof known / sizeof known[0]; ++i)
        if (e == known[i]) break;
    if (i == sizeof known / sizeof known[0]) return 0;  /* not a known op */
    routed_target = e;
    s->pc = s->v[16] & 0x1fffffffu;   /* the op returns to pr in the caller's chain */
    ++tail_calls;
    *handled = 1;
    return 1;
}

static void seed_ram(uint8_t *ram, uint32_t base, uint32_t op)
{
    memcpy(ram + (P_OP - base), &op, 4);
}

static int run_differential(uint32_t op, uint32_t pr, uint32_t sr, uint32_t r3)
{
    vf3_matrix_state readable, generated;
    uint8_t *ram_r = malloc(VF3_NATIVE_RAM_LEN);
    uint8_t *ram_g = malloc(VF3_NATIVE_RAM_LEN);
    if (!ram_r || !ram_g) { free(ram_r); free(ram_g); return 2; }

    g_pool_value = op;

    memset(&readable, 0, sizeof readable);
    memset(&generated, 0, sizeof generated);
    memset(ram_r, 0, VF3_NATIVE_RAM_LEN);
    memset(ram_g, 0, VF3_NATIVE_RAM_LEN);
    seed_ram(ram_r, VF3_NATIVE_RAM_BASE, op);
    seed_ram(ram_g, VF3_NATIVE_RAM_BASE, op);

    readable.budget = generated.budget = 4000000u;
    readable.v[3] = generated.v[3] = r3;   /* an r3 the leaf overwrites */
    readable.v[16] = generated.v[16] = pr;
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
    routed_target = 0;
    vf3_family_override = stub_tail;

    const int gen_ok = vf3_matrix_adapter(ENTRY, &generated, &map_g);
    const int rd_ok = vf3_matrix_op_jump_c(&readable, &map_r);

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
    /* the pool names the op; the leaf tail-merges into it (r3 = the op). */
    tail_calls = 0;
    CHECK(run_differential(T_OP, 0x0c0a7fd6u, 0x60000000u,
                           0x0c123400u) == 0);
    CHECK(tail_calls == 2);               /* 1 per side */
    CHECK(routed_target == (T_OP & 0x1fffffffu));

    /* a different known op routes through the same tail */
    tail_calls = 0;
    CHECK(run_differential(0x0c03ccb0u, 0x0c0a7fd6u, 0x60000000u,
                           0x0c123400u) == 0);
    CHECK(tail_calls == 2);
    CHECK(routed_target == 0x0c03ccb0u);

    printf("matrix-op jump leaf C/generated replay: PASS\n");
    return 0;
}
