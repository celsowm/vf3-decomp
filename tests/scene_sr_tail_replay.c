/* Differential replay of the intro event child 0x0c096864
 * (src/fight/scene_sr_tail.c) against the retained generated translation
 * that used to own it (vf3_c82_adapter).
 *
 * Both the readable port and the generated adapter drive their six child
 * calls and their tail transfer through vf3_matrix_family, so the test
 * stubs those six leaf targets with vf3_family_override and proves the two
 * sides agree on the whole register file, SR, pc, the OOB counter and RAM
 * for the r14==0 and r14!=0 arms, including which helpers each arm invokes.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/family_hooks.h"
#include "fight/matrix_family.h"
#include "fight/native_tick.h"

int vf3_scene_priv_tail_c(vf3_matrix_state *, const vf3_ram_map *);

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

#define SR_MASK 0xFFFFFF0Fu     /* sign-extended pool halfword 0xff0f */
#define P_CALL1 0x0c0968b4u
#define P_CALL2 0x0c0968b8u
#define P_CALL3 0x0c0968bcu
#define P_CALL4 0x0c0968c0u
#define P_CALL5 0x0c0968c4u
#define P_TAIL  0x0c0968c8u
#define T_CALL1 0x0c035ca4u
#define T_CALL2 0x0c035a4eu
#define T_CALL3 0x0c0355a0u
#define T_CALL4 0x0c0371e6u
#define T_CALL5 0x0c035bc6u
#define T_TAIL  0x0c03571cu

/* The stub behaviour for the current case. */
static uint32_t stub_call1_r0;   /* what call1 returns (becomes r14) */
static unsigned stub_calls[6];   /* counts per target slot */
static unsigned tail_calls;

static int stub_any(uint32_t entry, vf3_matrix_state *s,
                    const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    switch (entry & 0x1fffffffu) {
    case T_CALL1: s->v[0] = stub_call1_r0; stub_calls[0]++; s->pc = 0x0c096872u; break;
    case T_CALL2: s->v[0] = 0x20000000u;   stub_calls[1]++; s->pc = 0x0c09687eu; break;
    case T_CALL3: s->v[0] = 0x30000000u;   stub_calls[2]++; s->pc = 0x0c096884u; break;
    case T_CALL4: s->v[0] = 0x40000000u;   stub_calls[3]++; s->pc = 0x0c096894u; break;
    case T_CALL5: s->v[0] = 0x50000000u;   stub_calls[4]++; s->pc = 0x0c09689au; break;
    case T_TAIL:  ++tail_calls;            stub_calls[5]++; s->v[0] = 0x60000000u;
                  /* the tail is a jmp in the caller's frame: it returns to the
                   * original pr, which pr now holds (restored by epilogue). */
                  s->pc = s->v[16] & 0x1fffffffu; break;
    default: *handled = 0; return 0;
    }
    *handled = 1;
    return 1;
}

static void seed_pool(uint8_t *ram)
{
    const uint32_t base = 0x0c000000u;
#define P(w32) { uint32_t v = (w32); memcpy(ram + (0x0c0968b0u - base), &v, 4); }
    uint32_t mask = 0xff0f; memcpy(ram + (P_CALL1 - 4u - base), &mask, 2);
    uint32_t c1 = T_CALL1; memcpy(ram + (P_CALL1 - base), &c1, 4);
    uint32_t c2 = T_CALL2; memcpy(ram + (P_CALL2 - base), &c2, 4);
    uint32_t c3 = T_CALL3; memcpy(ram + (P_CALL3 - base), &c3, 4);
    uint32_t c4 = T_CALL4; memcpy(ram + (P_CALL4 - base), &c4, 4);
    uint32_t c5 = T_CALL5; memcpy(ram + (P_CALL5 - base), &c5, 4);
    uint32_t tl = T_TAIL;  memcpy(ram + (P_TAIL - base), &tl, 4);
#undef P
}

static int prepare(vf3_matrix_state *s, uint8_t *ram, uint32_t sr,
                   uint32_t r4, uint32_t r5)
{
    memset(s, 0, sizeof *s);
    memset(ram, 0, VF3_NATIVE_RAM_LEN);
    seed_pool(ram);
    s->budget = 4000000u;
    s->v[4] = r4;
    s->v[5] = r5;
    s->v[15] = 0x0c1f0000u;
    s->v[16] = 0x0c0a802au;      /* pr: the callback's resume address */
    s->v[17] = sr;
    s->gbr = 0x0c16b880u;
    s->gbr_known = 1;
    return 0;
}

static int run_differential(uint32_t sr, uint32_t r4, uint32_t r5,
                            uint32_t call1_r0)
{
    vf3_matrix_state readable, generated;
    uint8_t *ram_r = malloc(VF3_NATIVE_RAM_LEN);
    uint8_t *ram_g = malloc(VF3_NATIVE_RAM_LEN);
    if (!ram_r || !ram_g) { free(ram_r); free(ram_g); return 2; }

    prepare(&readable, ram_r, sr, r4, r5);
    prepare(&generated, ram_g, sr, r4, r5);

    vf3_ram_win wr = {.data = ram_r, .base = VF3_NATIVE_RAM_BASE,
                      .len = VF3_NATIVE_RAM_LEN};
    vf3_ram_win wg = {.data = ram_g, .base = VF3_NATIVE_RAM_BASE,
                      .len = VF3_NATIVE_RAM_LEN};
    vf3_ram_map map_r = {.wins = &wr, .n = 1};
    vf3_ram_map map_g = {.wins = &wg, .n = 1};

    vf3_family_hook_fn old = vf3_family_override;
    memset(stub_calls, 0, sizeof stub_calls);
    tail_calls = 0;
    stub_call1_r0 = call1_r0;
    vf3_family_override = stub_any;

    const int gen_ok = vf3_c82_adapter(0x0c096864u, &generated, &map_g);
    const int rd_ok = vf3_scene_priv_tail_c(&readable, &map_r);

    vf3_family_override = old;

    int failed = !gen_ok || !rd_ok || map_r.oob != map_g.oob ||
                 readable.pc != generated.pc ||
                 readable.failed_pc != generated.failed_pc ||
                 readable.lost_pc != generated.lost_pc;
    if (failed)
        fprintf(stderr, "ok read/gen=%d/%d pc %08x/%08x oob %u/%u\n",
                rd_ok, gen_ok, readable.pc, generated.pc, map_r.oob, map_g.oob);
    for (unsigned i = 0; i < 37; ++i) {
        if (readable.v[i] != generated.v[i]) {
            fprintf(stderr, "register %u: readable %08x generated %08x\n",
                    i, readable.v[i], generated.v[i]);
            failed = 1;
        }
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
    /* r14 == 0 arm: call1 answers zero, so call2/call3 are skipped. */
    CHECK(run_differential(0x60000000u, 0x0c123400u, 0x0c123480u, 0) == 0);
    CHECK(stub_calls[0] == 2);      /* once per side */
    CHECK(stub_calls[1] == 0);      /* call2 skipped */
    CHECK(stub_calls[2] == 0);      /* call3 skipped */
    CHECK(stub_calls[3] == 2);      /* call4 both sides */
    CHECK(stub_calls[4] == 2);      /* call5 both sides */
    CHECK(stub_calls[5] == 2);      /* tail both sides */

    /* r14 != 0 arm: call1 answers non-zero, so call2 and call3 run too. */
    CHECK(run_differential(0x60000000u, 0x0c234500u, 0x0c234580u, 5) == 0);
    CHECK(stub_calls[0] == 2);
    CHECK(stub_calls[1] == 2);
    CHECK(stub_calls[2] == 2);
    CHECK(stub_calls[3] == 2);
    CHECK(stub_calls[4] == 2);
    CHECK(stub_calls[5] == 2);

    /* A different SR should flow through the mask/OR exactly the same. */
    CHECK(run_differential(0x600000E3u, 0x0c345600u, 0x0c345680u, 0) == 0);

    printf("scene SR-tail child C/generated replay: PASS\n");
    return 0;
}
