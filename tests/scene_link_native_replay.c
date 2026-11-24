/* Differential replay of the native scene link (0x8C0B1A46) against the
 * retained generated translation.  All five calls are callback doubles. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "scene_link.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_SETUP 0x0c0b1abcu
#define G_PASS 0x0c0b1ab0u
#define G_HOOK 0x0c0b1ac0u
#define G_NODE_PASS 0x0c0b1b70u
#define G_CLOSE 0x0c0b1b74u
#define OFF5 0x0c0b1aa2u
#define OFF9 0x0c0b1aa4u
#define OFF14 0x0c0b1aa6u
#define OFF17 0x0c0b1aa8u
#define SETUP_FN 0x8c001111u
#define PASS_FN 0x8c001222u
#define FIELD_FN 0x8c001333u
#define NODE_PASS_FN 0x8c001444u
#define CLOSE_FN 0x8c001555u
#define OBJ 0x0C200000u
#define NODE 0x0C200100u
#define NODE2 0x0C200400u
#define CURSOR 0x0C200200u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c0b1c00u

struct scenario {
    const char *name;
    uint32_t mode;
    uint32_t node_record;
    int16_t off5, off9, off14, off17;
};

static const struct scenario scenarios[] = {
    { "mode 1", 1u, 0u, 0x80, 0x90, 0xa4, 0xb0 },
    { "mode 5", 5u, 0u, 0x82, 0x90, 0xa4, 0xb0 },
    { "mode 9", 9u, 0u, 0x80, 0x92, 0xa4, 0xb0 },
    { "mode 11 with link", 11u, 0u, 0x80, 0x90, 0xa4, 0xb0 },
    { "mode 13", 13u, 0u, 0x80, 0x90, 0xa4, 0xb0 },
    { "mode 14", 14u, 0u, 0x80, 0x90, 0xa6, 0xb0 },
    { "mode 17", 17u, 0u, 0x80, 0x90, 0xa4, 0xb2 },
    { "default", 3u, 0u, 0x80, 0x90, 0xa4, 0xb0 },
    { "node pass", 3u, 0x11111111u, 0x80, 0x90, 0xa4, 0xb0 },
};

static const struct scenario *current;
static int g_calls[5], n_calls[5];
static uint32_t g_pr[5], n_pr[5], g_arg[5], n_arg[5];
static const uint32_t fns[5] = {
    SETUP_FN, PASS_FN, FIELD_FN, NODE_PASS_FN, CLOSE_FN
};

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
    g_pr[slot] = s->v[16]; g_arg[slot] = s->v[4];
    s->pc = s->v[16];
    return 1;
}

static int native_cb(vf3_native_aim *a, int slot)
{
    ++n_calls[slot]; n_pr[slot] = a->pr; n_arg[slot] = a->r[4]; return 1;
}
static int n_setup(vf3_native_aim *a) { return native_cb(a, 0); }
static int n_pass(vf3_native_aim *a) { return native_cb(a, 1); }
static int n_field(vf3_native_aim *a) { return native_cb(a, 2); }
static int n_node_pass(vf3_native_aim *a) { return native_cb(a, 3); }
static int n_close(vf3_native_aim *a) { return native_cb(a, 4); }

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_SETUP, SETUP_FN);
    w32(ram, G_PASS, PASS_FN);
    w32(ram, G_HOOK, FIELD_FN);
    w32(ram, G_NODE_PASS, NODE_PASS_FN);
    w32(ram, G_CLOSE, CLOSE_FN);
    w16(ram, OFF5, (uint16_t)sc->off5);
    w16(ram, OFF9, (uint16_t)sc->off9);
    w16(ram, OFF14, (uint16_t)sc->off14);
    w16(ram, OFF17, (uint16_t)sc->off17);
    w32(ram, NODE + 4u, sc->node_record);
    w32(ram, NODE + 44u, NODE + 0x40u);
    w32(ram, NODE + 48u, 0x12345678u);
    w32(ram, NODE + 0x40u + 48u, 0x23456789u);
    w32(ram, NODE2 + 48u, 0x3456789au);
    w32(ram, CURSOR, NODE2);
    /* distinct object fields so each mode's field offset is observable */
    const uint32_t offs[] = { 0x70u, 0x74u, 0x80u, 0x82u, 0x90u,
                              0x92u, 0xa4u, 0xa6u, 0xb0u, 0xb2u };
    for (unsigned i = 0; i < sizeof offs / sizeof offs[0]; ++i)
        w32(ram, OBJ + offs[i], 0xa0000000u + offs[i]);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = OBJ; s->v[5] = NODE; s->v[6] = CURSOR; s->v[7] = 0x77u;
    s->v[8] = 0x88u; s->v[9] = 0x99u; s->v[10] = 0xaau; s->v[11] = 0xbbu;
    s->v[12] = 0xccu; s->v[13] = 0xddu; s->v[14] = 0xeeu;
    s->v[15] = SP0; s->v[16] = RETURN_PC;
    s->v[17] = 0x60000001u; s->v[18] = 0x00040001u;
    w32(ram, SP0, sc->mode);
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
    a->r[4] = OBJ; a->r[5] = NODE; a->r[6] = CURSOR; a->r[7] = 0x77u;
    a->r[8] = 0x88u; a->r[9] = 0x99u; a->r[10] = 0xaau; a->r[11] = 0xbbu;
    a->r[12] = 0xccu; a->r[13] = 0xddu; a->r[14] = 0xeeu; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
    w32(ram, SP0, sc->mode);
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
    const int ok_g = vf3_matrix_family(0x8c0b1a46u, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n, sc);
    memset(n_calls, 0, sizeof n_calls); memset(n_pr, 0, sizeof n_pr);
    memset(n_arg, 0, sizeof n_arg);
    const int ok_n = vf3_native_scene_link(&a, n_setup, n_pass, n_field,
                                           n_node_pass, n_close);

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
    if (memcmp(n_calls, g_calls, sizeof g_calls) != 0 ||
        memcmp(n_pr, g_pr, sizeof g_pr) != 0 ||
        memcmp(n_arg, g_arg, sizeof g_arg) != 0) {
        fprintf(stderr, "  callback view:\n");
        for (int i = 0; i < 5; ++i)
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
    printf("  node=%08x cursor=%08x\n", a.r[0], n[CURSOR - RAM_BASE] |
           (n[CURSOR - RAM_BASE + 1] << 8) | (n[CURSOR - RAM_BASE + 2] << 16) |
           (n[CURSOR - RAM_BASE + 3] << 24));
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
