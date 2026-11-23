/* Differential replay of the native uncached-mirror call (0x8C011984)
 * against the retained generated translation.  The dynamic callee is answered
 * by a callback double on both sides, which also records the continuation and
 * the alias the caller handed it. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "uncached_call.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY 0x0c011984u
#define RETURN_PC 0x0c0abcdeu
#define POOL_BASE 0x0c011000u
#define POOL_LEN 0x1000u
#define MIRROR_MASK (POOL_BASE + 0xa78u)
#define STACK_BASE 0x0c100000u
#define STACK_LEN 0x10000u
#define STACK_TOP 0x0c108000u
#define UNCACHED 0xa0000000u
#define NWIN 2
/* one flat RAM: the pool and the stack windows are disjoint guest regions,
 * so a flat native RAM has to span both (the old two-window shadow layout
 * cannot be used by the native context's single ram_base). */
#define SHADOW_LEN (STACK_BASE + STACK_LEN - POOL_BASE)
#define OFF_STACK (STACK_BASE - POOL_BASE)

struct scenario {
    const char *name;
    uint32_t base, offset, answer;
    uint32_t alias;              /* 0 = no alias; else 0x0c/0x8c/0xac000000 */
};

static const struct scenario scenarios[] = {
    { "nonzero answer", 0x0c120000u, 0x3456u, 7u, 0u },
    { "zero answer", 0x0c120000u, 0x3456u, 0u, 0u },
    { "0x8c mirror", 0x0c120000u, 0x3456u, 5u, 0x8c000000u },
    { "0xac mirror", 0x0c120000u, 0x3456u, 0u, 0xac000000u },
    { "negative offset", 0x0c130000u, 0xfffffff0u, 9u, 0u },
};

static const struct scenario *current;
static uint32_t seen_target, seen_return, seen_alias, seen_alias_pc;

static uint32_t fbits(float f) { uint32_t u; memcpy(&u, &f, 4); return u; }
static float bfloat(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

static void w32(uint8_t *p, uint32_t off, uint32_t v)
{
    p[off] = (uint8_t)v; p[off + 1] = (uint8_t)(v >> 8);
    p[off + 2] = (uint8_t)(v >> 16); p[off + 3] = (uint8_t)(v >> 24);
}

static uint32_t callee_of(const struct scenario *sc)
{
    return (sc->base + sc->offset) | UNCACHED;
}

/* The guest-side double: it records what the callee saw and answers r0. */
static int guest_callee(uint32_t entry, vf3_matrix_state *s,
                        const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    if ((entry & 0x1fffffffu) != (callee_of(current) & 0x1fffffffu)) return 0;
    *handled = 1;
    seen_target = entry;
    seen_return = s->v[16];
    seen_alias = vf3_matrix_call_alias;
    seen_alias_pc = vf3_matrix_call_alias_pc;
    s->v[0] = current->answer;
    s->pc = s->v[16];
    return 1;
}

/* The native-side double: same contract on the native context. */
static int native_callee(vf3_native_aim *a, uint32_t target)
{
    if ((target & 0x1fffffffu) != (callee_of(current) & 0x1fffffffu)) return 0;
    seen_target = target & 0x1fffffffu;   /* the family hook sees the masked entry */
    seen_return = a->pr;
    seen_alias = vf3_native_call_alias;
    seen_alias_pc = vf3_native_call_alias_pc;
    a->r[0] = current->answer;
    return 1;
}

static void seed_ram(uint8_t *p)
{
    memset(p, 0, SHADOW_LEN);
    for (uint32_t off = 0; off < STACK_TOP - STACK_BASE; off += 4u)
        w32(p, OFF_STACK + off, 0x41a0a0a0u);
    w32(p, MIRROR_MASK - POOL_BASE, UNCACHED);
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *p, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[0] = sc->offset;
    s->v[3] = sc->base;
    s->v[15] = STACK_TOP;
    s->v[16] = RETURN_PC;
    s->v[17] = 0x301u;
    s->v[18] = 0x00240001u;
    s->budget = 1000000u;
    win[0].base = POOL_BASE;  win[0].len = POOL_LEN;  win[0].data = p;
    win[1].base = STACK_BASE; win[1].len = STACK_LEN; win[1].data = p + OFF_STACK;
    memset(map, 0, sizeof *map);
    map->wins = win; map->n = NWIN;
}

static void seed_native(vf3_native_aim *a, uint8_t *p, const struct scenario *sc)
{
    memset(a, 0, sizeof *a);
    a->ram = (float *)p;
    a->ram_base = POOL_BASE;
    for (unsigned i = 0; i < 16; ++i) a->r[i] = 0x76543210u + i;
    a->r[0] = sc->offset;
    a->r[3] = sc->base;
    a->r[15] = STACK_TOP;
    a->pr = RETURN_PC;
    a->sr = 0x301u;
    a->fpscr = 0x00240001u;
}

static void arm_alias(const struct scenario *sc)
{
    if (sc->alias) {
        vf3_matrix_call_alias_pc = ENTRY & 0x1fffffffu;
        vf3_matrix_call_alias = sc->alias;
        vf3_native_call_alias_pc = ENTRY & 0x1fffffffu;
        vf3_native_call_alias = sc->alias;
    } else {
        vf3_matrix_call_alias_pc = 0xffffffffu;
        vf3_matrix_call_alias = 0u;
        vf3_native_call_alias_pc = 0xffffffffu;
        vf3_native_call_alias = 0u;
    }
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = (uint8_t *)calloc(SHADOW_LEN, 1);
    uint8_t *n = (uint8_t *)calloc(SHADOW_LEN, 1);
    seed_ram(g); seed_ram(n);

    vf3_matrix_state gs;
    vf3_ram_map gmap;
    vf3_ram_win gwin[NWIN];
    seed_guest(&gs, &gmap, gwin, g, sc);
    arm_alias(sc);
    vf3_family_override = guest_callee;
    const int ok_g = vf3_matrix_family(ENTRY, &gs, &gmap);
    const uint32_t g_target = seen_target, g_return = seen_return;
    const uint32_t g_alias = seen_alias, g_alias_pc = seen_alias_pc;
    vf3_family_override = NULL;

    seen_target = seen_return = seen_alias = seen_alias_pc = 0;
    vf3_native_aim a;
    seed_native(&a, n, sc);
    arm_alias(sc);
    const int ok_n = vf3_native_uncached_call(&a, native_callee);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 2, 3, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15]
                         : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n", r, v, gs.v[r]);
            bad++;
        }
    }
    if (seen_target != g_target || seen_return != g_return ||
        seen_alias != g_alias || seen_alias_pc != g_alias_pc) {
        fprintf(stderr, "  callee view: target %08x/%08x return %08x/%08x "
                        "alias %08x/%08x pc %08x/%08x\n",
                seen_target, g_target, seen_return, g_return,
                seen_alias, g_alias, seen_alias_pc, g_alias_pc);
        bad++;
    }
    if (memcmp(n, g, SHADOW_LEN) != 0) {
        size_t at = 0;
        while (at < SHADOW_LEN && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]);
        bad++;
    }
    printf("  answer = %u, target = %08x, continuation = %08x\n",
           a.r[0], seen_target, seen_return);
    free(g); free(n);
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
