/* Differential replay of the native timecode digit splitter (0x8C0A04DC)
 * against the retained generated translation.  The clock source, the four
 * division calls and the final frame call are callback doubles. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "timecode_digits.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_TIME 0x0c0a05dcu
#define G_DIV 0x0c0a05e8u
#define G_FORMAT 0x0c0a05ecu
#define G_FRAME_FN 0x0c0a05f0u
#define TIME_FN 0x8c001111u
#define DIV_FN 0x8c001222u
#define FRAME_FN 0x8c0c1208u
#define FORMAT 0x0C0E946Cu
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c0a0600u

struct scenario {
    const char *name;
    uint32_t clock;
    uint32_t x;
};

static const struct scenario scenarios[] = {
    { "zero", 0u, 5u },
    { "fraction only", 37u, 7u },
    { "one second", 64u, 9u },
    /* 15 minutes: the shld's source is odd, so its T bit is observable */
    { "odd minutes", (15u * 60u) * 64u + 7u, 13u },
    { "mixed", 3661u * 64u + 41u, 11u },
    { "large", 359999u, 3u },
};

static const struct scenario *current;
static int g_time, g_divs, n_time, n_divs;
static uint32_t g_div_args[4][2], n_div_args[4][2];
static uint32_t g_div_pr[4], n_div_pr[4];
static uint32_t g_frame_pr, n_frame_pr, g_frame_stack[7], n_frame_stack[7];

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }
static uint32_t r32(const uint8_t *ram, uint32_t a)
{ uint32_t v; memcpy(&v, ram + (a - RAM_BASE), 4); return v; }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    const uint32_t m = entry & 0x1fffffffu;
    if (m == (TIME_FN & 0x1fffffffu)) {
        *handled = 1; ++g_time; s->v[0] = current->clock;
    } else if (m == (DIV_FN & 0x1fffffffu)) {
        *handled = 1;
        const int i = g_divs++;
        g_div_args[i][0] = s->v[1]; g_div_args[i][1] = s->v[0];
        g_div_pr[i] = s->v[16];
        uint32_t d = s->v[0] ? s->v[0] : 1u;
        s->v[0] = s->v[1] / d; s->v[4] = s->v[1] % d;
    } else if (m == (FRAME_FN & 0x1fffffffu)) {
        *handled = 1; g_frame_pr = s->v[16];
        for (int i = 0; i < 7; ++i) g_frame_stack[i] = r32(((vf3_ram_win *)ram->wins)->data, s->v[15] + (uint32_t)i * 4u);
    } else return 0;
    s->pc = s->v[16];
    return 1;
}

static int native_time(vf3_native_aim *a)
{ ++n_time; a->r[0] = current->clock; return 1; }
static int native_div(vf3_native_aim *a)
{
    const int i = n_divs++;
    n_div_args[i][0] = a->r[1]; n_div_args[i][1] = a->r[0];
    n_div_pr[i] = a->pr;
    uint32_t d = a->r[0] ? a->r[0] : 1u;
    a->r[0] = a->r[1] / d; a->r[4] = a->r[1] % d;
    return 1;
}
static int native_frame(vf3_native_aim *a)
{
    n_frame_pr = a->pr;
    for (int i = 0; i < 7; ++i) n_frame_stack[i] = r32((uint8_t *)a->ram, a->r[15] + (uint32_t)i * 4u);
    return 1;
}

static uint8_t *seed(void)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_TIME, TIME_FN);
    w32(ram, G_DIV, DIV_FN);
    w32(ram, G_FRAME_FN, FRAME_FN);
    w32(ram, G_FORMAT, FORMAT);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = sc->x; s->v[5] = 0x1234u;
    s->v[12] = 0xccu; s->v[13] = 0xddu; s->v[14] = 0xeeu; s->v[19] = 0x99u;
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
    a->r[4] = sc->x; a->r[5] = 0x1234u;
    a->r[12] = 0xccu; a->r[13] = 0xddu; a->r[14] = 0xeeu; a->r[15] = SP0;
    a->macl = 0x99u;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(), *n = seed();
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g, sc);
    g_time = g_divs = 0;
    memset(g_div_args, 0, sizeof g_div_args); memset(g_div_pr, 0, sizeof g_div_pr);
    g_frame_pr = 0; memset(g_frame_stack, 0, sizeof g_frame_stack);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c0a04dcu, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n, sc);
    n_time = n_divs = 0;
    memset(n_div_args, 0, sizeof n_div_args); memset(n_div_pr, 0, sizeof n_div_pr);
    n_frame_pr = 0; memset(n_frame_stack, 0, sizeof n_frame_stack);
    const int ok_n = vf3_native_timecode_digits(&a, native_time, native_div, native_frame);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 4, 5, 6, 7, 12, 13, 14, 15, 16, 17, 19 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : r == 19 ? a.macl : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    if (n_time != g_time || n_divs != g_divs ||
        memcmp(n_div_args, g_div_args, sizeof g_div_args) != 0 ||
        memcmp(n_div_pr, g_div_pr, sizeof g_div_pr) != 0 ||
        n_frame_pr != g_frame_pr ||
        memcmp(n_frame_stack, g_frame_stack, sizeof g_frame_stack) != 0) {
        fprintf(stderr, "  callback view: time %d/%d divs %d/%d frame pr %08x/%08x\n",
                n_time, g_time, n_divs, g_divs, n_frame_pr, g_frame_pr);
        for (int i = 0; i < 4; ++i)
            fprintf(stderr, "    div%d args %08x/%08x %08x/%08x pr %08x/%08x\n",
                    i, n_div_args[i][0], g_div_args[i][0],
                    n_div_args[i][1], g_div_args[i][1], n_div_pr[i], g_div_pr[i]);
        for (int i = 0; i < 7; ++i)
            fprintf(stderr, "    stack%d %08x/%08x\n", i,
                    n_frame_stack[i], g_frame_stack[i]);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  divs=%d frame_pr=%08x\n", n_divs, n_frame_pr);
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
