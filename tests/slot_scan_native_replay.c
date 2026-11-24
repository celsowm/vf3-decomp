/* Differential replay of the native slot scan (0x8C0CC4DC) against the
 * retained generated translation.  All five calls are callback doubles. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "slot_scan.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_OFFSET 0x0c0cc540u
#define SETUP1_FN 0x8c001111u
#define SETUP2_FN 0x8c001222u
#define SLOT_FN 0x8c001333u
#define ARG_FN 0x8c001444u
#define TAIL_FN 0x0c03c4a0u
#define OBJ 0x0C200000u
#define SLOTS 0x0C200400u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c0cc600u

struct scenario {
    const char *name;
    uint32_t count;
    int16_t offset;
    uint16_t active[3];
    int16_t arg[3];
};

static const struct scenario scenarios[] = {
    { "empty", 0u, 0x0400, { 1u, 1u, 1u }, { 7, 8, 9 } },
    { "two active", 2u, 0x0400, { 1u, 1u, 1u }, { 7, 8, 9 } },
    { "one active", 3u, 0x0400, { 1u, 0u, 1u }, { 7, 8, 9 } },
    { "relocated slots", 2u, 0x0500, { 1u, 1u, 1u }, { 5, 6, 7 } },
};

static const struct scenario *current;
static int g_calls[5], n_calls[5];
static uint32_t g_pr[5], n_pr[5], g_arg[5][4], n_arg[5][4];
static const uint32_t fns[5] = { SETUP1_FN, SETUP2_FN, SLOT_FN, ARG_FN, TAIL_FN };

static void w16(uint8_t *ram, uint32_t a, uint16_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 2); }
static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int slot_of(uint32_t entry)
{
    const uint32_t m = entry & 0x1fffffffu;
    for (int i = 0; i < 5; ++i) if (m == (fns[i] & 0x1fffffffu)) return i;
    return -1;
}

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const int slot = slot_of(entry);
    if (slot < 0) return 0;
    *handled = 1; ++g_calls[slot];
    g_pr[slot] = s->v[16];
    g_arg[slot][0] = s->v[4]; g_arg[slot][1] = s->v[5];
    s->pc = s->v[16];
    return 1;
}

static int native_cb(vf3_native_aim *a, int slot)
{
    ++n_calls[slot]; n_pr[slot] = a->pr;
    n_arg[slot][0] = a->r[4]; n_arg[slot][1] = a->r[5];
    return 1;
}
static int n_setup1(vf3_native_aim *a) { return native_cb(a, 0); }
static int n_setup2(vf3_native_aim *a) { return native_cb(a, 1); }
static int n_slot(vf3_native_aim *a) { return native_cb(a, 2); }
static int n_argcb(vf3_native_aim *a) { return native_cb(a, 3); }
static int n_tail(vf3_native_aim *a) { return native_cb(a, 4); }

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w16(ram, G_OFFSET, (uint16_t)sc->offset);
    w32(ram, 0x0c0cc54cu, SETUP1_FN);
    w32(ram, 0x0c0cc550u, SETUP2_FN);
    w32(ram, 0x0c0cc554u, SLOT_FN);
    w32(ram, 0x0c0cc558u, ARG_FN);
    w32(ram, 0x0c0cc55cu, TAIL_FN);
    w32(ram, OBJ + 52u, sc->count);
    for (int i = 0; i < 3; ++i) {
        const uint32_t s = OBJ + (uint32_t)sc->offset + (uint32_t)i * 32u;
        w16(ram, s + 26u, sc->active[i]);
        w16(ram, s + 28u, (uint16_t)sc->arg[i]);
    }
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = OBJ;
    s->v[10] = 0xaaaaaaaau; s->v[11] = 0xbbbbbbbbu;
    s->v[12] = 0xccccccccu; s->v[13] = 0xddddddddu; s->v[14] = 0xeeeeeeeeu;
    s->v[15] = SP0; s->v[16] = RETURN_PC;
    s->v[17] = 0x60000001u; s->v[18] = 0x00040001u;
    s->budget = 4000000u;
    (void)sc;
    memset(map, 0, sizeof *map);
    win->base = RAM_BASE; win->len = RAM_SIZE; win->data = ram;
    map->wins = win; map->n = 1;
}

static void seed_native(vf3_native_aim *a, uint8_t *ram)
{
    memset(a, 0, sizeof *a);
    a->ram = (float *)ram; a->ram_base = RAM_BASE;
    for (unsigned i = 0; i < 16; ++i) a->r[i] = 0x76543210u + i;
    a->r[4] = OBJ;
    a->r[10] = 0xaaaaaaaau; a->r[11] = 0xbbbbbbbbu;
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
    seed_guest(&gs, &gmap, &gwin, g, sc);
    memset(g_calls, 0, sizeof g_calls); memset(g_pr, 0, sizeof g_pr);
    memset(g_arg, 0, sizeof g_arg);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c0cc4dcu, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n);
    memset(n_calls, 0, sizeof n_calls); memset(n_pr, 0, sizeof n_pr);
    memset(n_arg, 0, sizeof n_arg);
    const int ok_n = vf3_native_slot_scan(&a, n_setup1, n_setup2, n_slot, n_argcb, n_tail);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 4, 5, 10, 11, 12, 13, 14, 15, 16, 17 };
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
        for (int i = 0; i < 5; ++i)
            fprintf(stderr, "    %d calls %d/%d pr %08x/%08x arg %08x/%08x\n",
                    i, n_calls[i], g_calls[i], n_pr[i], g_pr[i],
                    n_arg[i][0], g_arg[i][0]);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  calls:");
    for (int i = 0; i < 5; ++i) printf(" %d", n_calls[i]);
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
