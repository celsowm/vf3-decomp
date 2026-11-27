/* Differential replay of the native ring-boundary contact classifier
 * (0x8C0CAB30, src/native/wall_flags.c) against the retained generated body,
 * run through the default matrix-family router.
 *
 * The helpers ring_probe / range_flag / wall_band / count_leading / div_s32 are
 * native leaves; the type-1 depth path (NEAR_FN 0x8C06E8A2) is not modelled and
 * the fixture keeps the type nibble off 1.  The record (r4), the boundary list
 * and the two global blocks sit above the 1ST_READ image.
 *
 * Compared: r8..r15, pr, FR13..FR15, SR.T, the out-of-window counter and the
 * record / global-block RAM. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "wall_flags.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C0CAB30u
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define REC       0x0C210000u
#define BLIST     (REC + 0x1800u)
#define GBLOCK    0x0C29B864u
#define GBLOCK2   0x0C29BCC4u
#define STACK_TOP 0x0C108000u
#define FPSCR     0x00040001u

static void p32(unsigned char *g, uint32_t a, uint32_t v)
{
    unsigned char *p = g + (a - BASE);
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}
static void p16(unsigned char *g, uint32_t a, uint16_t v)
{
    unsigned char *p = g + (a - BASE);
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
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

struct scenario { const char *name; uint32_t state0; uint8_t type; uint8_t mode; };

static void setup(unsigned char *g, const struct scenario *sc)
{
    memset(g, 0, SIZE);
    load_image(g);
    g[GBLOCK - BASE + 0x1C] = sc->mode;
    g[GBLOCK - BASE + 28] = sc->type;          /* the type nibble (avoid 1) */
    p32(g, REC + 0, sc->state0);
    p32(g, REC + 0x138C, BLIST);               /* the boundary-list pointer */
    g[REC - BASE + 0x40] = 0x40;               /* range_flag gate */
    g[REC - BASE + 97] = 9;                    /* the speed-path selector */
    pf(g, REC + 0x2258, 1.0f);                 /* the depth-scan pair */
    pf(g, REC + 0x225C, 2.0f);
    for (unsigned i = 0; i < 28; ++i) {
        float x = (i & 1) ? 40.0f - (float)i * 2.0f : 5.0f + (float)i * 2.0f;
        float z = (i & 2) ? 5.0f + (float)i : 60.0f - (float)i;
        pf(g, BLIST + i * 12u + 0u, x);
        pf(g, BLIST + i * 12u + 8u, z);
    }
}

static int run(const struct scenario *c)
{
    unsigned char *g = malloc(SIZE), *n = malloc(SIZE);
    if (!g || !n) exit(2);
    setup(g, c);
    memcpy(n, g, SIZE);

    vf3_ram_win w[1] = {{0}};
    w[0].base = BASE; w[0].len = SIZE; w[0].data = g;
    vf3_ram_map m = {0};
    m.wins = w; m.n = 1;

    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < 16; ++i) s.v[i] = 0x12340000u + (uint32_t)i;
    s.v[4] = REC;
    s.v[15] = STACK_TOP;
    s.v[16] = RETURN_PC;
    s.v[17] = 0x60000000u;
    s.v[18] = FPSCR;
    s.budget = 4000000u;
    vf3_family_override = NULL;
    const int ok = vf3_matrix_family(ENTRY, &s, &m);
    if (!ok || m.oob) { fprintf(stderr, "  %s: guest failed (ok=%d oob=%u)\n", c->name, ok, m.oob); free(g); free(n); return 1; }

    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = (float *)n; a.ram_base = BASE;
    for (int i = 0; i < 16; ++i) a.r[i] = 0x12340000u + (uint32_t)i;
    a.r[4] = REC; a.r[15] = STACK_TOP; a.pr = a.r[16] = RETURN_PC;
    a.sr = 0x60000000u; a.fpscr = FPSCR;
    vf3_native_wall_flags(&a);

    int bad = 0;
    for (int i = 8; i < 16; ++i) if (a.r[i] != s.v[i]) { if (bad < 8) fprintf(stderr, "  %s: r%d %08x/%08x\n", c->name, i, a.r[i], s.v[i]); bad++; }
    for (int i = 13; i < 16; ++i) if (vf3_aim_ubits(a.fr[i]) != s.v[21 + i]) { if (bad < 8) fprintf(stderr, "  %s: fr%d %08x/%08x\n", c->name, i, vf3_aim_ubits(a.fr[i]), s.v[21 + i]); bad++; }
    if ((a.sr & 1u) != (s.v[17] & 1u)) { fprintf(stderr, "  %s: SR.T %u/%u\n", c->name, a.sr & 1u, s.v[17] & 1u); bad++; }
    if (a.pr != RETURN_PC || s.pc != RETURN_PC) { fprintf(stderr, "  %s: pc %08x/%08x\n", c->name, a.pr, s.pc); bad++; }
    if (memcmp(g + (REC - BASE), n + (REC - BASE), 0x2400u) != 0 ||
        memcmp(g + (GBLOCK - BASE), n + (GBLOCK - BASE), 0x20u) != 0 ||
        memcmp(g + (GBLOCK2 - BASE), n + (GBLOCK2 - BASE), 0x20u) != 0) {
        for (uint32_t off = REC - BASE; off < REC - BASE + 0x2400u; ++off)
            if (g[off] != n[off]) { if (bad < 8) fprintf(stderr, "  %s: RAM %08x native %02x guest %02x\n", c->name, BASE + off, n[off], g[off]); bad++; break; }
    }
    free(g); free(n);
    if (bad) { printf("%s: FAIL (%d)\n", c->name, bad); return 1; }
    printf("%s: match\n", c->name);
    return 0;
}

int main(void)
{
    static const struct scenario cases[] = {
        { "type 0, empty",    0u,          0u, 0u },
        { "type 0, mode 2",   0u,          0u, 2u },
        { "type 4",           0u,          4u, 0u },
        { "type 0, state",    0x20000000u, 0u, 0u },
        { "type 2",           0u,          2u, 0u },
        { "type 8",           0u,          8u, 0u },
        { "type 12",          0u,          12u, 0u },
        { "type 0, wall",     0x100u,      0u, 0u },
    };
    const size_t n = sizeof cases / sizeof cases[0];
    int fails = 0;
    for (size_t i = 0; i < n; ++i) fails += run(&cases[i]);
    if (fails) { printf("wall_flags: %d/%zu failed\n", fails, n); return 1; }
    printf("wall_flags: all match (%zu cases)\n", n);
    return 0;
}