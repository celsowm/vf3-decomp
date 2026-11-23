/* Differential replay of the native node handler call (0x8C0AB870) against
 * the retained generated translation.  The dynamic handler is answered by a
 * callback double which records the frame pointer, the object argument and
 * the continuation it was called with. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "node_handler.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_OFFSET 0x0c0ab990u
#define G_TABLE 0x0c0ab9a0u
#define OBJECT 0x0C200000u
#define NODE 0x0C200100u
#define TABLE_BASE 0x0C200200u
#define HANDLER1 0x8c001111u
#define HANDLER2 0x8c001222u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c0ab900u

struct scenario {
    const char *name;
    uint32_t index;
    int16_t offset;
    uint32_t answer;
};

static const struct scenario scenarios[] = {
    { "handler zero", 0u, 8, 11u },
    { "handler one", 1u, 8, 22u },
    { "negative float offset", 1u, -4, 33u },
    { "handler zero, second answer", 0u, 16, 44u },
};

static const struct scenario *current;
static uint32_t g_target, g_r4, g_r5, g_pr;
static uint32_t n_target, n_r4, n_r5, n_pr;
static int g_calls, n_calls;

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }
static void w16(uint8_t *ram, uint32_t a, uint16_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 2); }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const uint32_t masked = entry & 0x1fffffffu;
    if (masked != (HANDLER1 & 0x1fffffffu) &&
        masked != (HANDLER2 & 0x1fffffffu)) return 0;
    *handled = 1; ++g_calls;
    g_target = entry; g_r4 = s->v[4]; g_r5 = s->v[5]; g_pr = s->v[16];
    s->v[0] = current->answer;
    s->pc = s->v[16];
    return 1;
}

static int native_handler(vf3_native_aim *a, uint32_t target)
{
    ++n_calls; n_target = target; n_r4 = a->r[4]; n_r5 = a->r[5]; n_pr = a->pr;
    a->r[0] = current->answer;
    return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w16(ram, G_OFFSET, (uint16_t)sc->offset);
    w32(ram, G_TABLE, TABLE_BASE);
    w32(ram, TABLE_BASE, HANDLER1);
    w32(ram, TABLE_BASE + 4u, HANDLER2);
    w32(ram, OBJECT, 0x11111111u);
    const float f = 1.5f;
    uint32_t fb; memcpy(&fb, &f, 4);
    w32(ram, (uint32_t)((int32_t)OBJECT + sc->offset), fb);
    w32(ram, NODE, 0x22222222u);
    w32(ram, NODE + 4u, sc->index);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = OBJECT;
    s->v[6] = NODE;
    s->v[15] = SP0;
    s->v[16] = RETURN_PC;
    s->v[17] = 0x60000000u;
    s->v[18] = 0x00040001u;
    s->budget = 4000000u;
    memset(map, 0, sizeof *map);
    win->base = RAM_BASE; win->len = RAM_SIZE; win->data = ram;
    map->wins = win; map->n = 1;
}

static void seed_native(vf3_native_aim *a, uint8_t *ram)
{
    memset(a, 0, sizeof *a);
    a->ram = (float *)ram;
    a->ram_base = RAM_BASE;
    for (unsigned i = 0; i < 16; ++i) a->r[i] = 0x76543210u + i;
    a->r[4] = OBJECT;
    a->r[6] = NODE;
    a->r[15] = SP0;
    a->pr = RETURN_PC;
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
    seed_guest(&gs, &gmap, &gwin, g);
    g_target = g_r4 = g_r5 = g_pr = 0; g_calls = 0;
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c0ab870u, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a;
    seed_native(&a, n);
    n_target = n_r4 = n_r5 = n_pr = 0; n_calls = 0;
    const int ok_n = vf3_native_node_handler(&a, native_handler);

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
    if (n_calls != g_calls || (n_target & 0x1fffffffu) != (g_target & 0x1fffffffu)
        || n_r4 != g_r4 || n_r5 != g_r5 || n_pr != g_pr) {
        fprintf(stderr, "  callback: target %08x/%08x r4 %08x/%08x "
                        "r5 %08x/%08x pr %08x/%08x calls %d/%d\n",
                n_target, g_target, n_r4, g_r4, n_r5, g_r5, n_pr, g_pr,
                n_calls, g_calls);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  answer = %u, frame = %08x\n", a.r[0], n_r5 - 4u);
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
