/* Differential replay of the native wall-band probe leaf (0x8C0BF4B2,
 * src/native/wall_band.c) against the retained generated body
 * (fight_adapters_2.c), run through the default matrix-family router.
 *
 * The pool words (0x0C0BF550 -> the global block 0x0C29B864, 0x0C0BF554 -> the
 * band table 0x0C10FCD4) and the table itself live in the 1ST_READ image, so
 * the image is loaded; the global block (above the image) carries the index
 * byte at +0x1C and r4 points at the output float.
 *
 * Compared: r0, r1, r4, r5, r15, pr (the return address), FR0, FR3, FR4, the SR
 * T bit, the out-of-window counter and the whole RAM window. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "wall_band.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C0BF4B2u
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define BLOCK     0x0C29B864u
#define OUT       0x0C214000u
#define STACK_TOP 0x0C108000u

static void p32(unsigned char *g, uint32_t a, uint32_t v)
{
    unsigned char *p = g + (a - BASE);
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}
static void pf(unsigned char *g, uint32_t a, float f)
{
    uint32_t u; memcpy(&u, &f, 4); p32(g, a, u);
}
static void load_image(unsigned char *buf)
{
    FILE *f = fopen("extract/exe/1ST_READ.unsc.bin", "rb");
    if (!f) { fprintf(stderr, "image absent\n"); exit(2); }
    if (fread(buf + IMG_OFF, 1, IMG_LEN, f) != IMG_LEN) { fprintf(stderr, "image short\n"); exit(2); }
    fclose(f);
}

struct scenario {
    const char *name;
    uint8_t index_byte;   /* the byte at block+0x1C (low nibble is the index) */
    float fr0, fr4;
    uint32_t fpscr;
};

static int run(const struct scenario *c)
{
    unsigned char *g = malloc(SIZE), *n = malloc(SIZE);
    if (!g || !n) exit(2);
    memset(g, 0, SIZE);
    load_image(g);
    g[BLOCK - BASE + 0x1C] = c->index_byte;
    pf(g, OUT, 0.0f);
    memcpy(n, g, SIZE);

    vf3_ram_win w[1] = {{0}};
    w[0].base = BASE; w[0].len = SIZE; w[0].data = g;
    vf3_ram_map m = {0};
    m.wins = w; m.n = 1;

    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < 16; ++i) s.v[i] = 0x12340000u + (uint32_t)i;
    s.v[4] = OUT;
    s.v[15] = STACK_TOP;
    s.v[16] = RETURN_PC;
    s.v[17] = 0x60000000u;
    s.v[18] = c->fpscr;
    s.v[21] = vf3_aim_ubits(c->fr0);
    s.v[21 + 4] = vf3_aim_ubits(c->fr4);
    s.budget = 4000000u;
    vf3_family_override = NULL;
    const int ok = vf3_matrix_family(ENTRY, &s, &m);
    if (!ok || m.oob) {
        fprintf(stderr, "  %s: guest run failed (ok=%d oob=%u)\n", c->name, ok, m.oob);
        free(g); free(n);
        return 1;
    }

    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = (float *)n; a.ram_base = BASE;
    for (int i = 0; i < 16; ++i) a.r[i] = 0x12340000u + (uint32_t)i;
    a.r[4] = OUT; a.r[15] = STACK_TOP; a.pr = a.r[16] = RETURN_PC;
    a.sr = 0x60000000u; a.fpscr = c->fpscr;
    a.fr[0] = c->fr0; a.fr[4] = c->fr4;
    vf3_native_wall_band(&a);

    int bad = 0;
    for (int i = 0; i < 6; ++i) {
        if (i == 4) continue;                          /* r4 is the input pointer, checked via RAM */
        if (a.r[i] != s.v[i]) {
            if (bad < 8) fprintf(stderr, "  %s: r%d native %08x guest %08x\n", c->name, i, a.r[i], s.v[i]);
            bad++;
        }
    }
    if (a.r[15] != s.v[15]) { fprintf(stderr, "  %s: r15 %08x/%08x\n", c->name, a.r[15], s.v[15]); bad++; }
    for (int i = 0; i < 5; ++i) {
        uint32_t nu = vf3_aim_ubits(a.fr[i]), gu = s.v[21 + i];
        if (nu != gu) {
            if (bad < 8) fprintf(stderr, "  %s: fr%d native %08x guest %08x\n", c->name, i, nu, gu);
            bad++;
        }
    }
    if ((a.sr & 1u) != (s.v[17] & 1u)) { fprintf(stderr, "  %s: SR.T %u/%u\n", c->name, a.sr & 1u, s.v[17] & 1u); bad++; }
    if (s.pc != RETURN_PC) { fprintf(stderr, "  %s: exit pc %08x\n", c->name, s.pc); bad++; }
    if (memcmp(g, n, SIZE) != 0) {
        for (uint32_t off = 0; off < SIZE; ++off)
            if (g[off] != n[off]) {
                if (bad < 8) fprintf(stderr, "  %s: RAM %08x native %02x guest %02x\n", c->name, BASE + off, n[off], g[off]);
                bad++;
                break;
            }
    }
    free(g); free(n);
    if (bad) { printf("%s: FAIL (%d)\n", c->name, bad); return 1; }
    printf("%s: match\n", c->name);
    return 0;
}

int main(void)
{
    static const struct scenario cases[] = {
        { "index 0",        0x00u, 1.0f,  2.0f,  0x00040001u },
        { "index 1",        0x01u, 3.0f,  0.5f,  0x00040001u },
        { "index 7",        0x07u, 2.0f,  4.0f,  0x00040001u },
        { "index 15",       0x0Fu, 1.5f,  1.5f,  0x00040001u },
        { "high nibble set",0xF3u, 2.5f,  0.25f, 0x00040001u },
        { "index 8 rm",     0x08u, 1.0f,  3.0f,  0x00240001u },
        { "index 4 inexact",0x04u, 0.1f,  0.2f,  0x00040001u },
        { "index 11 neg",   0x0Bu, -1.0f, 2.0f,  0x00040001u },
    };
    const size_t n = sizeof cases / sizeof cases[0];
    int fails = 0;
    for (size_t i = 0; i < n; ++i) fails += run(&cases[i]);
    if (fails) { printf("wall_band: %d/%zu failed\n", fails, n); return 1; }
    printf("wall_band: all match (%zu cases)\n", n);
    return 0;
}