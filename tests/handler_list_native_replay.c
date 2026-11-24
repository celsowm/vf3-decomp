/* Differential replay of the native handler list (0x8C0B1B2E) against the
 * retained generated translation.  The dynamic handlers are callback doubles
 * recording the argument and continuation they receive. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "handler_list.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_TABLE 0x0c0b1b78u
#define BASE_TABLE 0x0C200000u
#define SUB_TABLE 0x0C200100u
#define HANDLER_A 0x8c001111u
#define HANDLER_B 0x8c001222u
#define ARG 0x12345678u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c0b1c00u

struct scenario {
    const char *name;
    uint32_t index;
    int handlers;                 /* number of non-null handlers in the sub-table */
};

static const struct scenario scenarios[] = {
    { "empty", 0u, 0 },
    { "one", 0u, 1 },
    { "two", 0u, 2 },
    { "index two", 2u, 2 },
    { "clamped index", 40u, 1 },
};

static const struct scenario *current;
static int g_calls, n_calls;
static uint32_t g_args[4], n_args[4], g_pr[4], n_pr[4];

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const uint32_t m = entry & 0x1fffffffu;
    if (m != (HANDLER_A & 0x1fffffffu) && m != (HANDLER_B & 0x1fffffffu))
        return 0;
    *handled = 1;
    const int i = g_calls++;
    if (i < 4) { g_args[i] = s->v[4]; g_pr[i] = s->v[16]; }
    s->pc = s->v[16];
    return 1;
}

static int native_handler(vf3_native_aim *a)
{
    const int i = n_calls++;
    if (i < 4) { n_args[i] = a->r[4]; n_pr[i] = a->pr; }
    return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_TABLE, BASE_TABLE);
    for (uint32_t i = 0; i < 18u; ++i)
        w32(ram, BASE_TABLE + i * 4u, SUB_TABLE);
    for (int i = 0; i < sc->handlers; ++i)
        w32(ram, SUB_TABLE + (uint32_t)i * 4u, i & 1 ? HANDLER_B : HANDLER_A);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = ARG; s->v[5] = sc->index;
    s->v[12] = 0xccu; s->v[13] = 0xddu; s->v[14] = 0xeeu;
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
    a->r[4] = ARG; a->r[5] = sc->index;
    a->r[12] = 0xccu; a->r[13] = 0xddu; a->r[14] = 0xeeu; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g, sc);
    g_calls = 0; memset(g_args, 0, sizeof g_args); memset(g_pr, 0, sizeof g_pr);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c0b1b2eu, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n, sc);
    n_calls = 0; memset(n_args, 0, sizeof n_args); memset(n_pr, 0, sizeof n_pr);
    const int ok_n = vf3_native_handler_list(&a, native_handler);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 4, 5, 6, 7, 12, 13, 14, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    if (n_calls != g_calls || memcmp(n_args, g_args, sizeof g_args) != 0 ||
        memcmp(n_pr, g_pr, sizeof g_pr) != 0) {
        fprintf(stderr, "  callback view: calls %d/%d\n", n_calls, g_calls);
        for (int i = 0; i < (n_calls > g_calls ? n_calls : g_calls) && i < 4; ++i)
            fprintf(stderr, "    %d arg %08x/%08x pr %08x/%08x\n",
                    i, n_args[i], g_args[i], n_pr[i], g_pr[i]);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  calls=%d T=%u\n", n_calls, a.sr & 1u);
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
