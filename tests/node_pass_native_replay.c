/* Differential replay of the native node pass (0x8C0A76EC) against the
 * retained generated translation.  All six calls are callback doubles. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "node_pass.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_SETUP 0x0c0a7824u
#define G_SCENE_ARG 0x0c0a7828u
#define G_SCENE 0x0c0a782cu
#define G_PASS 0x0c0a7830u
#define G_KIND_MASK 0x0c0a7834u
#define G_KIND_FN 0x0c0a7838u
#define G_SCALED 0x0c0a783cu
#define G_TAIL 0x0c0a7840u
#define SETUP_FN 0x8c03c4f0u
#define SCENE_FN 0x8c03c1c0u
#define PASS_FN 0x8c03e8c0u
#define SCALED_FN 0x8c055ba0u
#define KIND_FN 0x8c055be0u
#define TAIL_FN 0x0c03c4a0u
#define NODE 0x0C200000u
#define REC 0x0C200100u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c0a7800u

struct scenario {
    const char *name;
    uint32_t record;
    float scale;
};

static const struct scenario scenarios[] = {
    { "closed node", 0x00000001u, 0.5f },
    { "zero record", 0u, 0.5f },
    { "scaled", REC, 0.5f },
    { "kinded", REC | 0x01000000u, 1.5f },
    { "plain", REC, 1.5f },
};

static const struct scenario *current;
static int g_calls[6], n_calls[6];
static uint32_t g_pr[6], n_pr[6], g_arg[6], n_arg[6];
static const uint32_t fns[6] = {
    SETUP_FN, SCENE_FN, PASS_FN, SCALED_FN, KIND_FN, TAIL_FN
};

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int slot_of(uint32_t entry)
{
    const uint32_t m = entry & 0x1fffffffu;
    for (int i = 0; i < 6; ++i) if (m == (fns[i] & 0x1fffffffu)) return i;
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
static int n_scene(vf3_native_aim *a) { return native_cb(a, 1); }
static int n_pass(vf3_native_aim *a) { return native_cb(a, 2); }
static int n_scaled(vf3_native_aim *a) { return native_cb(a, 3); }
static int n_kinded(vf3_native_aim *a) { return native_cb(a, 4); }
static int n_tail(vf3_native_aim *a) { return native_cb(a, 5); }

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_SETUP, SETUP_FN);
    w32(ram, G_SCENE_ARG, 0x0c2a5f60u);
    w32(ram, G_SCENE, SCENE_FN);
    w32(ram, G_PASS, PASS_FN);
    w32(ram, G_KIND_MASK, 0x0f000000u);
    w32(ram, G_KIND_FN, KIND_FN);
    w32(ram, G_SCALED, SCALED_FN);
    w32(ram, G_TAIL, TAIL_FN);
    w32(ram, NODE + 4u, sc->record);
    w32(ram, REC, 0x12345678u);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = NODE;
    s->v[8] = 0x88u; s->v[9] = 0x99u; s->v[10] = 0xaau; s->v[11] = 0xbbu;
    s->v[12] = 0xccu; s->v[13] = 0xddu; s->v[14] = 0xeeu;
    s->v[15] = SP0; s->v[16] = RETURN_PC;
    s->v[17] = 0x60000001u; s->v[18] = 0x00040001u;
    uint32_t fb; memcpy(&fb, &sc->scale, 4);
    s->v[21 + 4] = fb;  /* FR4 */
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
    a->r[4] = NODE;
    a->r[8] = 0x88u; a->r[9] = 0x99u; a->r[10] = 0xaau; a->r[11] = 0xbbu;
    a->r[12] = 0xccu; a->r[13] = 0xddu; a->r[14] = 0xeeu; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
    for (unsigned i = 0; i < 16; ++i) {
        uint32_t bits = 0x76543210u + 21u + i;
        memcpy(&a->fr[i], &bits, 4);
    }
    a->fr[4] = sc->scale;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g, sc);
    memset(g_calls, 0, sizeof g_calls); memset(g_pr, 0, sizeof g_pr);
    memset(g_arg, 0, sizeof g_arg);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c0a76ecu, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n, sc);
    memset(n_calls, 0, sizeof n_calls); memset(n_pr, 0, sizeof n_pr);
    memset(n_arg, 0, sizeof n_arg);
    const int ok_n = vf3_native_node_pass(&a, n_setup, n_scene, n_pass,
                                          n_scaled, n_kinded, n_tail);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    for (unsigned i = 0; i < 16; ++i) {
        uint32_t nb; memcpy(&nb, &a.fr[i], 4);
        if (nb != gs.v[21 + i]) {
            fprintf(stderr, "  FR%d: native %08x generated %08x\n",
                    i, nb, gs.v[21 + i]); bad++;
        }
    }
    if (memcmp(n_calls, g_calls, sizeof g_calls) != 0 ||
        memcmp(n_pr, g_pr, sizeof g_pr) != 0 ||
        memcmp(n_arg, g_arg, sizeof g_arg) != 0) {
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
