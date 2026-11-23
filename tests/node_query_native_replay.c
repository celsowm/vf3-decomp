/* Differential replay of the native node query (0x8C053CA4) against the
 * retained generated translation.  The two handlers are answered by callback
 * doubles which record the node and continuation they were called with. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "node_query.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_TABLE 0x0c053d44u
#define G_FIRST 0x0c053d48u
#define G_SECOND 0x0c053d4cu
#define FIRST 0x8c001111u
#define SECOND 0x8c001222u
#define TABLE_BASE 0x0C200000u     /* the pool slot holds this base directly */
#define NODE 0x0C200300u
#define STATUS 0x0C200400u
#define FLAGS 0x0C200404u
#define SP0 0x0C20FF00u

struct scenario {
    const char *name;
    uint32_t index;
    uint32_t status;
    uint32_t flags;
    uint32_t pr;
};

static const struct scenario scenarios[] = {
    { "active", 0u, 5u, 2u, 0x0c053d00u },
    { "status clear", 0u, 0u, 2u, 0x0c053d00u },
    { "flags clear", 0u, 5u, 0u, 0x0c053d00u },
    { "index three", 3u, 9u, 6u, 0x0c053d00u },
    { "0x8c mirror", 0u, 5u, 2u, 0x8c053d00u },
};

static const struct scenario *current;
static uint32_t g_first_pr, g_second_pr, g_first_node, g_second_node;
static uint32_t n_first_pr, n_second_pr, n_first_node, n_second_node;
static int g_first_calls, g_second_calls, n_first_calls, n_second_calls;

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }
static void w8(uint8_t *ram, uint32_t a, uint8_t v)
{ ram[a - RAM_BASE] = v; }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const uint32_t masked = entry & 0x1fffffffu;
    if (masked == (FIRST & 0x1fffffffu)) {
        *handled = 1; ++g_first_calls;
        g_first_pr = s->v[16]; g_first_node = s->v[4]; s->v[0] = STATUS;
    } else if (masked == (SECOND & 0x1fffffffu)) {
        *handled = 1; ++g_second_calls;
        g_second_pr = s->v[16]; g_second_node = s->v[4]; s->v[0] = FLAGS;
    } else {
        return 0;
    }
    s->pc = s->v[16];
    return 1;
}

static int native_first(vf3_native_aim *a, uint32_t node)
{
    ++n_first_calls; n_first_pr = a->pr; n_first_node = node;
    a->r[0] = STATUS; return 1;
}
static int native_second(vf3_native_aim *a, uint32_t node)
{
    ++n_second_calls; n_second_pr = a->pr; n_second_node = node;
    a->r[0] = FLAGS; return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_TABLE, TABLE_BASE);
    w32(ram, TABLE_BASE + sc->index * 4u, NODE);
    w32(ram, G_FIRST, FIRST);
    w32(ram, G_SECOND, SECOND);
    w8(ram, STATUS, (uint8_t)sc->status);
    w32(ram, FLAGS, sc->flags);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = sc->index;
    s->v[14] = 0x11223344u;
    s->v[15] = SP0;
    s->v[16] = sc->pr;
    s->v[17] = 0x60000001u;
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
    a->r[4] = sc->index;
    a->r[14] = 0x11223344u;
    a->r[15] = SP0;
    a->pr = sc->pr;
    a->sr = 0x60000001u;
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
    g_first_pr = g_second_pr = g_first_node = g_second_node = 0;
    g_first_calls = g_second_calls = 0;
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c053ca4u, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a;
    seed_native(&a, n, sc);
    n_first_pr = n_second_pr = n_first_node = n_second_node = 0;
    n_first_calls = n_second_calls = 0;
    const int ok_n = vf3_native_node_query(&a, native_first, native_second);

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
    if (n_first_calls != g_first_calls || n_second_calls != g_second_calls ||
        n_first_pr != g_first_pr || n_second_pr != g_second_pr ||
        n_first_node != g_first_node || n_second_node != g_second_node) {
        fprintf(stderr, "  callbacks: first %d/%d pr %08x/%08x node %08x/%08x; "
                        "second %d/%d pr %08x/%08x node %08x/%08x\n",
                n_first_calls, g_first_calls, n_first_pr, g_first_pr,
                n_first_node, g_first_node, n_second_calls, g_second_calls,
                n_second_pr, g_second_pr, n_second_node, g_second_node);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  answer = %u\n", a.r[0]);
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
