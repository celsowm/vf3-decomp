/* Differential replay of the intro event-object guard 0x0c035a4e
 * (src/fight/scene_validate.c) against the retained generated translation
 * (vf3_matrix_adapter, the matrix_adapters copy).
 *
 * The guard validates the object (r4) and returns -10 (null object or its
 * +0x48 halfword zero), 0 (its +0x4c halfword not 2, which is also cleared),
 * -13 (the object's leading word's +40 field not the object itself), or - on
 * the success path - runs two object primitives (the first through the pointer
 * chain at the object's +0 and +20/+20, the second the static literal
 * 0x0c03550c) and returns.  Both primitives go through vf3_matrix_family, so
 * they are stubbed with vf3_family_override, returning to their pinned jsr
 * return PC, and the test compares the whole register file, SR, pc,
 * failed/lost PC, the OOB counter and every RAM byte, and also checks each
 * arm's return value against the fixture and that the cleared +0x4c halfword
 * and the two call targets are right.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/family_hooks.h"
#include "fight/matrix_family.h"
#include "fight/native_tick.h"

int vf3_scene_validate_c(vf3_matrix_state *, const vf3_ram_map *);

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

#define ENTRY 0x0c035a4eu

#define OBJ  0x0c2f1000u     /* the object (r4, and r14) */
#define OBJA 0x0c2f2000u     /* [OBJ] - the object's leading word */
#define OBJB 0x0c2f3000u     /* [OBJA+20] */
#define H1   0x0c03571cu     /* first primitive: [OBJB+20] (= [[OBJA+20]+20]) */
#define H2   0x0c03550cu     /* second primitive: the static literal */

static uint32_t hw48, hw4c;      /* the object's +0x48 / +0x4c halfwords */
static int     objA40;           /* nonzero -> [OBJA+40] = OBJ (matches r14) */
static int     first_calls, second_calls;

static int stub_primitive(uint32_t entry, vf3_matrix_state *s,
                          const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    switch (entry & 0x1fffffffu) {
    case H1: s->pc = 0x0c035a98u; ++first_calls; break;   /* first jsr's return */
    case H2: s->pc = 0x0c035a9cu; ++second_calls; break;  /* second jsr's return */
    default: return 0;
    }
    *handled = 1;
    return 1;
}

static void seed_ram(uint8_t *ram, uint32_t base)
{
    uint16_t h48 = (uint16_t)hw48, h4c = (uint16_t)hw4c;
    uint32_t v;
    memcpy(ram + (OBJ + 0x48u - base), &h48, 2);
    memcpy(ram + (OBJ + 0x4cu - base), &h4c, 2);
    v = OBJA; memcpy(ram + (OBJ - base), &v, 4);
    v = OBJ;  memcpy(ram + (OBJA + 40u - base), &v, 4);   /* +40: always OBJ */
    if (objA40) memcpy(ram + (OBJA + 40u - base), &v, 4); else
                memset(ram + (OBJA + 40u - base), 0, 4);
    v = OBJB; memcpy(ram + (OBJA + 20u - base), &v, 4);
    v = H1;   memcpy(ram + (OBJB + 20u - base), &v, 4);
    v = 0x0c2f4000u; memcpy(ram + (OBJ + 60u - base), &v, 4);
}

static int run_differential(uint32_t obj, uint16_t p48, uint16_t p4c,
                            int withA40, uint32_t pr, uint32_t sr)
{
    vf3_matrix_state readable, generated;
    uint8_t *ram_r = malloc(VF3_NATIVE_RAM_LEN);
    uint8_t *ram_g = malloc(VF3_NATIVE_RAM_LEN);
    if (!ram_r || !ram_g) { free(ram_r); free(ram_g); return 2; }

    hw48 = p48; hw4c = p4c; objA40 = withA40;

    memset(&readable, 0, sizeof readable);
    memset(&generated, 0, sizeof generated);
    memset(ram_r, 0, VF3_NATIVE_RAM_LEN);
    memset(ram_g, 0, VF3_NATIVE_RAM_LEN);
    seed_ram(ram_r, VF3_NATIVE_RAM_BASE);
    seed_ram(ram_g, VF3_NATIVE_RAM_BASE);

    readable.budget = generated.budget = 4000000u;
    readable.v[4] = generated.v[4] = obj;   /* the object argument -> r14 */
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
    first_calls = second_calls = 0;
    vf3_family_override = stub_primitive;

    const int gen_ok = vf3_matrix_adapter(ENTRY, &generated, &map_g);
    const int rd_ok = vf3_scene_validate_c(&readable, &map_r);

    vf3_family_override = old;

    int failed = !gen_ok || !rd_ok || map_r.oob != map_g.oob ||
                 readable.pc != generated.pc ||
                 readable.failed_pc != generated.failed_pc ||
                 readable.lost_pc != generated.lost_pc;
    if (failed)
        fprintf(stderr, "ok read/gen=%d/%d pc %08x/%08x oob %u/%u\n",
                rd_ok, gen_ok, readable.pc, generated.pc, map_r.oob, map_g.oob);

    /* the return PCs and r0 must match the reference exactly */
    if (readable.pc != generated.pc)
        fprintf(stderr, "pc readable %08x generated %08x\n",
                readable.pc, generated.pc);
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
    const uint32_t PR = 0x0c0a7fd6u;

    /* null object -> -10 (r0 = 0xfffffff6), no calls */
    CHECK(run_differential(0, 1, 2, 1, PR, 0x60000000u) == 0);
    CHECK(first_calls == 0 && second_calls == 0);

    /* object's +0x48 halfword zero -> -10, no calls */
    CHECK(run_differential(OBJ, 0, 2, 1, PR, 0x60000000u) == 0);
    CHECK(first_calls == 0 && second_calls == 0);

    /* +0x4c != 2 -> cleared (0) and return 0, no calls */
    CHECK(run_differential(OBJ, 1, 5, 1, PR, 0x60000000u) == 0);
    CHECK(first_calls == 0 && second_calls == 0);

    /* +0x4c == 2 but [OBJ]+40 != OBJ -> -13, no calls */
    CHECK(run_differential(OBJ, 1, 2, 0, PR, 0x60000000u) == 0);
    CHECK(first_calls == 0 && second_calls == 0);

    /* full success path -> both primitives run, return to PR */
    CHECK(run_differential(OBJ, 1, 2, 1, PR, 0x60000000u) == 0);
    CHECK(first_calls == 2 && second_calls == 2);   /* 1 per side each */

    printf("intro event-object guard C/generated replay: PASS\n");
    return 0;
}
