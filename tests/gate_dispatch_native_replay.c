/* Differential replay of the native gate dispatch (0x8C08B5DA) against the
 * retained generated translation.  The two checks and the tail transfer are
 * callback doubles recording the arguments and continuations they receive. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "gate_dispatch.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_GATE_PTR 0x0c08b640u
#define G_MASK 0x0c08b62cu
#define G_REC_PTR 0x0c08b638u
#define G_MARKER 0x0c08b62au
#define C1 0x8c001111u
#define C2 0x8c001222u
#define TAIL 0x8c001333u
#define GATE_PTR1 0x0C200520u
#define GATE_HOLDER 0x0C200500u
#define REC_HOLDER 0x0C200510u
#define RECORD 0x0C200600u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c08b700u

struct scenario {
    const char *name;
    uint32_t gate_word;
    uint16_t mask;
    uint16_t marker;
    uint8_t rec_byte;
    uint32_t c1, c2, tail_answer;
};

static const struct scenario scenarios[] = {
    /* gate shares a bit with the mask: leave before any callback */
    { "gate set", 0x00000800u, 0x0800u, 0x0005u, 5u, 11u, 22u, 33u },
    /* first check non-zero: leave */
    { "first check nonzero", 0u, 0x0800u, 0x0005u, 5u, 7u, 22u, 33u },
    /* record byte equals marker: leave */
    { "byte equals marker", 0u, 0x0800u, 0x0005u, 5u, 0u, 22u, 33u },
    /* a negative record byte exercises the sign extension */
    { "negative byte", 0u, 0x0800u, 0x0005u, 0xfeu, 0u, 0x1111u, 0x4444u },
    /* marker equal to the byte's unsigned value: only sign extension avoids the bail */
    { "unsigned marker", 0u, 0x0800u, 0x00feu, 0xfeu, 0u, 0x1111u, 0x4444u },
    /* full path to the tail transfer */
    { "tail transfer", 0u, 0x0800u, 0x0005u, 9u, 0u, 0x1111u, 0x2222u },
    /* tail with a negative second answer */
    { "tail negative", 0u, 0x0800u, 0x0005u, 9u, 0u, 0xffffffffu, 0x3333u },
};

static const struct scenario *current;
static uint32_t g_c1_pr, g_c2_pr, g_tail_pr;
static uint32_t n_c1_pr, n_c2_pr, n_tail_pr;
static uint32_t g_tail_args[4], n_tail_args[4];
static int g_c1, g_c2, g_tail, n_c1, n_c2, n_tail;

static void w16(uint8_t *ram, uint32_t a, uint16_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 2); }
static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }
static void w8(uint8_t *ram, uint32_t a, uint8_t v)
{ ram[a - RAM_BASE] = v; }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const uint32_t masked = entry & 0x1fffffffu;
    if (masked == (C1 & 0x1fffffffu) || masked == 0x0c08b40cu) {
        *handled = 1; ++g_c1; g_c1_pr = s->v[16]; s->v[0] = current->c1;
    } else if (masked == (C2 & 0x1fffffffu) || masked == 0x0c08b4deu) {
        *handled = 1; ++g_c2; g_c2_pr = s->v[16]; s->v[0] = current->c2;
    } else if (masked == (TAIL & 0x1fffffffu) || masked == 0x0c08b430u) {
        *handled = 1; ++g_tail; g_tail_pr = s->v[16];
        g_tail_args[0] = s->v[4]; g_tail_args[1] = s->v[5];
        g_tail_args[2] = s->v[6]; g_tail_args[3] = s->v[7];
        s->v[0] = current->tail_answer;
    } else return 0;
    s->pc = s->v[16];
    return 1;
}

static int native_c1(vf3_native_aim *a)
{
    ++n_c1; n_c1_pr = a->pr; a->r[0] = current->c1; return 1;
}
static int native_c2(vf3_native_aim *a)
{
    ++n_c2; n_c2_pr = a->pr; a->r[0] = current->c2; return 1;
}
static int native_tail(vf3_native_aim *a, uint32_t record)
{
    ++n_tail; n_tail_pr = a->pr;
    n_tail_args[0] = record; n_tail_args[1] = a->r[5];
    n_tail_args[2] = a->r[6]; n_tail_args[3] = a->r[7];
    a->r[0] = current->tail_answer; return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_GATE_PTR, GATE_PTR1);
    w32(ram, GATE_PTR1, GATE_HOLDER);
    w32(ram, GATE_HOLDER, sc->gate_word);
    w16(ram, G_MASK, sc->mask);
    w32(ram, G_REC_PTR, REC_HOLDER);
    w32(ram, REC_HOLDER, RECORD);
    w16(ram, G_MARKER, sc->marker);
    w8(ram, RECORD + 16u, sc->rec_byte);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = 0x12345678u;
    s->v[14] = 0x44444444u;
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
    a->r[4] = 0x12345678u; a->r[14] = 0x44444444u; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g);
    g_c1 = g_c2 = g_tail = 0; g_c1_pr = g_c2_pr = g_tail_pr = 0;
    memset(g_tail_args, 0, sizeof g_tail_args);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c08b5dau, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n);
    n_c1 = n_c2 = n_tail = 0; n_c1_pr = n_c2_pr = n_tail_pr = 0;
    memset(n_tail_args, 0, sizeof n_tail_args);
    const int ok_n = vf3_native_gate_dispatch(&a, native_c1, native_c2, native_tail);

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
    if (n_c1 != g_c1 || n_c2 != g_c2 || n_tail != g_tail ||
        n_c1_pr != g_c1_pr || n_c2_pr != g_c2_pr || n_tail_pr != g_tail_pr ||
        memcmp(n_tail_args, g_tail_args, sizeof g_tail_args) != 0) {
        fprintf(stderr, "  callback view: c1 %d/%d pr %08x/%08x c2 %d/%d pr %08x/%08x "
                        "tail %d/%d pr %08x/%08x args %08x/%08x %08x/%08x %08x/%08x %08x/%08x\n",
                n_c1, g_c1, n_c1_pr, g_c1_pr, n_c2, g_c2, n_c2_pr, g_c2_pr,
                n_tail, g_tail, n_tail_pr, g_tail_pr,
                n_tail_args[0], g_tail_args[0], n_tail_args[1], g_tail_args[1],
                n_tail_args[2], g_tail_args[2], n_tail_args[3], g_tail_args[3]);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  callbacks: c1=%d c2=%d tail=%d, answer=%08x\n",
           n_c1, n_c2, n_tail, a.r[0]);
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
