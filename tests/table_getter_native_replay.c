/* Differential replay of the three native table getters (0x8C044068,
 * 0x8C04409C, 0x8C0440C8) against the retained generated translation.
 * Handler and fallback calls are answered by callback doubles which record
 * the continuation they were handed (the two younger getters carry the
 * caller's mirror in it). */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "table_getter.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_TABLE 0x0c044140u
#define G_INDEX 0x0c04413au
#define POOL3 0x0c044144u
#define POOL1 0x0c044148u
#define POOL0 0x0c04414cu
#define HANDLER 0x8c001234u
#define FALLBACK 0x0c043d04u
#define TABLE_WORD 0x0C200000u
#define TABLE_BASE 0x0C200100u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c0440c0u

struct scenario {
    const char *name;
    uint32_t entry;
    unsigned nwords;
    uint32_t handler_slot;
    uint32_t busy;               /* the table slot's word */
    uint32_t handler_answer;
    uint32_t fallback_answer;
    uint32_t pr;                 /* entry pr, 0x0c or 0x8c form */
};

static const struct scenario scenarios[] = {
    { "3 words, empty slot", 0x8c044068u, 3u, POOL3, 0u, 11u, 99u, 0x0c044100u },
    { "3 words, busy slot", 0x8c044068u, 3u, POOL3, 7u, 12u, 98u, 0x0c044100u },
    { "1 word, empty slot", 0x8c04409cu, 1u, POOL1, 0u, 21u, 97u, 0x0c044100u },
    { "1 word, busy slot", 0x8c04409cu, 1u, POOL1, 9u, 22u, 96u, 0x0c044100u },
    { "0 words, busy slot", 0x8c0440c8u, 0u, POOL0, 5u, 31u, 95u, 0x0c044100u },
    { "1 word, 0x8c mirror", 0x8c04409cu, 1u, POOL1, 0u, 41u, 94u, 0x8c044100u },
};

static const struct scenario *current;
static uint32_t g_handler_pr, g_fallback_pr;
static uint32_t n_handler_pr, n_fallback_pr;
static int g_handler_calls, g_fallback_calls;
static int n_handler_calls, n_fallback_calls;

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }
static void w16(uint8_t *ram, uint32_t a, uint16_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 2); }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const uint32_t masked = entry & 0x1fffffffu;
    if (masked == (HANDLER & 0x1fffffffu)) {
        *handled = 1; g_handler_pr = s->v[16]; ++g_handler_calls;
        s->v[0] = current->handler_answer;
    } else if (masked == (FALLBACK & 0x1fffffffu)) {
        *handled = 1; g_fallback_pr = s->v[16]; ++g_fallback_calls;
        s->v[0] = current->fallback_answer;
    } else {
        return 0;
    }
    s->pc = s->v[16];
    return 1;
}

static int native_handler(vf3_native_aim *a)
{
    n_handler_pr = a->pr; ++n_handler_calls;
    a->r[0] = current->handler_answer;
    return 1;
}
static int native_fallback(vf3_native_aim *a)
{
    n_fallback_pr = a->pr; ++n_fallback_calls;
    a->r[0] = current->fallback_answer;
    return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, sc->handler_slot, HANDLER);
    w32(ram, G_TABLE, TABLE_WORD);
    w32(ram, TABLE_WORD, TABLE_BASE);
    /* a non-zero high byte makes a byte-sized index read land on a different
     * table cell, so the mutation is observable */
    w16(ram, G_INDEX, 0x0110u);
    w32(ram, TABLE_BASE + 0x110u, sc->busy);
    /* the caller's frame words sit at sp+8, sp+12 and sp+16 */
    w32(ram, SP0 + 8u, 0x11111111u);
    w32(ram, SP0 + 12u, 0x22222222u);
    w32(ram, SP0 + 16u, 0x33333333u);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[15] = SP0;
    s->v[16] = sc->pr;
    s->v[17] = 0x60000000u;
    s->v[18] = 0x00040001u;
    s->budget = 4000000u;
    memset(map, 0, sizeof *map);
    win->base = RAM_BASE; win->len = RAM_SIZE; win->data = ram;
    map->wins = win; map->n = 1;
}

static void seed_native(vf3_native_aim *a, uint8_t *ram,
                        const struct scenario *sc)
{
    memset(a, 0, sizeof *a);
    a->ram = (float *)ram;
    a->ram_base = RAM_BASE;
    for (unsigned i = 0; i < 16; ++i) a->r[i] = 0x76543210u + i;
    a->r[15] = SP0;
    a->pr = sc->pr;
    a->sr = 0x60000000u;
    a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs;
    vf3_ram_map gmap;
    vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g, sc);
    g_handler_pr = g_fallback_pr = 0;
    g_handler_calls = g_fallback_calls = 0;
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(sc->entry, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a;
    seed_native(&a, n, sc);
    n_handler_pr = n_fallback_pr = 0;
    n_handler_calls = n_fallback_calls = 0;
    const int ok_n = sc->nwords == 3u
        ? vf3_native_table_getter(&a, native_handler, native_fallback)
        : sc->nwords == 1u
            ? vf3_native_table_getter_1(&a, native_handler, native_fallback)
            : vf3_native_table_getter_0(&a, native_handler, native_fallback);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 4, 5, 6, 7, 14, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    if (n_handler_calls != g_handler_calls ||
        n_fallback_calls != g_fallback_calls ||
        n_handler_pr != g_handler_pr ||
        n_fallback_pr != g_fallback_pr) {
        fprintf(stderr, "  callbacks: handler %d/%d pr %08x/%08x, "
                        "fallback %d/%d pr %08x/%08x\n",
                n_handler_calls, g_handler_calls, n_handler_pr, g_handler_pr,
                n_fallback_calls, g_fallback_calls, n_fallback_pr, g_fallback_pr);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  answer = %u, handler pr = %08x\n", a.r[0], n_handler_pr);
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
