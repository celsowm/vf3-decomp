/* Differential replay of the native text cursor (0x8C0C1754) against the
 * retained generated translation.  The glyph routine is a callback double
 * recording the cursor, character, object halfword and continuation. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "text_cursor.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define GLYPH 0x0c0c13c4u
#define OBJ 0x0C200000u
#define STR 0x0C200100u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c0c1900u

struct scenario {
    const char *name;
    const char *text;
    uint32_t flag;
    uint32_t packed;
};

static const struct scenario scenarios[] = {
    { "printable pair", "AB", 1u, (2u << 1) | (3u << 7) },
    /* a column/row above 31 makes the six-bit mask observable */
    { "wide cursor", "A", 1u, (40u << 1) | (48u << 7) },
    /* a column of 10 distinguishes the tab's ~7 mask from ~15 */
    { "tab from ten", "\tX", 1u, (10u << 1) | (3u << 7) },
    { "newline", "A\nB", 1u, (1u << 1) | (2u << 7) },
    { "tab", "\tX", 1u, (3u << 1) | (1u << 7) },
    { "backspace", "A\bB", 1u, (2u << 1) | (1u << 7) },
    { "backslash", "A\\B", 1u, (4u << 1) | (5u << 7) },
    { "controls disabled", "A\nB", 0u, (2u << 1) | (3u << 7) },
    { "empty", "", 1u, (1u << 1) | (2u << 7) },
};

static const struct scenario *current;
static int g_glyphs, n_glyphs;
static uint32_t g_args[5][4], n_args[5][4];
static uint32_t g_pr, n_pr;

static void w16(uint8_t *ram, uint32_t a, uint16_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 2); }
static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static uint32_t glyph_answer(uint32_t packed, uint32_t ch)
{
    /* a deterministic new cursor: advance the column, wrapping at 32 */
    const uint32_t col = (packed >> 1) & 63u;
    const uint32_t row = (packed >> 7) & 63u;
    return (((col + 1u) & 31u) << 1) | (row << 7) | (ch & 1u);
}

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    if ((entry & 0x1fffffffu) != (GLYPH & 0x1fffffffu)) return 0;
    *handled = 1;
    const int i = g_glyphs++;
    g_args[i][0] = s->v[4]; g_args[i][1] = s->v[5];
    g_args[i][2] = s->v[6]; g_args[i][3] = s->v[7];
    g_pr = s->v[16];
    s->v[0] = glyph_answer(s->v[5], s->v[6]);
    s->pc = s->v[16];
    return 1;
}

static int native_glyph(vf3_native_aim *a)
{
    const int i = n_glyphs++;
    n_args[i][0] = a->r[4]; n_args[i][1] = a->r[5];
    n_args[i][2] = a->r[6]; n_args[i][3] = a->r[7];
    n_pr = a->pr;
    a->r[0] = glyph_answer(a->r[5], a->r[6]);
    return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w16(ram, OBJ + 0x20u, 0x1234u);
    memcpy(ram + (STR - RAM_BASE), sc->text, strlen(sc->text) + 1u);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = OBJ; s->v[5] = sc->packed; s->v[6] = STR; s->v[7] = sc->flag;
    s->v[8] = 0x88u; s->v[9] = 0x99u; s->v[10] = 0xaau; s->v[11] = 0xbbu;
    s->v[12] = 0xccu; s->v[13] = 0xddu; s->v[14] = 0xeeu;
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
    a->r[4] = OBJ; a->r[5] = sc->packed; a->r[6] = STR; a->r[7] = sc->flag;
    a->r[8] = 0x88u; a->r[9] = 0x99u; a->r[10] = 0xaau; a->r[11] = 0xbbu;
    a->r[12] = 0xccu; a->r[13] = 0xddu; a->r[14] = 0xeeu; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g, sc);
    g_glyphs = 0; g_pr = 0; memset(g_args, 0, sizeof g_args);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c0c1754u, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n, sc);
    n_glyphs = 0; n_pr = 0; memset(n_args, 0, sizeof n_args);
    const int ok_n = vf3_native_text_cursor(&a, native_glyph);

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
    if (n_glyphs != g_glyphs || n_pr != g_pr ||
        memcmp(n_args, g_args, sizeof g_args) != 0) {
        fprintf(stderr, "  glyph view: calls %d/%d pr %08x/%08x\n",
                n_glyphs, g_glyphs, n_pr, g_pr);
        for (int i = 0; i < (n_glyphs > g_glyphs ? n_glyphs : g_glyphs) && i < 5; ++i)
            fprintf(stderr, "    %d: %08x/%08x %08x/%08x %08x/%08x %08x/%08x\n",
                    i, n_args[i][0], g_args[i][0], n_args[i][1], g_args[i][1],
                    n_args[i][2], g_args[i][2], n_args[i][3], g_args[i][3]);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  glyphs=%d answer=%08x\n", n_glyphs, a.r[0]);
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
