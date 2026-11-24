/* Differential replay of the native record lookup (0x8C037788) against the
 * retained generated translation.  The predicate and the table getter are
 * callback doubles recording the arguments and continuation they receive. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "record_lookup.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_TABLE 0x0c0377a4u
#define G_GETTER 0x0c037798u
#define PREDICATE 0x8c001111u
#define GETTER 0x8c001222u
#define TABLE 0x0C200000u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c037800u

struct scenario {
    const char *name;
    uint32_t table;
    uint32_t predicate_answer;
    uint32_t getter_answer;
    uint32_t answer;
};

static const struct scenario scenarios[] = {
    { "no match", 0x0C200000u, 0u, 0u, 0xffffffffu },
    { "match, getter found", 0x0C210000u, 1u, 0x0C240000u, 0u },
    { "match, getter negative", 0x0C220000u, 5u, 0xfffffffbu, 0xfffffffbu },
    { "match, getter zero", 0x0C230000u, 3u, 0u, 0u },
};

static const struct scenario *current;
static uint32_t g_pred_pr, g_get_pr, g_pred_r4;
static uint32_t n_pred_pr, n_get_pr, n_pred_r4;
static uint32_t g_get_args[4], n_get_args[4];
static int g_pred_calls, g_get_calls, n_pred_calls, n_get_calls;

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const uint32_t masked = entry & 0x1fffffffu;
    if (masked == (PREDICATE & 0x1fffffffu) || masked == 0x0c03772au) {
        *handled = 1; ++g_pred_calls;
        g_pred_pr = s->v[16]; g_pred_r4 = s->v[4];
        s->v[0] = current->predicate_answer;
    } else if (masked == (GETTER & 0x1fffffffu)) {
        *handled = 1; ++g_get_calls;
        g_get_pr = s->v[16];
        g_get_args[0] = s->v[4]; g_get_args[1] = s->v[5];
        g_get_args[2] = s->v[6]; g_get_args[3] = s->v[7];
        s->v[0] = current->getter_answer;
    } else return 0;
    s->pc = s->v[16];
    return 1;
}

static int native_predicate(vf3_native_aim *a)
{
    ++n_pred_calls; n_pred_pr = a->pr; n_pred_r4 = a->r[4];
    a->r[0] = current->predicate_answer; return 1;
}
static int native_getter(vf3_native_aim *a)
{
    ++n_get_calls; n_get_pr = a->pr;
    n_get_args[0] = a->r[4]; n_get_args[1] = a->r[5];
    n_get_args[2] = a->r[6]; n_get_args[3] = a->r[7];
    a->r[0] = current->getter_answer; return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_TABLE, sc->table);
    w32(ram, G_GETTER, GETTER);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[14] = 0x11223344u;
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
    a->r[14] = 0x11223344u; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g);
    g_pred_pr = g_get_pr = g_pred_r4 = 0;
    memset(g_get_args, 0, sizeof g_get_args);
    g_pred_calls = g_get_calls = 0;
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c037788u, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n);
    n_pred_pr = n_get_pr = n_pred_r4 = 0;
    memset(n_get_args, 0, sizeof n_get_args);
    n_pred_calls = n_get_calls = 0;
    const int ok_n = vf3_native_record_lookup(&a, native_predicate, native_getter);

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
    if (n_pred_calls != g_pred_calls || n_get_calls != g_get_calls ||
        n_pred_pr != g_pred_pr || n_get_pr != g_get_pr ||
        n_pred_r4 != g_pred_r4 ||
        memcmp(n_get_args, g_get_args, sizeof g_get_args) != 0) {
        fprintf(stderr, "  callback view: calls pred %d/%d get %d/%d "
                        "pr %08x/%08x %08x/%08x pred_r4 %08x/%08x "
                        "getargs %08x/%08x %08x/%08x %08x/%08x %08x/%08x\n",
                n_pred_calls, g_pred_calls, n_get_calls, g_get_calls,
                n_pred_pr, g_pred_pr, n_get_pr, g_get_pr,
                n_pred_r4, g_pred_r4,
                n_get_args[0], g_get_args[0], n_get_args[1], g_get_args[1],
                n_get_args[2], g_get_args[2], n_get_args[3], g_get_args[3]);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    if (a.r[0] != sc->answer) {
        fprintf(stderr, "  expected answer %08x, got %08x\n",
                sc->answer, a.r[0]); bad++;
    }
    printf("  answer = %08x\n", a.r[0]);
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
