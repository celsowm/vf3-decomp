/* Differential replay of the native motion-segment record sweep (0x8C0927E6,
 * src/native/record_sweep.c) against the retained generated body, run through
 * the default matrix-family router.
 *
 * The nine per-segment helpers (0x8C093xxx) are not modelled, so the fixture
 * keeps every segment's flags without bits 1/2 - the walk takes the store-flags
 * path (R9 = 88).  The image is loaded (the descriptor table 0x0C0FBB98); the
 * segments and records sit above it; the segment budget is the caller's stack
 * arg at sp+8.
 *
 * Compared: r9..r15, pr, SR.T, the exit PC and the segment RAM. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "record_sweep.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C0927E6u
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define REC       0x0C210000u
#define REC2      0x0C214000u
#define SEG       0x0C220000u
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
static void load_image(unsigned char *buf)
{
    FILE *f = fopen("extract/exe/1ST_READ.unsc.bin", "rb");
    if (!f) { fprintf(stderr, "image absent\n"); exit(2); }
    if (fread(buf + IMG_OFF, 1, IMG_LEN, f) != IMG_LEN) { fprintf(stderr, "image short\n"); exit(2); }
    fclose(f);
}

struct scenario { const char *name; uint16_t flags[4]; uint32_t budget; };

static void setup(unsigned char *g, const struct scenario *sc)
{
    memset(g, 0, SIZE);
    load_image(g);
    for (unsigned i = 0; i < 4; ++i) {
        p16(g, SEG + i * 88 + 52, sc->flags[i]);
        g[SEG + i * 88 - BASE + 55] = 0;       /* kind byte */
    }
    p32(g, STACK_TOP + 8, sc->budget);     /* the caller's budget arg */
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
    s.v[4] = REC; s.v[5] = REC2; s.v[6] = SEG;
    s.v[15] = STACK_TOP; s.v[16] = RETURN_PC; s.v[17] = 0x60000000u; s.v[18] = FPSCR;
    s.budget = 4000000u;
    vf3_family_override = NULL;
    const int ok = vf3_matrix_family(ENTRY, &s, &m);
    if (!ok || m.oob) { fprintf(stderr, "  %s: guest failed (ok=%d oob=%u)\n", c->name, ok, m.oob); free(g); free(n); return 1; }

    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = (float *)n; a.ram_base = BASE;
    for (int i = 0; i < 16; ++i) a.r[i] = 0x12340000u + (uint32_t)i;
    a.r[4] = REC; a.r[5] = REC2; a.r[6] = SEG; a.r[15] = STACK_TOP;
    a.pr = a.r[16] = RETURN_PC; a.sr = 0x60000000u; a.fpscr = FPSCR;
    vf3_native_record_sweep(&a);

    int bad = 0;
    for (int i = 9; i < 16; ++i) if (a.r[i] != s.v[i]) { if (bad < 8) fprintf(stderr, "  %s: r%d %08x/%08x\n", c->name, i, a.r[i], s.v[i]); bad++; }
    if ((a.sr & 1u) != (s.v[17] & 1u)) { fprintf(stderr, "  %s: SR.T %u/%u\n", c->name, a.sr & 1u, s.v[17] & 1u); bad++; }
    if (a.pr != RETURN_PC || s.pc != RETURN_PC) { fprintf(stderr, "  %s: pc %08x/%08x\n", c->name, a.pr, s.pc); bad++; }
    if (memcmp(g + (SEG - BASE), n + (SEG - BASE), 0x200u) != 0 ||
        memcmp(g + (STACK_TOP + 8 - BASE), n + (STACK_TOP + 8 - BASE), 4u) != 0) {
        for (uint32_t off = SEG - BASE; off < SEG - BASE + 0x200u; ++off)
            if (g[off] != n[off]) { if (bad < 8) fprintf(stderr, "  %s: RAM %08x native %02x guest %02x\n", c->name, BASE + off, n[off], g[off]); bad++; break; }
        if (memcmp(g + (STACK_TOP + 8 - BASE), n + (STACK_TOP + 8 - BASE), 4u) != 0) {
            fprintf(stderr, "  %s: budget native %08x guest %08x\n", c->name,
                    (uint32_t)n[STACK_TOP + 8 - BASE] | ((uint32_t)n[STACK_TOP + 9 - BASE] << 8) | ((uint32_t)n[STACK_TOP + 10 - BASE] << 16) | ((uint32_t)n[STACK_TOP + 11 - BASE] << 24),
                    (uint32_t)g[STACK_TOP + 8 - BASE] | ((uint32_t)g[STACK_TOP + 9 - BASE] << 8) | ((uint32_t)g[STACK_TOP + 10 - BASE] << 16) | ((uint32_t)g[STACK_TOP + 11 - BASE] << 24));
            bad++;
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
        { "walk then done",   {7u, 0u, 0u, 0u}, 2u },
        { "walk budget 1",    {7u, 7u, 7u, 0u}, 1u },
        { "walk budget 4",    {7u, 7u, 7u, 0u}, 4u },
        { "three live bud 2", {7u, 7u, 7u, 0u}, 2u },
        { "first done",       {0u, 0u, 0u, 0u}, 2u },
    };
    const size_t n = sizeof cases / sizeof cases[0];
    int fails = 0;
    for (size_t i = 0; i < n; ++i) fails += run(&cases[i]);
    if (fails) { printf("record_sweep: %d/%zu failed\n", fails, n); return 1; }
    printf("record_sweep: all match (%zu cases)\n", n);
    return 0;
}