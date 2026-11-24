/* Differential replay of the native slot trampoline (0x8C0A7662) against the
 * retained generated translation.  All six calls are callback doubles. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "trampoline_a7662.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_LIMIT 0x0c0a76beu
#define G_TABLE 0x0c0a76c0u
#define TBL 0x0C200000u
#define NODE 0x0C200100u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c0a7800u
#define FNS_BASE 0x8c001100u

static const int16_t limits[] = { 20, 20, 20, 20, 20, 20 };
static int g_calls[6], n_calls[6];
static uint32_t g_pr[6], n_pr[6], g_arg[6], n_arg[6];
static uint32_t g_last_pr, n_last_pr;

struct scenario {
    const char *name;
    uint32_t index;
    uint32_t slot;
    uint32_t node_word;
    uint32_t mask;
};

static const struct scenario scenarios[] = {
    { "index past limit", 25u, NODE, 1u, 0u },
    { "null slot", 1u, 0u, 1u, 0u },
    { "sentinel slot", 1u, 0xffffffffu, 1u, 0u },
    { "node call", 1u, NODE, 1u, 0u },
    { "kind + masked", 2u, NODE, 0u, 0x0c200100u },
    { "kind no mask", 3u, NODE, 0u, 0u },
};

static const struct scenario *current;

static void w16(uint8_t *ram, uint32_t a, uint16_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 2); }
static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int slot_of(uint32_t entry, int n)
{
    const uint32_t m = entry & 0x1fffffffu;
    for (int i = 0; i < n; ++i)
        if (m == ((FNS_BASE + (uint32_t)i * 0x11u) & 0x1fffffffu)) return i;
    return -1;
}

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    int slot = slot_of(entry, 6);
    if ((entry & 0x1fffffffu) == 0x0c03c4a0u) slot = 5;
    if (slot < 0) return 0;
    *handled = 1; ++g_calls[slot];
    g_pr[slot] = s->v[16]; g_arg[slot] = s->v[4];
    if (slot == 5) g_last_pr = s->v[16];
    s->pc = s->v[16];
    return 1;
}

static int native_cb(vf3_native_aim *a, int slot)
{
    ++n_calls[slot]; n_pr[slot] = a->pr; n_arg[slot] = a->r[4]; return 1;
}
static int n1(vf3_native_aim *a) { return native_cb(a, 0); }
static int n2(vf3_native_aim *a) { return native_cb(a, 1); }
static int n3(vf3_native_aim *a) { return native_cb(a, 2); }
static int n4(vf3_native_aim *a) { return native_cb(a, 3); }
static int n5(vf3_native_aim *a) { return native_cb(a, 4); }
static int n6(vf3_native_aim *a) { ++n_calls[5]; n_pr[5] = a->pr; n_arg[5] = a->r[4]; n_last_pr = a->pr; return 1; }

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w16(ram, G_LIMIT, 20u);
    w32(ram, G_TABLE, TBL);
    w32(ram, 0x0c0a76c4u, FNS_BASE);                    /* setup1 */
    w32(ram, 0x0c0a76ccu, FNS_BASE + 0x11u);            /* setup2 */
    w32(ram, 0x0c0a76e0u, FNS_BASE + 0x22u);            /* node call */
    w32(ram, 0x0c0a76d4u, FNS_BASE + 0x33u);            /* kind call */
    w32(ram, 0x0c0a76e8u, FNS_BASE + 0x44u);            /* masked call */
    w32(ram, 0x0c0a76dcu, FNS_BASE + 0x55u);            /* tail */
    w32(ram, 0x0c0a76e4u, sc->mask);
    w32(ram, 0x0c0a76c8u, 0x77777777u);
    w32(ram, TBL + sc->index * 4u, sc->slot);
    w32(ram, NODE + 4u, sc->node_word);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = sc->index; s->v[14] = 0xeeu;
    s->v[15] = SP0; s->v[16] = RETURN_PC;
    s->v[17] = 0x60000001u; s->v[18] = 0x00040001u;
    s->budget = 4000000u;
    memset(map, 0, sizeof *map);
    win->base = RAM_BASE; win->len = RAM_SIZE; win->data = ram;
    map->wins = win; map->n = 1;
}

static void seed_native(vf3_native_aim *a, uint8_t *ram, const struct scenario *sc)
{
    memset(a, 0, sizeof *a);
    a->ram = (float *)ram; a->ram_base = RAM_BASE;
    for (unsigned i = 0; i < 16; ++i) a->r[i] = 0x76543210u + i;
    a->r[4] = sc->index; a->r[14] = 0xeeu; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g, sc);
    memset(g_calls, 0, sizeof g_calls); memset(g_pr, 0, sizeof g_pr);
    memset(g_arg, 0, sizeof g_arg); g_last_pr = 0;
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c0a7662u, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n, sc);
    memset(n_calls, 0, sizeof n_calls); memset(n_pr, 0, sizeof n_pr);
    memset(n_arg, 0, sizeof n_arg); n_last_pr = 0;
    const int ok_n = vf3_native_trampoline_a7662(&a, n1, n2, n3, n4, n5, n6);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 4, 14, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    if (memcmp(n_calls, g_calls, sizeof g_calls) != 0 ||
        memcmp(n_pr, g_pr, sizeof g_pr) != 0 ||
        memcmp(n_arg, g_arg, sizeof g_arg) != 0 ||
        n_last_pr != g_last_pr) {
        fprintf(stderr, "  callback view:\n");
        for (int i = 0; i < 6; ++i)
            fprintf(stderr, "    %d calls %d/%d pr %08x/%08x arg %08x/%08x\n",
                    i, n_calls[i], g_calls[i], n_pr[i], g_pr[i],
                    n_arg[i], g_arg[i]);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  calls:");
    for (int i = 0; i < 6; ++i) printf(" %d", n_calls[i]);
    printf("\n");
    free(g); free(n);
    return bad;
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
