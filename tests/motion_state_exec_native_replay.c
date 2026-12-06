/* Differential replay of the native motion state executor (0x8C0357BC)
 * against the retained generated translation.  The handler is a callback
 * double. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "motion_state_exec.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define REC 0x0C200000u
#define OBJ 0x0C200100u
#define VT 0x0C200200u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c035900u
#define HANDLER 0x8c001111u

struct scenario {
    const char *name;
    uint32_t rec;
    uint16_t state;
    uint32_t pointed;
    uint32_t vt40;
    uint32_t handler_answer;
    uint32_t base, span;
};

static const struct scenario scenarios[] = {
    { "null record", 0u, 0u, OBJ, 1u, 0u, 2u, 3u },
    { "active state", REC, 1u, OBJ, 1u, 0u, 2u, 3u },
    { "null pointed", REC, 0u, 0u, 1u, 0u, 2u, 3u },
    { "zero handler", REC, 1u, OBJ, 0u, 0u, 2u, 3u },
    { "handler success", REC, 1u, OBJ, 0u, 0u, 2u, 3u },
    { "handler failure", REC, 1u, OBJ, 0u, 5u, 2u, 3u },
    { "interval exceeded", REC, 1u, OBJ, 0u, 0u, 10u, 0u },
};

static const struct scenario *current;
static int g_calls, n_calls;
static uint32_t g_pr, n_pr, g_arg, n_arg;
int vf3_motion_state_exec_entry(vf3_matrix_state *s, const vf3_ram_map *ram);

static void w16(uint8_t *ram, uint32_t a, uint16_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 2); }
static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    if ((entry & 0x1fffffffu) != (HANDLER & 0x1fffffffu)) return 0;
    *handled = 1; ++g_calls; g_pr = s->v[16]; g_arg = s->v[4];
    s->v[0] = current->handler_answer;
    s->pc = s->v[16];
    return 1;
}

static int native_handler(vf3_native_aim *a)
{
    ++n_calls; n_pr = a->pr; n_arg = a->r[4];
    a->r[0] = current->handler_answer;
    return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, REC, sc->pointed);
    w16(ram, REC + 0x48u, sc->state);
    w32(ram, REC + 8u, sc->base);
    w32(ram, REC + 16u, sc->span);
    w32(ram, REC + 20u, 1u);
    w16(ram, REC + 0x4au, 0u);
    w32(ram, OBJ + 40u, sc->vt40);
    w32(ram, OBJ + 20u, VT);
    w32(ram, VT + 4u, HANDLER);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = sc->rec; s->v[5] = 4u;
    s->v[6] = 0u; s->v[10] = 0xaaaaaaaau;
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
    a->r[4] = sc->rec; a->r[5] = 4u;
    a->r[6] = 0u; a->r[10] = 0xaaaaaaaau; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g, sc);
    g_calls = 0; g_pr = g_arg = 0;
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c0357bcu, &gs, &gmap);
    vf3_family_override = NULL;
    const int expected_calls = g_calls;
    const uint32_t expected_pr = g_pr, expected_arg = g_arg;

    uint8_t *readable_ram = seed(sc);
    vf3_matrix_state readable_state;
    vf3_ram_map readable_map;
    vf3_ram_win readable_window;
    seed_guest(&readable_state, &readable_map, &readable_window, readable_ram, sc);
    g_calls = 0;
    vf3_family_override = guest_hook;
    const int ok_readable = vf3_motion_state_exec_entry(&readable_state, &readable_map);
    vf3_family_override = NULL;
    const int readable_failed = !ok_readable || readable_map.oob ||
        readable_state.pc != gs.pc || g_calls != expected_calls ||
        g_pr != expected_pr || g_arg != expected_arg ||
        memcmp(readable_state.v, gs.v, sizeof gs.v) || memcmp(readable_ram, g, RAM_SIZE);
    free(readable_ram);
    if (readable_failed)
        fprintf(stderr, "  readable entry differs from SH-4 translation (ok=%d, calls=%d/%d)\n",
                ok_readable, g_calls, expected_calls);

    vf3_native_aim a; seed_native(&a, n, sc);
    n_calls = 0; n_pr = n_arg = 0;
    const int ok_n = vf3_native_motion_state_exec(&a, native_handler);

    int bad = readable_failed;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 4, 5, 6, 7, 10, 11, 12, 13, 14, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    if (n_calls != expected_calls || n_pr != expected_pr || n_arg != expected_arg) {
        fprintf(stderr, "  callback view: calls %d/%d pr %08x/%08x arg %08x/%08x\n",
                n_calls, expected_calls, n_pr, expected_pr, n_arg, expected_arg); bad++;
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
    for (size_t i = 0; i < sizeof scenarios / sizeof scenarios[0]; ++i)
        bad += compare_one(&scenarios[i]);
    printf("%s: %d/%d cases\n", bad ? "FAIL" : "PASS",
           (int)(sizeof scenarios / sizeof scenarios[0]) - bad,
           (int)(sizeof scenarios / sizeof scenarios[0]));
    return bad ? 1 : 0;
}
