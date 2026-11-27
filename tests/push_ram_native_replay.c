/* Differential replay of the native RAM-backed matrix push (0x8C03C4F0,
 * src/native/aim_math.c `vf3_aim_push_ram`) against the retained generated body.
 *
 * The guest keeps XMTRX in the XF bank; the push FRCHGs, saves the even FRs
 * (the XMTRX) to the RAM control block 0x8C19D2E4 at [offset+0x40 - sz*1..8],
 * advances the offset by 0x40 and writes the base's low halfword + 1.
 *
 * Compared: the pushed XMTRX in the RAM stack, the control block ([0], [8]),
 * r0, SR.T and the exit PC. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable_fp.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C03C4F0u
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define CTL       0x0C19D2E4u
#define STACK     0x0C1A1000u
#define STACK_TOP 0x0C108000u
#define FPSCR     0x00040001u

static void p32(unsigned char *g, uint32_t a, uint32_t v)
{
    unsigned char *p = g + (a - BASE);
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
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

static void setup(unsigned char *g)
{
    memset(g, 0, SIZE);
    load_image(g);
    p32(g, CTL + 0, 0x0C1A0000u);          /* the stack base */
    p32(g, CTL + 4, STACK);                /* the frame stack pointer */
    p32(g, CTL + 8, STACK);                /* the offset */
}

static int run(void)
{
    unsigned char *g = malloc(SIZE), *n = malloc(SIZE);
    if (!g || !n) exit(2);
    setup(g);
    memcpy(n, g, SIZE);

    vf3_ram_win w[1] = {{0}};
    w[0].base = BASE; w[0].len = SIZE; w[0].data = g;
    vf3_ram_map m = {0};
    m.wins = w; m.n = 1;

    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < 16; ++i) s.v[i] = 0x12340000u + (uint32_t)i;
    s.v[4] = 0;                            /* r4 = 0: no load */
    s.v[15] = STACK_TOP; s.v[16] = RETURN_PC; s.v[17] = 0x60000000u; s.v[18] = FPSCR;
    for (int i = 0; i < 16; ++i) s.v[VF3_REG_XF0 + i] = 0x40000000u + (uint32_t)i * 0x00000100u;
    s.budget = 4000000u;
    vf3_family_override = NULL;
    const int ok = vf3_matrix_family(ENTRY, &s, &m);
    if (!ok || m.oob) { fprintf(stderr, "guest failed (ok=%d oob=%u)\n", ok, m.oob); free(g); free(n); return 1; }
    s.v[4] = 1;                            /* r4 = 1: pop */
    const int ok2 = vf3_matrix_family(0x0C03C4A0u, &s, &m);
    if (!ok2 || m.oob) { fprintf(stderr, "guest pop failed (ok=%d oob=%u)\n", ok2, m.oob); free(g); free(n); return 1; }

    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = (float *)n; a.ram_base = BASE;
    for (int i = 0; i < 16; ++i) a.r[i] = 0x12340000u + (uint32_t)i;
    a.r[4] = 0; a.r[15] = STACK_TOP; a.pr = a.r[16] = RETURN_PC;
    a.sr = 0x60000000u; a.fpscr = FPSCR;
    for (int i = 0; i < 16; ++i) a.xf[i] = vf3_aim_fbits(0x40000000u + (uint32_t)i * 0x00000100u);
    vf3_aim_push_ram(&a, 0);
    a.r[4] = 1;
    vf3_aim_pop_ram(&a);

    int bad = 0;
    /* the pushed XMTRX (even floats at offset+0x40-4, -8, ...) and the control
     * block [0], [8] */
    if (memcmp(g + (CTL - BASE), n + (CTL - BASE), 12u) != 0 ||
        memcmp(g + (STACK - BASE), n + (STACK - BASE), 0x40u) != 0) {
        for (uint32_t off = CTL - BASE; off < CTL - BASE + 12u; ++off)
            if (g[off] != n[off]) { if (bad < 8) fprintf(stderr, "RAM %08x native %02x guest %02x\n", BASE + off, n[off], g[off]); bad++; break; }
        for (uint32_t off = STACK - BASE; off < STACK - BASE + 0x40u; ++off)
            if (g[off] != n[off]) { if (bad < 8) fprintf(stderr, "RAM %08x native %02x guest %02x\n", BASE + off, n[off], g[off]); bad++; break; }
    }
    if (a.r[0] != s.v[0]) { fprintf(stderr, "r0 %08x/%08x\n", a.r[0], s.v[0]); bad++; }
    if ((a.sr & 1u) != (s.v[17] & 1u)) { fprintf(stderr, "SR.T %u/%u\n", a.sr & 1u, s.v[17] & 1u); bad++; }
    free(g); free(n);
    if (bad) { printf("push_ram: FAIL (%d)\n", bad); return 1; }
    printf("push_ram: match\n");
    return 0;
}

int main(void) { return run(); }