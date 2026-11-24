/* Differential replay of the native fight tick driver (0x8C055BE0) against
 * the retained generated translation.  All seven calls are callback doubles. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "fight_tick_driver.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_MODE 0x0c055c60u
#define G_SELECT 0x0c055d24u
#define G_FLOAT_STEP 0x0c055d2cu
#define G_CELL_A 0x0c055d34u
#define G_CELL_B 0x0c055d38u
#define G_POP 0x0c055d28u
#define G_SUBMIT 0x0c055c64u
#define MODE_CELL 0x0C200000u
#define GBR_BASE 0x0C200100u
#define OBJ 0x0C200200u
#define CELL_A 0x0C200300u
#define CELL_B 0x0C200304u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c055e00u
#define FNS 0x8c001100u

static const uint32_t mode_values[] = { 0u, 1u, 0xffu };
static int g_calls[6], n_calls[6];
static uint32_t g_pr[6], n_pr[6], g_arg[6], n_arg[6];
static uint32_t g_flag[6], n_flag[6];

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }
static uint32_t r32(const uint8_t *ram, uint32_t a)
{ uint32_t v; memcpy(&v, ram + (a - RAM_BASE), 4); return v; }

static int slot_of(uint32_t entry)
{
    const uint32_t m = entry & 0x1fffffffu;
    if (m == (FNS & 0x1fffffffu)) return 0;
    if (m == ((FNS + 0x11u) & 0x1fffffffu)) return 1;
    if (m == ((FNS + 0x22u) & 0x1fffffffu)) return 2;
    if (m == ((FNS + 0x33u) & 0x1fffffffu)) return 3;
    if (m == 0x0c03c4a0u) return 4;
    if (m == 0x0c055646u) return 5;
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
    g_flag[slot] = r32(((vf3_ram_win *)ram->wins)->data, GBR_BASE + 68u);
    s->pc = s->v[16];
    return 1;
}

static int native_cb(vf3_native_aim *a, int slot)
{
    ++n_calls[slot]; n_pr[slot] = a->pr; n_arg[slot] = a->r[4];
    n_flag[slot] = r32((uint8_t *)a->ram, GBR_BASE + 68u); return 1;
}
static int n1(vf3_native_aim *a) { return native_cb(a, 0); }
static int n2(vf3_native_aim *a) { return native_cb(a, 1); }
static int n3(vf3_native_aim *a) { return native_cb(a, 2); }
static int n4(vf3_native_aim *a) { return native_cb(a, 3); }
static int n5(vf3_native_aim *a) { return native_cb(a, 4); }
static int n6(vf3_native_aim *a) { return native_cb(a, 5); }

static uint8_t *seed(void)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_MODE, MODE_CELL);
    w32(ram, G_SELECT, FNS);
    w32(ram, G_FLOAT_STEP, FNS + 0x22u);
    w32(ram, G_CELL_A, CELL_A);
    w32(ram, G_CELL_B, CELL_B);
    w32(ram, G_POP, 0x0c03c4a0u);
    w32(ram, G_SUBMIT, 0x0c055646u);
    w32(ram, GBR_BASE + 20u, FNS + 0x11u);
    w32(ram, GBR_BASE + 16u, FNS + 0x33u);
    w32(ram, GBR_BASE + 44u, 0x44444444u);
    w32(ram, GBR_BASE + 48u, 0x48484848u);
    w32(ram, GBR_BASE + 60u, 0x60606060u);
    w32(ram, GBR_BASE + 56u, 0x56565656u);
    w32(ram, OBJ + 4u, 0x11111111u);
    w32(ram, OBJ + 8u, 0x22222222u);
    w32(ram, CELL_A, 0x3f800000u);
    w32(ram, CELL_B, 0x40000000u);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = OBJ;
    s->v[15] = SP0; s->v[16] = RETURN_PC;
    s->gbr = GBR_BASE; s->gbr_known = 1;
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
    a->r[4] = OBJ; a->r[15] = SP0;
    for (unsigned i = 0; i < 16; ++i) {
        uint32_t bits = 0x76543210u + 21u + i;
        memcpy(&a->fr[i], &bits, 4);
    }
    a->gbr = GBR_BASE;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(uint32_t mode)
{
    uint8_t *g = seed(), *n = seed();
    w32(g, MODE_CELL, mode); w32(n, MODE_CELL, mode);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g);
    memset(g_calls, 0, sizeof g_calls); memset(g_pr, 0, sizeof g_pr);
    memset(g_arg, 0, sizeof g_arg);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c055be0u, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n);
    memset(n_calls, 0, sizeof n_calls); memset(n_pr, 0, sizeof n_pr);
    memset(n_arg, 0, sizeof n_arg);
    const int ok_n = vf3_native_fight_tick_driver(&a, n1, n2, n3, n4, n5, n6);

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
    for (unsigned i = 0; i < 16; ++i) {
        uint32_t nb, gb;
        memcpy(&nb, &a.fr[i], 4);
        memcpy(&gb, &gs.v[21 + i], 4);
        if (nb != gb) {
            fprintf(stderr, "  FR%d: native %08x generated %08x\n", i, nb, gb); bad++;
        }
    }
    if (memcmp(n_calls, g_calls, sizeof g_calls) != 0 ||
        memcmp(n_pr, g_pr, sizeof g_pr) != 0 ||
        memcmp(n_arg, g_arg, sizeof g_arg) != 0 ||
        memcmp(n_flag, g_flag, sizeof g_flag) != 0) {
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
    free(g); free(n);
    return bad;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    int bad = 0;
    for (unsigned i = 0; i < sizeof mode_values / sizeof mode_values[0]; ++i)
        bad += compare_one(mode_values[i]);
    printf("%s: %d/%d cases\n", bad ? "FAIL" : "PASS",
           (int)(sizeof mode_values / sizeof mode_values[0]) - bad,
           (int)(sizeof mode_values / sizeof mode_values[0]));
    return bad ? 1 : 0;
}
