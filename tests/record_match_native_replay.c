/* Differential replay of the native record predicate (0x8C03772A) against
 * the retained generated translation.  The two helpers are callback doubles
 * recording the continuation and arguments they were handed. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "record_match.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_FIRST 0x0c03779cu
#define G_SECOND 0x0c0377a0u
#define G_EXPECTED 0x0c03778eu
#define FIRST 0x8c001111u
#define SECOND 0x8c001222u
#define OBJECT 0x0C200000u
#define RECORD 0x0C200100u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c037800u

struct scenario {
    const char *name;
    int32_t status;
    uint32_t kind;
    uint16_t first_word, second_word, third_word;
    uint8_t flag_a, flag_b;
    uint16_t expected;
    uint32_t answer;
};

static const struct scenario scenarios[] = {
    { "all match", 0, 14u, 1u, 7u, 1u, 0u, 0u, 7u, 1u },
    { "negative status", -1, 14u, 1u, 7u, 1u, 0u, 0u, 7u, 0u },
    { "wrong kind", 0, 13u, 1u, 7u, 1u, 0u, 0u, 7u, 0u },
    { "wrong header word", 0, 14u, 2u, 7u, 1u, 0u, 0u, 7u, 0u },
    { "flag byte set", 0, 14u, 1u, 7u, 1u, 1u, 0u, 7u, 0u },
    { "expected mismatch", 0, 14u, 1u, 7u, 1u, 0u, 0u, 8u, 0u },
};

static const struct scenario *current;
static uint32_t g_first_pr, g_second_pr, g_first_arg, g_second_arg;
static uint32_t n_first_pr, n_second_pr, n_first_arg, n_second_arg;

static void w16(uint8_t *ram, uint32_t a, uint16_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 2); }
static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }
static void w8(uint8_t *ram, uint32_t a, uint8_t v)
{ ram[a - RAM_BASE] = v; }

static void fill_header(uint8_t *ram, uint32_t header)
{
    w16(ram, header + 4u, current->first_word);
    w16(ram, header + 6u, current->second_word);
    w16(ram, header + 8u, current->third_word);
    w8(ram, header + 10u, current->flag_a);
    w8(ram, header + 11u, current->flag_b);
}

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    uint8_t *r = ((vf3_ram_win *)ram->wins)->data;
    const uint32_t masked = entry & 0x1fffffffu;
    if (masked == (FIRST & 0x1fffffffu)) {
        *handled = 1; g_first_pr = s->v[16]; g_first_arg = s->v[4];
        s->v[0] = RECORD;
    } else if (masked == (SECOND & 0x1fffffffu)) {
        *handled = 1; g_second_pr = s->v[16]; g_second_arg = s->v[4];
        fill_header(r, s->v[4] - 4u);
        s->v[0] = (uint32_t)current->status;
    } else return 0;
    s->pc = s->v[16];
    return 1;
}

static int native_first(vf3_native_aim *a)
{
    n_first_pr = a->pr; n_first_arg = a->r[4];
    a->r[0] = RECORD; return 1;
}
static int native_second(vf3_native_aim *a, uint32_t header)
{
    n_second_pr = a->pr; n_second_arg = header;
    fill_header((uint8_t *)a->ram, header - 4u);
    a->r[0] = (uint32_t)current->status; return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_FIRST, FIRST);
    w32(ram, G_SECOND, SECOND);
    w16(ram, G_EXPECTED, sc->expected);
    w32(ram, RECORD, sc->kind);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = OBJECT; s->v[14] = 0x11223344u;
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
    a->r[4] = OBJECT; a->r[14] = 0x11223344u; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g);
    g_first_pr = g_second_pr = g_first_arg = g_second_arg = 0;
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c03772au, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n);
    n_first_pr = n_second_pr = n_first_arg = n_second_arg = 0;
    const int ok_n = vf3_native_record_match(&a, native_first, native_second);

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
    if (n_first_pr != g_first_pr || n_second_pr != g_second_pr ||
        n_first_arg != g_first_arg || n_second_arg != g_second_arg) {
        fprintf(stderr, "  helper view: pr %08x/%08x %08x/%08x args %08x/%08x %08x/%08x\n",
                n_first_pr, g_first_pr, n_second_pr, g_second_pr,
                n_first_arg, g_first_arg, n_second_arg, g_second_arg);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) { fprintf(stderr, "  RAM differs\n"); bad++; }
    printf("  answer = %u\n", a.r[0]);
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
