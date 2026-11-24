/* Differential replay of the native task scheduler (0x8C09616A) against the
 * retained generated translation.  Each handler is a callback double. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "task_sched.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_COUNT 0x0c0961f0u
#define G_TABLE 0x0c0961e0u
#define COUNT_CELL 0x0C200000u
#define TABLE 0x0C200100u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c096300u
#define MAX_CALLS 32u

struct scenario {
    const char *name;
    uint32_t flags0, flags1;
    uint32_t stride;
};

static const struct scenario scenarios[] = {
    { "none enabled", 0u, 0u, 0x20u },
    { "first enabled", 1u, 0u, 0x20u },
    { "both enabled", 1u, 1u, 0x20u },
    { "zero stride", 1u, 0u, 0u },
};

static const struct scenario *current;
static int g_calls, n_calls;
static uint32_t g_args[MAX_CALLS], n_args[MAX_CALLS];
static uint32_t g_pr[MAX_CALLS], n_pr[MAX_CALLS];

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }
static uint32_t r32(const uint8_t *ram, uint32_t a)
{ uint32_t v; memcpy(&v, ram + (a - RAM_BASE), 4); return v; }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const uint32_t m = entry & 0x1fffffffu;
    if (m < 0x0c001000u || m > 0x0c001200u) return 0;
    *handled = 1;
    if (g_calls < (int)MAX_CALLS) {
        g_args[g_calls] = r32(((vf3_ram_win *)ram->wins)->data, COUNT_CELL);
        g_pr[g_calls] = s->v[16];
    }
    ++g_calls;
    s->v[0] = (uint32_t)g_calls;
    s->pc = s->v[16];
    return 1;
}

static int native_handler(vf3_native_aim *a)
{
    if (n_calls < (int)MAX_CALLS) {
        n_args[n_calls] = r32((uint8_t *)a->ram, COUNT_CELL);
        n_pr[n_calls] = a->pr;
    }
    ++n_calls;
    a->r[0] = (uint32_t)n_calls;
    return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_COUNT, COUNT_CELL);
    w32(ram, G_TABLE, TABLE);
    w32(ram, TABLE, sc->flags0);
    w32(ram, TABLE + 8u, sc->stride);
    w32(ram, TABLE + 12u, 0x0c001100u);
    const uint32_t next = TABLE + sc->stride;
    w32(ram, next, sc->flags1);
    w32(ram, next + 8u, 0x20u);
    w32(ram, next + 12u, 0x0c001101u);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[12] = 0xccccccccu; s->v[13] = 0xddddddddu; s->v[14] = 0xeeeeeeeeu;
    s->v[15] = SP0; s->v[16] = RETURN_PC;
    s->v[17] = 0x60000001u; s->v[18] = 0x00040001u;
    s->budget = 4000000u;
    memset(map, 0, sizeof *map);
    win->base = RAM_BASE; win->len = RAM_SIZE; win->data = ram;
    map->wins = win; map->n = 1;
}

static void seed_native(vf3_native_aim *a, uint8_t *ram)
{
    memset(a, 0, sizeof *a);
    a->ram = (float *)ram; a->ram_base = RAM_BASE;
    for (unsigned i = 0; i < 16; ++i) a->r[i] = 0x76543210u + i;
    a->r[12] = 0xccccccccu; a->r[13] = 0xddddddddu; a->r[14] = 0xeeeeeeeeu;
    a->r[15] = SP0; a->pr = RETURN_PC;
    a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g);
    g_calls = 0; memset(g_args, 0, sizeof g_args); memset(g_pr, 0, sizeof g_pr);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c09616au, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n);
    n_calls = 0; memset(n_args, 0, sizeof n_args); memset(n_pr, 0, sizeof n_pr);
    const int ok_n = vf3_native_task_sched(&a, native_handler);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 4, 12, 13, 14, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    if (n_calls != g_calls ||
        memcmp(n_args, g_args, sizeof g_args) != 0 ||
        memcmp(n_pr, g_pr, sizeof g_pr) != 0) {
        fprintf(stderr, "  callback view: calls %d/%d first args %08x/%08x\n",
                n_calls, g_calls, n_args[0], g_args[0]); bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  calls=%d\n", n_calls);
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
