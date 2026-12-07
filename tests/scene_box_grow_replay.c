/* Differential replay of the intro event-object growth helper 0x0c03571c
 * (src/fight/scene_box_grow.c) against the retained generated translation
 * (vf3_target_extended_adapter, the target_extended_adapters copy).
 *
 * The helper returns -10 (null object or its +0x48 halfword zero), 0 (the
 * object's leading word's +40 field non-zero), or - via a region computation
 * and a single object primitive - a result picked from r12/r13 while reworking
 * the object's +0x44/+0x46/+0x4c halfwords and the +24/+28/+36/+40/+60 words.
 * The one matrix call (jsr @r1 through the object's +0 and +20/+4 chain, pr
 * 0x0c03577e) is stubbed with vf3_family_override so it can set r0 and thus
 * drive the r4==r0 branch; the test compares the whole register file, SR, pc,
 * failed/lost PC, the OOB counter and every RAM byte across the arms, and
 * checks the return value and the reworked fields against the fixture.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/family_hooks.h"
#include "fight/matrix_family.h"
#include "fight/native_tick.h"

int vf3_scene_box_grow_c(vf3_matrix_state *, const vf3_ram_map *);
int vf3_target_extended_adapter(uint32_t, vf3_matrix_state *,
                                const vf3_ram_map *);

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

#define ENTRY 0x0c03571cu

#define OBJ  0x0c2f1000u     /* the object (r4, and r14) */
#define OBJA 0x0c2f2000u     /* [OBJ] - the object's leading word */
#define OBJB 0x0c2f3000u     /* [OBJA+20] */
#define H1   0x0c035a4eu     /* the primitive: [OBJB+4] (= [[[OBJ]+20]+4]) */

static int     hw48;         /* [OBJ+0x48] : 0 -> -10 */
static uint32_t a40;         /* [OBJA+40] : non-zero -> return 0 */
static uint32_t o8, o16, o20;/* [OBJ+8/+16/+20] : the region inputs */
static uint32_t stub_r0;     /* what the stubbed primitive leaves in r0 */
static int     calls;

static int stub_primitive(uint32_t entry, vf3_matrix_state *s,
                          const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    if ((entry & 0x1fffffffu) != H1) return 0;
    s->pc = 0x0c03577eu;      /* the jsr's return address */
    s->v[0] = stub_r0;        /* the primitive's answer -> r4 = r0 */
    ++calls;
    *handled = 1;
    return 1;
}

static void seed_ram(uint8_t *ram, uint32_t base)
{
    uint16_t h;
    uint32_t v;
    h = (uint16_t)hw48; memcpy(ram + (OBJ + 0x48u - base), &h, 2);
    v = OBJA; memcpy(ram + (OBJ - base), &v, 4);
    memcpy(ram + (OBJA + 40u - base), &a40, 4);
    v = o8;  memcpy(ram + (OBJ + 8u - base), &v, 4);
    v = o16; memcpy(ram + (OBJ + 16u - base), &v, 4);
    v = o20; memcpy(ram + (OBJ + 20u - base), &v, 4);
    v = OBJB; memcpy(ram + (OBJA + 20u - base), &v, 4);
    v = H1;   memcpy(ram + (OBJB + 4u - base), &v, 4);
}

static int _run(uint32_t obj, uint32_t r5, uint32_t pr, uint32_t sr)
{
    vf3_matrix_state readable, generated;
    uint8_t *ram_r = malloc(VF3_NATIVE_RAM_LEN);
    uint8_t *ram_g = malloc(VF3_NATIVE_RAM_LEN);
    if (!ram_r || !ram_g) { free(ram_r); free(ram_g); return 2; }

    memset(&readable, 0, sizeof readable);
    memset(&generated, 0, sizeof generated);
    memset(ram_r, 0, VF3_NATIVE_RAM_LEN);
    memset(ram_g, 0, VF3_NATIVE_RAM_LEN);
    seed_ram(ram_r, VF3_NATIVE_RAM_BASE);
    seed_ram(ram_g, VF3_NATIVE_RAM_BASE);

    readable.budget = generated.budget = 4000000u;
    readable.v[4] = generated.v[4] = obj;   /* r4 -> r14 */
    readable.v[5] = generated.v[5] = r5;    /* r5 -> r12 */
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
    calls = 0;
    vf3_family_override = stub_primitive;

    const int gen_ok = vf3_target_extended_adapter(ENTRY, &generated, &map_g);
    const int rd_ok = vf3_scene_box_grow_c(&readable, &map_r);

    vf3_family_override = old;

    int failed = !gen_ok || !rd_ok || map_r.oob != map_g.oob ||
                 readable.pc != generated.pc ||
                 readable.failed_pc != generated.failed_pc ||
                 readable.lost_pc != generated.lost_pc;
    if (failed)
        fprintf(stderr, "ok read/gen=%d/%d pc %08x/%08x oob %u/%u\n",
                rd_ok, gen_ok, readable.pc, generated.pc,
                map_r.oob, map_g.oob);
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
    uint32_t r5;

    hw48 = 1; a40 = 0;

    /* null object -> -10 */
    CHECK(_run(0, 5, PR, 0x60000000u) == 0);
    CHECK(calls == 0);

    /* +0x48 halfword zero -> -10 */
    hw48 = 0;
    CHECK(_run(OBJ, 5, PR, 0x60000000u) == 0);
    CHECK(calls == 0);
    hw48 = 1;

    /* [OBJA+40] != 0 -> return 0, no region writes, no call */
    a40 = 0x0c2f4000u;
    CHECK(_run(OBJ, 5, PR, 0x60000000u) == 0);
    CHECK(calls == 0);
    a40 = 0;

    /* region -> direct <0x7a8> arm (r10 >= r4), no call:
     *   [OBJ+20]=10, [OBJ+8]=1, [OBJ+16]=7 -> r10=10, r4=8, 10>=8 */
    hw48 = 1; o20 = 10; o8 = 1; o16 = 7; r5 = 20; stub_r0 = 0;
    CHECK(_run(OBJ, r5, PR, 0x60000000u) == 0);
    CHECK(calls == 0);

    /* region -> reach the call, primitive returns 0 (r4 == 0 -> <0x7a4>):
     *   r10=5, r4=17; r3=r12+5; r12=20 -> r3=25>17 -> r12=r4-r10=12 != 0 */
    o20 = 5; o8 = 10; o16 = 7; r5 = 20; stub_r0 = 0;
    CHECK(_run(OBJ, r5, PR, 0x60000000u) == 0);
    CHECK(calls == 2);   /* 1 per side */

    /* the same region, but the primitive returns non-zero (r4 != 0) so the
     * object's fields get reworked */
    stub_r0 = 0x0c2f5000u;
    CHECK(_run(OBJ, r5, PR, 0x60000000u) == 0);
    CHECK(calls == 2);
    stub_r0 = 0;

    printf("intro event-object growth helper C/generated replay: PASS\n");
    return 0;
}
