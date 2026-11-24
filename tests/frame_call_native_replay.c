/* Differential replay of the native frame call (0x8C0C1208) against the
 * retained generated translation.  Both calls are callback doubles. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "frame_call.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_FRAME 0x0c0c12d8u
#define G_ARG 0x0c0c12dau
#define G_BACK 0x0c0c12dcu
#define G_STACK_ARG 0x0c0c12e8u
#define G_TEXT_OBJ 0x0c0c12e4u
#define STACK_ARG_FN 0x8c001111u
#define CURSOR_FN 0x8c0c1754u
#define TEXT_OBJ 0x0C29F2F0u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c0c1300u

struct scenario {
    const char *name;
    int16_t frame_delta;
    int16_t arg_delta;
    int16_t back_delta;
    uint32_t arg;
};

static const struct scenario scenarios[] = {
    { "aligned arg", -16, 4, 16, 0x12345678u },
    { " shifted arg", -16, 2, 16, 0x23456789u },
    { "deep frame", -24, 8, 24, 0x3456789au },
};

static const struct scenario *current;
static int g_stack, g_cursor, n_stack, n_cursor;
static uint32_t g_stack_pr, g_cursor_pr, g_stack_r4, g_stack_r5, g_stack_r6;
static uint32_t n_stack_pr, n_cursor_pr, n_stack_r4, n_stack_r5, n_stack_r6;

static void w16(uint8_t *ram, uint32_t a, uint16_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 2); }
static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const uint32_t masked = entry & 0x1fffffffu;
    if (masked == (STACK_ARG_FN & 0x1fffffffu)) {
        *handled = 1; ++g_stack;
        g_stack_pr = s->v[16]; g_stack_r4 = s->v[4];
        g_stack_r5 = s->v[5]; g_stack_r6 = s->v[6];
    } else if (masked == (CURSOR_FN & 0x1fffffffu)) {
        *handled = 1; ++g_cursor; g_cursor_pr = s->v[16];
    } else return 0;
    s->pc = s->v[16];
    return 1;
}

static int native_stack(vf3_native_aim *a)
{
    ++n_stack;
    n_stack_pr = a->pr; n_stack_r4 = a->r[4];
    n_stack_r5 = a->r[5]; n_stack_r6 = a->r[6];
    return 1;
}
static int native_cursor(vf3_native_aim *a)
{
    ++n_cursor; n_cursor_pr = a->pr; return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w16(ram, G_FRAME, (uint16_t)sc->frame_delta);
    w16(ram, G_ARG, (uint16_t)sc->arg_delta);
    w16(ram, G_BACK, (uint16_t)sc->back_delta);
    w32(ram, G_STACK_ARG, STACK_ARG_FN);
    w32(ram, G_TEXT_OBJ, TEXT_OBJ);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = 0x11111111u; s->v[14] = 0xeeu;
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
    a->r[4] = 0x11111111u; a->r[14] = 0xeeu; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g);
    g_stack = g_cursor = 0;
    g_stack_pr = g_cursor_pr = g_stack_r4 = g_stack_r5 = g_stack_r6 = 0;
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c0c1208u, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n);
    n_stack = n_cursor = 0;
    n_stack_pr = n_cursor_pr = n_stack_r4 = n_stack_r5 = n_stack_r6 = 0;
    const int ok_n = vf3_native_frame_call(&a, native_stack, native_cursor);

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
    if (n_stack != g_stack || n_cursor != g_cursor ||
        n_stack_pr != g_stack_pr || n_cursor_pr != g_cursor_pr ||
        n_stack_r4 != g_stack_r4 || n_stack_r5 != g_stack_r5 ||
        n_stack_r6 != g_stack_r6) {
        fprintf(stderr, "  callback view: stack %d/%d pr %08x/%08x "
                        "r4 %08x/%08x r5 %08x/%08x r6 %08x/%08x "
                        "cursor %d/%d pr %08x/%08x\n",
                n_stack, g_stack, n_stack_pr, g_stack_pr,
                n_stack_r4, g_stack_r4, n_stack_r5, g_stack_r5,
                n_stack_r6, g_stack_r6,
                n_cursor, g_cursor, n_cursor_pr, g_cursor_pr);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  stack=%d cursor=%d\n", n_stack, n_cursor);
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
