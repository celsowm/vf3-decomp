/* Differential replay of the native slot pass (0x8C0A756C) against the
 * retained generated translation.  The pass setup, scene setup, optional
 * record pass and tail transfer are callback doubles. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "slot_pass.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_LIMIT 0x0c0a75b2u
#define G_SLOTS 0x0c0a75e8u
#define G_SETUP 0x0c0a75ecu
#define G_SCENE 0x0c0a75f0u
#define G_SCENE_CALL 0x0c0a75f4u
#define G_RECORD_CALL 0x0c0a75f8u
#define G_TAIL 0x0c0a75fcu
#define SETUP_FN 0x8c03c4f0u
#define SCENE_FN 0x8c03c1c0u
#define RECORD_FN 0x8c03ffd0u
#define TAIL_FN 0x0c03c4a0u
#define SLOT_TABLE 0x0C200000u
#define REC 0x0C200100u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c0a7600u

struct scenario {
    const char *name;
    uint32_t index;
    uint32_t slot;
    uint32_t rec_word;
};

static const struct scenario scenarios[] = {
    { "index at limit", 0x10A4u, REC, 3u },
    { "empty slot", 0u, 0u, 3u },
    { "sentinel slot", 2u, 0xffffffffu, 3u },
    { "full pass", 1u, REC, 3u },
    { "record bit clear", 1u, REC, 2u },
};

static const struct scenario *current;
static int g_setup, g_scene, g_record, g_tail;
static int n_setup, n_scene, n_record, n_tail;
static uint32_t g_setup_r4, g_scene_r4, g_record_r4, g_tail_pr;
static uint32_t n_setup_r4, n_scene_r4, n_record_r4, n_tail_pr;

static void w16(uint8_t *ram, uint32_t a, uint16_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 2); }
static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const uint32_t masked = entry & 0x1fffffffu;
    if (masked == (SETUP_FN & 0x1fffffffu)) {
        *handled = 1; ++g_setup; g_setup_r4 = s->v[4];
    } else if (masked == (SCENE_FN & 0x1fffffffu)) {
        *handled = 1; ++g_scene; g_scene_r4 = s->v[4];
    } else if (masked == (RECORD_FN & 0x1fffffffu)) {
        *handled = 1; ++g_record; g_record_r4 = s->v[4];
    } else if (masked == (TAIL_FN & 0x1fffffffu)) {
        *handled = 1; ++g_tail; g_tail_pr = s->v[16];
    } else return 0;
    s->pc = s->v[16];
    return 1;
}

static int native_setup(vf3_native_aim *a)
{ ++n_setup; n_setup_r4 = a->r[4]; return 1; }
static int native_scene(vf3_native_aim *a)
{ ++n_scene; n_scene_r4 = a->r[4]; return 1; }
static int native_record(vf3_native_aim *a)
{ ++n_record; n_record_r4 = a->r[4]; return 1; }
static int native_tail(vf3_native_aim *a)
{ ++n_tail; n_tail_pr = a->pr; return 1; }

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w16(ram, G_LIMIT, 0x10A4u);
    w32(ram, G_SLOTS, SLOT_TABLE);
    w32(ram, SLOT_TABLE + (sc->index & 0xffu) * 4u, sc->slot);
    w32(ram, G_SETUP, SETUP_FN);
    w32(ram, G_SCENE, 0x0c2a5f60u);
    w32(ram, G_SCENE_CALL, SCENE_FN);
    w32(ram, G_RECORD_CALL, RECORD_FN);
    w32(ram, G_TAIL, TAIL_FN);
    w32(ram, REC + 4u, sc->rec_word);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = sc->index; s->v[14] = 0x44444444u;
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
    a->r[4] = sc->index; a->r[14] = 0x44444444u; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g, sc);
    g_setup = g_scene = g_record = g_tail = 0;
    g_setup_r4 = g_scene_r4 = g_record_r4 = g_tail_pr = 0;
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c0a756cu, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n, sc);
    n_setup = n_scene = n_record = n_tail = 0;
    n_setup_r4 = n_scene_r4 = n_record_r4 = n_tail_pr = 0;
    const int ok_n = vf3_native_slot_pass(&a, native_setup, native_scene,
                                          native_record, native_tail);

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
    if (n_setup != g_setup || n_scene != g_scene ||
        n_record != g_record || n_tail != g_tail ||
        n_setup_r4 != g_setup_r4 || n_scene_r4 != g_scene_r4 ||
        n_record_r4 != g_record_r4 || n_tail_pr != g_tail_pr) {
        fprintf(stderr, "  callback view: setup %d/%d r4 %08x/%08x "
                        "scene %d/%d r4 %08x/%08x record %d/%d r4 %08x/%08x "
                        "tail %d/%d pr %08x/%08x\n",
                n_setup, g_setup, n_setup_r4, g_setup_r4,
                n_scene, g_scene, n_scene_r4, g_scene_r4,
                n_record, g_record, n_record_r4, g_record_r4,
                n_tail, g_tail, n_tail_pr, g_tail_pr);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  callbacks: setup=%d scene=%d record=%d tail=%d\n",
           n_setup, n_scene, n_record, n_tail);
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
