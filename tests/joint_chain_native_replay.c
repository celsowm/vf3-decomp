/* Differential replay of the native joint-chain poser (0x8C091C20,
 * src/native/joint_chain.c) against the retained generated body.
 *
 * The fixture's slot-table node is null, so the part-drawing trampoline leaves
 * early (no drawing callbacks).  The XMTRX is a->xm (push/pop save it, the
 * round-end reload restores the pushed value). */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable_fp.h"
#include "joint_chain.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C091C20u
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define REC       0x0C210000u
#define PART      0x0C220000u
#define SLOTBASE  0x0C230000u
#define CTL       0x0C19D2E4u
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

static void setup(unsigned char *g, uint32_t mirror)
{
    memset(g, 0, SIZE);
    load_image(g);
    p32(g, REC + 0xA4, PART);
    p32(g, REC + 0xA8, PART + 0x100);
    p16(g, PART, 0);                   /* header (node 0) */
    pf(g, PART + 0x100 + 0, 1.0f);
    pf(g, PART + 0x100 + 4, 2.0f);
    pf(g, PART + 0x100 + 8, 3.0f);
    pf(g, PART + 0x100 + 60, 4.0f);
    pf(g, PART + 0x100 + 64, 5.0f);
    for (unsigned r = 0; r < 5; ++r)
        for (unsigned k = 0; k < 5; ++k)
            p16(g, REC + 0x68 + r * 10 + k * 2, (uint16_t)(r * 5 + k));
    p32(g, 0x0C0A76C0, SLOTBASE);      /* slot table base (node 0) */
    p32(g, CTL + 0, SLOTBASE + 0x100);
    p32(g, CTL + 4, SLOTBASE + 0x40);
    p32(g, CTL + 8, SLOTBASE + 0x40);
    g[REC - BASE + 0x60] = (uint8_t)mirror;
}

static int run(uint32_t mirror)
{
    unsigned char *g = malloc(SIZE), *n = malloc(SIZE);
    if (!g || !n) exit(2);
    setup(g, mirror);
    memcpy(n, g, SIZE);

    vf3_ram_win w[1] = {{0}};
    w[0].base = BASE; w[0].len = SIZE; w[0].data = g;
    vf3_ram_map m = {0};
    m.wins = w; m.n = 1;

    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < 16; ++i) s.v[i] = 0x12340000u + (uint32_t)i;
    s.v[5] = REC; s.v[6] = PART; s.v[7] = mirror;
    s.v[15] = STACK_TOP; s.v[16] = RETURN_PC; s.v[17] = 0x60000000u; s.v[18] = FPSCR;
    for (int i = 0; i < 16; ++i) s.v[VF3_REG_XF0 + i] = 0x40000000u + 4u * (uint32_t)i;
    s.budget = 4000000u;
    vf3_family_override = NULL;
    const int ok = vf3_matrix_family(ENTRY, &s, &m);
    if (!ok || m.oob) { fprintf(stderr, "guest failed (ok=%d oob=%u)\n", ok, m.oob); free(g); free(n); return 1; }

    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = (float *)n; a.ram_base = BASE;
    for (int i = 0; i < 16; ++i) a.r[i] = 0x12340000u + (uint32_t)i;
    a.r[5] = REC; a.r[6] = PART; a.r[7] = mirror; a.r[15] = STACK_TOP;
    a.pr = a.r[16] = RETURN_PC; a.sr = 0x60000000u; a.fpscr = FPSCR;
    for (int i = 0; i < 16; ++i) a.xf[i] = vf3_aim_fbits(0x40000000u + 4u * (uint32_t)i);
    vf3_native_joint_chain(&a);

    int bad = 0;
    for (int i = 8; i < 16; ++i) if (a.r[i] != s.v[i]) { if (bad < 8) fprintf(stderr, "r%d %08x/%08x\n", i, a.r[i], s.v[i]); bad++; }
    for (int i = 13; i < 16; ++i) if (vf3_aim_ubits(a.fr[i]) != s.v[21 + i]) { if (bad < 8) fprintf(stderr, "fr%d %08x/%08x\n", i, vf3_aim_ubits(a.fr[i]), s.v[21 + i]); bad++; }
    for (int i = 0; i < 16; ++i) if (vf3_aim_ubits(a.xm[i]) != s.v[37 + i]) { if (bad < 8) fprintf(stderr, "xm%d %08x/%08x\n", i, vf3_aim_ubits(a.xm[i]), s.v[37 + i]); bad++; }
    if (a.pr != RETURN_PC || s.pc != RETURN_PC) { fprintf(stderr, "pc %08x/%08x\n", a.pr, s.pc); bad++; }
    (void)0;  /* exit SR.T is the round-end reload's transient compare */
    /* the pose record / part table RAM (the control block is the native's
     * in-struct stack, excluded) */
    if (memcmp(g + (REC - BASE), n + (REC - BASE), 0x2000u) != 0) {
        for (uint32_t off = REC - BASE; off < REC - BASE + 0x2000u; ++off)
            if (g[off] != n[off]) { if (bad < 8) fprintf(stderr, "RAM %08x native %02x guest %02x\n", BASE + off, n[off], g[off]); bad++; break; }
    }
    free(g); free(n);
    if (bad) { printf("mirror=%u: FAIL (%d)\n", mirror, bad); return 1; }
    printf("mirror=%u: match\n", mirror);
    return 0;
}

int main(void)
{
    int fails = run(0) + run(1);
    if (fails) { printf("joint_chain: %d failed\n", fails); return 1; }
    printf("joint_chain: all match\n");
    return 0;
}