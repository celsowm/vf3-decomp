/* Differential replay of the native slot sequencer (0x8C0A7750) against the
 * retained generated translation.  All four calls are callback doubles. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "scene_slot.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_SETUP 0x0c0a7824u
#define G_SECOND 0x0c0a7844u
#define G_TAIL 0x0c0a7840u
#define SETUP_FN 0x8c001111u
#define SECOND_FN 0x8c001222u
#define HOOK_FN 0x8c0a7662u
#define TAIL_FN 0x0c03c4a0u
#define SP0 0x0C20FF00u
#define RETURN_PC_8C 0x8c0a7800u
#define RETURN_PC_0C 0x0c0a7800u

static const struct scenario {
    const char *name;
    uint32_t pr;
    uint32_t arg;
} scenarios[] = {
    { "8c mirror", RETURN_PC_8C, 0x12345678u },
    { "0c mirror", RETURN_PC_0C, 0x23456789u },
};

static const struct scenario *current;
static int g_calls[4], n_calls[4];
static uint32_t g_pr[4], n_pr[4], g_arg[4], n_arg[4];
static const uint32_t fns[4] = { SETUP_FN, SECOND_FN, HOOK_FN, TAIL_FN };

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int slot_of(uint32_t entry)
{
    const uint32_t m = entry & 0x1fffffffu;
    for (int i = 0; i < 4; ++i) if (m == (fns[i] & 0x1fffffffu)) return i;
    return -1;
}

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const int slot = slot_of(entry);
    if (slot < 0) return 0;
    *handled = 1; ++g_calls[slot];
    g_pr[slot] = s->v[16]; g_arg[slot] = s->v[4];
    s->pc = s->v[16];
    return 1;
}

static int native_cb(vf3_native_aim *a, int slot)
{
    ++n_calls[slot]; n_pr[slot] = a->pr; n_arg[slot] = a->r[4]; return 1;
}
static int n_setup(vf3_native_aim *a) { return native_cb(a, 0); }
static int n_second(vf3_native_aim *a) { return native_cb(a, 1); }
static int n_hook(vf3_native_aim *a) { return native_cb(a, 2); }
static int n_tail(vf3_native_aim *a) { return native_cb(a, 3); }

static uint8_t *seed(void)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_SETUP, SETUP_FN);
    w32(ram, G_SECOND, SECOND_FN);
    w32(ram, G_TAIL, TAIL_FN);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = sc->arg; s->v[14] = 0xeeu;
    s->v[15] = SP0; s->v[16] = sc->pr;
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
    a->r[4] = sc->arg; a->r[14] = 0xeeu; a->r[15] = SP0;
    a->pr = sc->pr; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(), *n = seed();
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g, sc);
    memset(g_calls, 0, sizeof g_calls); memset(g_pr, 0, sizeof g_pr);
    memset(g_arg, 0, sizeof g_arg);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c0a7750u, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n, sc);
    memset(n_calls, 0, sizeof n_calls); memset(n_pr, 0, sizeof n_pr);
    memset(n_arg, 0, sizeof n_arg);
    const int ok_n = vf3_native_scene_slot(&a, n_setup, n_second, n_hook, n_tail);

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
    if (memcmp(n_calls, g_calls, sizeof g_calls) != 0 ||
        memcmp(n_pr, g_pr, sizeof g_pr) != 0 ||
        memcmp(n_arg, g_arg, sizeof g_arg) != 0) {
        fprintf(stderr, "  callback view:\n");
        for (int i = 0; i < 4; ++i)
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
    for (int i = 0; i < 4; ++i) printf(" %d", n_calls[i]);
    printf("\n");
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
