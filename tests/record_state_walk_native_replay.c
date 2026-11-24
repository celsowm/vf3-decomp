/* Differential replay of the native record state walk (0x8C03550C) against
 * the retained generated translation.  The node callback and the state getter
 * are callback doubles; the getter walks a scenario's state sequence. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "record_state_walk.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_LIMIT 0x0c0355e4u
#define G_CURSOR 0x0c0355e8u
#define G_CALLBACK 0x0c0355ecu
#define NODE_CB 0x8c001111u
#define GETTER 0x8c035a20u
#define VT 0x0C200000u
#define REC 0x0C200100u
#define CURSOR 0x0C200200u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c035700u

struct scenario {
    const char *name;
    uint32_t kind;
    uint16_t value;
    int16_t limit;
    uint32_t node_cursor;
    uint32_t cursor_val;
    const uint32_t *states;
    int nstates;
    uint32_t cursor_delta;       /* how far the getter advances the cursor */
    uint32_t node_delta;         /* how far the getter advances the node cursor */
};

static const uint32_t s_empty[] = { 0u };
static const uint32_t s_done[] = { 1u };
static const uint32_t s_value[] = { 5u };
static const uint32_t s_bad[] = { 7u };
static const uint32_t s_walk_done[] = { 2u, 1u };
static const uint32_t s_step_over[] = { 2u };
static const uint32_t s_moved[] = { 2u, 1u };

static const struct scenario scenarios[] = {
    { "empty", 3u, 0x1234u, 100, 0x100u, 0x100u, s_empty, 1, 0u, 0u },
    { "done", 3u, 0x1234u, 100, 0x100u, 0x100u, s_done, 1, 0u, 0u },
    { "value", 3u, 0x5678u, 100, 0x100u, 0x100u, s_value, 1, 0u, 0u },
    { "bad state", 3u, 0x1234u, 100, 0x100u, 0x100u, s_bad, 1, 0u, 0u },
    { "walk then done", 3u, 0x1234u, 100, 0x100u, 0x100u, s_walk_done, 2, 0u, 0u },
    { "step over", 3u, 0x1234u, 1, 0x200u, 0x100u, s_step_over, 1, 0x50u, 0u },
    { "node moved", 3u, 0x1234u, 1, 0x100u, 0x100u, s_moved, 2, 0x50u, 0x20u },
    { "kind two", 2u, 0x1234u, 100, 0x100u, 0x100u, s_value, 1, 0u, 0u },
};

static const struct scenario *current;
static int g_node_calls, n_node_calls, g_get_calls, n_get_calls;
static uint32_t g_node_pr, n_node_pr, g_get_pr[4], n_get_pr[4];
static int g_seq, n_seq;

static void w16(uint8_t *ram, uint32_t a, uint16_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 2); }
static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }
static uint32_t RD32(const uint8_t *ram, uint32_t a)
{ uint32_t v; memcpy(&v, ram + (a - RAM_BASE), 4); return v; }

static uint32_t next_state(int *seq)
{
    int i = (*seq)++;
    return i < current->nstates ? current->states[i] : current->states[current->nstates - 1];
}

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const uint32_t m = entry & 0x1fffffffu;
    if (m == (NODE_CB & 0x1fffffffu)) {
        *handled = 1; ++g_node_calls; g_node_pr = s->v[16];
    } else if (m == (GETTER & 0x1fffffffu)) {
        *handled = 1; g_get_pr[g_get_calls] = s->v[16]; ++g_get_calls;
        if (current->cursor_delta) {
            uint32_t cv; memcpy(&cv, ((vf3_ram_win *)ram->wins)->data + (CURSOR - RAM_BASE), 4);
            cv += current->cursor_delta;
            memcpy(((vf3_ram_win *)ram->wins)->data + (CURSOR - RAM_BASE), &cv, 4);
        }
        if (current->node_delta)
            w32(((vf3_ram_win *)ram->wins)->data, REC + 24u,
                current->node_cursor + current->node_delta);
        s->v[0] = next_state(&g_seq);
    } else return 0;
    s->pc = s->v[16];
    return 1;
}

static int native_node(vf3_native_aim *a)
{ ++n_node_calls; n_node_pr = a->pr; return 1; }
static int native_getter(vf3_native_aim *a)
{
    n_get_pr[n_get_calls] = a->pr; ++n_get_calls;
    if (current->cursor_delta)
        w32((uint8_t *)a->ram, CURSOR, RD32((uint8_t *)a->ram, CURSOR) + current->cursor_delta);
    if (current->node_delta)
        w32((uint8_t *)a->ram, REC + 24u, current->node_cursor + current->node_delta);
    a->r[0] = next_state(&n_seq);
    return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w16(ram, G_LIMIT, (uint16_t)sc->limit);
    w32(ram, G_CURSOR, CURSOR);
    w32(ram, G_CALLBACK, NODE_CB);
    w32(ram, VT + 36u, sc->kind);
    w32(ram, REC, VT);
    w32(ram, REC + 24u, sc->node_cursor);
    w16(ram, REC + 0x4eu, sc->value);
    w32(ram, CURSOR, sc->cursor_val);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = REC;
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
    a->r[4] = REC;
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
    g_node_calls = g_get_calls = g_seq = 0;
    g_node_pr = 0; memset(g_get_pr, 0, sizeof g_get_pr);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c03550cu, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n);
    n_node_calls = n_get_calls = n_seq = 0;
    n_node_pr = 0; memset(n_get_pr, 0, sizeof n_get_pr);
    const int ok_n = vf3_native_record_state_walk(&a, native_node, native_getter);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 3, 4, 10, 11, 12, 13, 14, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    if (n_node_calls != g_node_calls || n_get_calls != g_get_calls ||
        n_node_pr != g_node_pr || memcmp(n_get_pr, g_get_pr, sizeof g_get_pr) != 0) {
        fprintf(stderr, "  callback view: node %d/%d pr %08x/%08x "
                        "get %d/%d pr %08x/%08x %08x/%08x\n",
                n_node_calls, g_node_calls, n_node_pr, g_node_pr,
                n_get_calls, g_get_calls, n_get_pr[0], g_get_pr[0],
                n_get_pr[1], g_get_pr[1]);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  answer=%08x gets=%d node=%d\n", a.r[0], n_get_calls, n_node_calls);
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
