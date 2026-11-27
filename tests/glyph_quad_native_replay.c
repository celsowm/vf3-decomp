/* Differential replay of the native glyph-cell drawer (0x8C0C13C4,
 * src/native/glyph_quad.c) against the retained generated body, run through
 * the default matrix-family router.
 *
 * The four known font ids (0 / 0x53 / 0x4000 / 0x4030) use the native leaves
 * tex_cell_load / sprite_rect_a / sprite_rect_b / sprite_quad; the text
 * context, the colour-scale table (in the image), the sprite cell table and
 * the shade flags sit above the image, and the sprite globals (index / header
 * tables, SQ state, scale / tint) are seeded as in sprite_quad_native_replay.
 *
 * Compared: r11..r15, pr, FR13..FR15, SR.T, the out-of-window counter and the
 * header table / SQ cursor / frame RAM. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable_fp.h"
#include "glyph_quad.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C0C13C4u
#define RETURN_PC 0x0C0ABCDEu
#define RAM_BASE  0x0C010000u
#define RAM_SIZE  0x400000u
#define IMG_OFF   (0x0C010000u - RAM_BASE)
#define IMG_LEN   0x120000u
#define OBJ       0x0C200000u
#define CTX       0x0C201000u
#define SP0       0x0C210000u
#define IDX_TABLE 0x0C19E208u
#define HDR_TABLE 0x0C19E214u
#define SQ_STATE  0x0C16CA08u
#define HALF_CONST 0x0C03F978u
#define SCALE_X   0x0C0EA538u
#define SCALE_Y   0x0C0EA534u
#define SCALE_TAB 0x0C0EA668u
#define TINT_TAB  0x0C0EA634u
#define SPRITE_CELL_TABLE 0x0C2A620Cu
#define SHADE_FLAGS 0x0C29B864u
#define FPSCR     0x00040001u

static float *ram;
static float *at(uint32_t addr) { return (float *)((uint8_t *)ram + (addr - RAM_BASE)); }
static void w32(uint32_t addr, uint32_t v)
{
    uint8_t *p = (uint8_t *)at(addr);
    p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24);
}
static void wf(uint32_t addr, float v) { uint32_t u; memcpy(&u, &v, 4); w32(addr, u); }
static uint32_t r32(uint32_t addr)
{
    const uint8_t *p = (const uint8_t *)at(addr);
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) | ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}
static void wh(uint32_t addr, uint16_t v) { uint8_t *p = (uint8_t *)at(addr); p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); }
static void load_image(void)
{
    FILE *f = fopen("extract/exe/1ST_READ.unsc.bin", "rb");
    if (!f) { fprintf(stderr, "image absent\n"); exit(2); }
    if (fread((uint8_t *)ram + IMG_OFF, 1, IMG_LEN, f) != IMG_LEN) { fprintf(stderr, "image short\n"); exit(2); }
    fclose(f);
}
static void dev_write(void *ctx, uint32_t addr, unsigned size, uint32_t value)
{ (void)ctx; (void)addr; (void)size; (void)value; }

struct scenario { const char *name; uint32_t font, code, cursor, shade; int own_t; };

static void seed(const struct scenario *sc)
{
    memset(at(RAM_BASE), 0, RAM_SIZE);
    load_image();
    memset(at(SP0 - 112u), 0, 320);

    /* text context: colour at +36, selector at +0x24 */
    w32(CTX + 0x24, 0);
    wh(CTX + 36, 2);                       /* colour index 2 */

    /* sprite globals (as sprite_quad_native_replay) */
    { uint32_t base = IDX_TABLE; w32(base, 0x0C1A0000u); wh(0x0C1A0000u, 0); }
    { uint32_t base = HDR_TABLE; w32(base, 0x0C1A0200u);
      uint32_t h = 0x0C1A0200u; w32(h + 0, 0x80800000u); w32(h + 4, 0); w32(h + 8, 0); w32(h + 0x0C, 0);
      wf(h + 0x18, 0.5f); wf(h + 0x1C, 0.5f); w32(h + 0x14, 0); }
    { uint32_t sq = SQ_STATE; uint32_t cur = 0x0C160000u; w32(sq, cur); w32(cur, 0xE0000100u); w32(cur + 8, 0xE0000200u); }
    wf(HALF_CONST, 0.5f);
    wf(SCALE_X, 1.25f); wf(SCALE_Y, 0.75f);
    wf(SCALE_TAB + 0, 0.5f); wf(SCALE_TAB + 4, 2.0f);
    wf(TINT_TAB + 0, 1.0f); wf(TINT_TAB + 4, 0.5f); wf(TINT_TAB + 8, 0.25f);
    /* sprite cell table + shade flags */
    wh(SPRITE_CELL_TABLE + 0, 0);
    wh(SPRITE_CELL_TABLE + 2, 1);
    w32(SHADE_FLAGS, sc->shade);
}

static int run(const struct scenario *c)
{
    ram = malloc(RAM_SIZE);
    if (!ram) exit(2);
    seed(c);
    uint8_t *gsnap = malloc(RAM_SIZE);
    memcpy(gsnap, ram, RAM_SIZE);

    vf3_ram_win w[1] = {{0}};
    w[0].base = RAM_BASE; w[0].len = RAM_SIZE; w[0].data = (uint8_t *)ram;
    vf3_ram_map m = {0};
    m.wins = w; m.n = 1; m.device_write = dev_write;

    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < 16; ++i) s.v[i] = 0x12340000u + (uint32_t)i;
    s.v[4] = CTX; s.v[5] = c->cursor; s.v[6] = c->code; s.v[7] = c->font;
    s.v[15] = SP0; s.v[16] = RETURN_PC; s.v[17] = 0x60000000u; s.v[18] = FPSCR;
    s.v[VF3_REG_FR0 + 13] = 0x40000000u; s.v[VF3_REG_FR0 + 14] = 0x40800000u; s.v[VF3_REG_FR0 + 15] = 0x40A00000u;
    s.budget = 4000000u;
    vf3_family_override = NULL;
    const int ok = vf3_matrix_family(ENTRY, &s, &m);
    if (!ok || m.oob) { fprintf(stderr, "  %s: guest failed (ok=%d oob=%u)\n", c->name, ok, m.oob); free(ram); free(gsnap); return 1; }
    uint8_t *gout = malloc(RAM_SIZE);
    memcpy(gout, ram, RAM_SIZE);

    /* native side: restore the seed */
    memcpy(ram, gsnap, RAM_SIZE);
    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = ram; a.ram_base = RAM_BASE;
    for (int i = 0; i < 16; ++i) a.r[i] = 0x12340000u + (uint32_t)i;
    a.r[4] = CTX; a.r[5] = c->cursor; a.r[6] = c->code; a.r[7] = c->font;
    a.r[15] = SP0; a.pr = a.r[16] = RETURN_PC; a.sr = 0x60000000u; a.fpscr = FPSCR;
    a.fr[13] = vf3_aim_fbits(0x40000000u); a.fr[14] = vf3_aim_fbits(0x40800000u); a.fr[15] = vf3_aim_fbits(0x40A00000u);
    vf3_native_glyph_quad(&a);

    int bad = 0;
    for (int i = 11; i < 16; ++i) if (a.r[i] != s.v[i]) { if (bad < 8) fprintf(stderr, "  %s: r%d %08x/%08x\n", c->name, i, a.r[i], s.v[i]); bad++; }
    for (int i = 13; i < 16; ++i) if (vf3_aim_ubits(a.fr[i]) != s.v[21 + i]) { if (bad < 8) fprintf(stderr, "  %s: fr%d %08x/%08x\n", c->name, i, vf3_aim_ubits(a.fr[i]), s.v[21 + i]); bad++; }
    if (c->own_t && (a.sr & 1u) != (s.v[17] & 1u)) { fprintf(stderr, "  %s: SR.T %u/%u\n", c->name, a.sr & 1u, s.v[17] & 1u); bad++; }
    if (a.pr != RETURN_PC || s.pc != RETURN_PC) { fprintf(stderr, "  %s: pc %08x/%08x\n", c->name, a.pr, s.pc); bad++; }
    /* compare the header table, SQ cursor and the frame region */
    if (memcmp(gout, ram, RAM_SIZE) != 0) {
        for (uint32_t off = 0; off < RAM_SIZE; ++off)
            if (gout[off] != ram[off]) {
                if (bad < 8) fprintf(stderr, "  %s: RAM %08x native %02x guest %02x\n", c->name, RAM_BASE + off, ram[off], gout[off]);
                bad++;
                break;
            }
    }
    free(ram); free(gsnap); free(gout);
    if (bad) { printf("%s: FAIL (%d)\n", c->name, bad); return 1; }
    printf("%s: match\n", c->name);
    return 0;
}

int main(void)
{
    static const struct scenario cases[] = {
        { "ascii A",        0u,     65u, 0x0000u, 0u,    0 },
        { "ascii blank",    0u,     32u, 0x0000u, 0u,    1 },
        { "wide A",         0x4000u,65u, 0x0000u, 0u,    0 },
        { "narrow A",       0x53u,  65u, 0x0000u, 0u,    0 },
        { "narrow blank",   0x53u,  32u, 0x0000u, 0u,    1 },
        { "kana A",         0x4030u,100u, 0x0000u, 0u,    0 },
        { "ascii shaded",   0u,     65u, 0x0000u, 0x0100u, 0 },
        { "ascii ztilt",    0u,     74u, 0x0080u, 0x0C00u, 0 },
    };
    const size_t n = sizeof cases / sizeof cases[0];
    int fails = 0;
    for (size_t i = 0; i < n; ++i) fails += run(&cases[i]);
    if (fails) { printf("glyph_quad: %d/%zu failed\n", fails, n); return 1; }
    printf("glyph_quad: all match (%zu cases)\n", n);
    return 0;
}