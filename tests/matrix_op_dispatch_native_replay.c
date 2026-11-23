/* Differential replay of the native matrix-op dispatchers (0x8C035CE8 and
 * 0x8C035C60) against the retained generated translation.
 *
 * The fixture puts the current node behind a relocated pool pointer and names
 * an operation in the node's +0x50 / +0x38 word.  Both sides run from the same
 * RAM image; the comparison covers the registry's declared output registers
 * (r0, r3, r14, r15, pr, T), the whole RAM window and the XMTRX bank for the
 * operations that write it. */
#include "fight/matrix_family.h"
#include "fight/readable.h"
#include "fight/family_hooks.h"

#include "matrix_op_dispatch.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define POOL 0x0C035D60u
#define NODE_WORD 0x0C200000u
#define NODE 0x0C200100u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c035d00u
#define FPSCR 0x00040001u

struct scenario {
    const char *name;
    uint32_t entry;                /* the dispatcher's guest entry */
    uint32_t node;                 /* 0 = the empty arm */
    uint32_t target;               /* the operation in the +0x50 word */
    uint32_t target38;             /* the operation in the +0x38 word (0 = same) */
    uint32_t node_word;            /* the address the pool names */
    int unresolved;                /* 1 = the native side must refuse the target */
};

static const struct scenario scenarios[] = {
    { "null node, +0x50", 0x8c035ce8u, 0u, 0u, 0u, NODE_WORD, 0 },
    { "null node, +0x38", 0x8c035c60u, 0u, 0u, 0u, NODE_WORD, 0 },
    { "identity, +0x50", 0x8c035ce8u, NODE, 0x0c03ccb0u, 0u, NODE_WORD, 0 },
    { "identity, +0x38", 0x8c035c60u, NODE, 0x0c03ccb0u, 0u, NODE_WORD, 0 },
    { "distinct slots, +0x38", 0x8c035c60u, NODE, 0x0c03c610u, 0x0c03ccb0u, NODE_WORD, 0 },
    { "distinct slots", 0x8c035ce8u, NODE, 0x0c03ccb0u, 0x0c03c610u, NODE_WORD, 0 },
    { "relocated pointer word", 0x8c035ce8u, NODE, 0x0c03ccb0u, 0u, NODE_WORD + 0x40u, 0 },
    { "fr negate leaf, +0x50", 0x8c035ce8u, NODE, 0x0c03c610u, 0u, NODE_WORD, 0 },
    { "matrix_store, +0x50", 0x8c035ce8u, NODE, 0x0c03b620u, 0u, NODE_WORD, 0 },
    { "matrix_load, +0x50", 0x8c035ce8u, NODE, 0x0c03bd80u, 0u, NODE_WORD, 0 },
    { "unknown target", 0x8c035ce8u, NODE, 0x0c123456u, 0u, NODE_WORD, 1 },
};

static void w32(uint8_t *ram, uint32_t addr, uint32_t v)
{
    memcpy(ram + (addr - RAM_BASE), &v, 4);
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    if (!ram) return NULL;
    w32(ram, POOL, sc->node_word);
    /* the saved r14 differs from the entry r14, so both restore paths are
     * observable in the register comparison */
    w32(ram, SP0 - 4u, 0xaabbccddu);
    w32(ram, sc->node_word, sc->node);
    if (sc->node) {
        w32(ram, sc->node + 0x38u, sc->target38 ? sc->target38 : sc->target);
        w32(ram, sc->node + 0x50u, sc->target);
    }
    /* a non-identity matrix so the identity op has a visible effect */
    for (unsigned i = 0; i < 16; ++i) w32(ram, 0x0C200200u + 4u * i, 0x3f800000u + i);
    return ram;
}

static void seed_state(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = 0x0C200200u;
    s->v[14] = 0x11223344u;
    s->v[15] = SP0;
    s->v[16] = RETURN_PC;
    s->v[17] = 0x60000001u;
    s->v[18] = FPSCR;
    for (unsigned i = 0; i < 16; ++i) s->v[37 + i] = 0x3f800000u + i;
    for (unsigned i = 0; i < 16; ++i) s->v[21 + i] = 0x40000000u + i;
    s->budget = 4000000u;
    memset(map, 0, sizeof *map);
    win->base = RAM_BASE;
    win->len = RAM_SIZE;
    win->data = ram;
    map->wins = win;
    map->n = 1;
}

static uint32_t fbits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static float bfloat(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

static void seed_native(vf3_native_aim *a, uint8_t *ram)
{
    memset(a, 0, sizeof *a);
    a->ram = (float *)ram;
    a->ram_base = RAM_BASE;
    for (unsigned i = 0; i < 16; ++i) a->r[i] = 0x76543210u + i;
    a->r[4] = 0x0C200200u;
    a->r[14] = 0x11223344u;
    a->r[15] = SP0;
    a->pr = RETURN_PC;
    a->sr = 0x60000001u;
    a->fpscr = FPSCR;
    for (unsigned i = 0; i < 16; ++i) a->xm[i] = bfloat(0x3f800000u + i);
    for (unsigned i = 0; i < 16; ++i) a->fr[i] = bfloat(0x40000000u + i);
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    uint8_t *gold_ram = seed(sc), *n_ram = seed(sc);
    if (!gold_ram || !n_ram) return 2;
    vf3_matrix_state gold;
    vf3_ram_map goldmap;
    vf3_ram_win goldwin;
    seed_state(&gold, &goldmap, &goldwin, gold_ram);
    vf3_family_override = NULL;
    const int ok_generated = vf3_matrix_family(sc->entry, &gold, &goldmap);

    vf3_native_aim a;
    seed_native(&a, n_ram);
    const int ok_native = sc->entry == 0x8c035ce8u
        ? vf3_native_matrix_op_dispatch(&a)
        : vf3_native_matrix_op_dispatch_38(&a);

    int bad = 0;
    if (sc->unresolved) {
        /* an unresolved target is reported, never silently treated as a no-op */
        if (ok_native != 0) { fprintf(stderr, "  unresolved target served\n"); bad++; }
        printf("  unresolved reported\n");
    } else {
        if (!ok_generated || goldmap.oob || !ok_native) {
            fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                    ok_generated, goldmap.oob, ok_native); bad++;
        }
        const int regs[] = { 0, 3, 14, 15, 16, 17 };
        for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
            const uint32_t n = regs[i] == 16 ? a.pr
                             : regs[i] == 17 ? a.sr : a.r[regs[i]];
            if (n != gold.v[regs[i]]) {
                fprintf(stderr, "  r%d: native %08x generated %08x\n",
                        regs[i], n, gold.v[regs[i]]); bad++;
            }
        }
        for (unsigned i = 0; i < 16; ++i) {
            const uint32_t n = fbits(a.xm[i]);
            if (n != gold.v[37 + i]) {
                fprintf(stderr, "  XF%u: native %08x generated %08x\n",
                        i, n, gold.v[37 + i]); bad++;
            }
        }
        if (memcmp(n_ram, gold_ram, RAM_SIZE) != 0) {
            size_t at = 0;
            while (at < RAM_SIZE && n_ram[at] == gold_ram[at]) ++at;
            fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                    at, n_ram[at], gold_ram[at]); bad++;
        }
        printf("  answer = %u\n", a.r[0]);
    }
    free(gold_ram); free(n_ram);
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
