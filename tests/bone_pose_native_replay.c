/* Differential replay of the native bone-matrix builder (0x8C091438). */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable_fp.h"
#include "bone_pose.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C091438u
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define OBJ       0x0C210000u
#define GBASE     0x0C220000u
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
    p32(g, 0x0C29BB84 + 32, GBASE);
    p32(g, 0x0C29BB84 + 16, OBJ);
    p32(g, GBASE + 0x37C, 0);
    p32(g, GBASE + 0x384, GBASE + 0x400);
    p32(g, GBASE + 0x388, GBASE + 0x440);
    p32(g, 0x0C29B864 + 0, 0x40000u);
    p32(g, 0x0C29B864 + 4, 0);
    g[0x0C29B864 - BASE + 28] = 0;
    p32(g, 0x0C2A0978, 0);
    p32(g, 0x0C19D2E4 + 0, GBASE + 0x800);
    p32(g, 0x0C19D2E4 + 4, GBASE + 0x800);
    p32(g, 0x0C19D2E4 + 8, GBASE + 0x800);
    p32(g, OBJ + 96, 0);
    pf(g, OBJ + 0x1594, 1.0f);
    p32(g, OBJ + 0x18C4, 0);
    pf(g, OBJ + 0x380, 1.0f);
    for (unsigned k = 0; k < 16; ++k) { pf(g, GBASE + 0x400 + k * 4, 1.0f + (float)k); pf(g, OBJ + 0x7C0 + k * 4, 2.0f + (float)k); }
    pf(g, 0x0C0917F4, 0.25f);              /* the 0x0C mirror constant */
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
    s.v[4] = OBJ;
    s.v[15] = STACK_TOP; s.v[16] = RETURN_PC; s.v[17] = 0x60000000u; s.v[18] = FPSCR;
    for (int i = 0; i < 16; ++i) s.v[VF3_REG_XF0 + i] = 0x40000000u + 4u * (uint32_t)i;
    s.budget = 4000000u;
    vf3_family_override = NULL;
    const int ok = vf3_matrix_family(ENTRY, &s, &m);
    if (!ok || m.oob) { fprintf(stderr, "guest failed (ok=%d oob=%u)\n", ok, m.oob); free(g); free(n); return 1; }
    uint8_t *gout = malloc(SIZE);
    memcpy(gout, g, SIZE);

    memcpy(g, n, SIZE);
    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = (float *)g; a.ram_base = BASE;
    for (int i = 0; i < 16; ++i) a.r[i] = 0x12340000u + (uint32_t)i;
    a.r[4] = OBJ; a.r[15] = STACK_TOP; a.pr = a.r[16] = RETURN_PC;
    a.sr = 0x60000000u; a.fpscr = FPSCR;
    for (int i = 0; i < 16; ++i) a.xf[i] = vf3_aim_fbits(0x40000000u + 4u * (uint32_t)i);
    vf3_native_bone_pose(&a);

    int bad = 0;
    for (int i = 8; i < 16; ++i) if (a.r[i] != s.v[i]) { if (bad < 8) fprintf(stderr, "r%d %08x/%08x\n", i, a.r[i], s.v[i]); bad++; }
    for (int i = 13; i < 16; ++i) if (vf3_aim_ubits(a.fr[i]) != s.v[21 + i]) { if (bad < 8) fprintf(stderr, "fr%d %08x/%08x\n", i, vf3_aim_ubits(a.fr[i]), s.v[21 + i]); bad++; }
    for (int i = 0; i < 16; ++i) if (vf3_aim_ubits(a.xm[i]) != s.v[37 + i]) { if (bad < 8) fprintf(stderr, "xm%d %08x/%08x\n", i, vf3_aim_ubits(a.xm[i]), s.v[37 + i]); bad++; }
    if (a.pr != RETURN_PC || s.pc != RETURN_PC) { fprintf(stderr, "pc %08x/%08x\n", a.pr, s.pc); bad++; }
    free(g); free(n); free(gout);
    if (bad) { printf("bone_pose: FAIL (%d)\n", bad); return 1; }
    printf("bone_pose: match\n");
    return 0;
}

int main(void)
{
    int fails = run();
    if (fails) { printf("bone_pose: %d failed\n", fails); return 1; }
    printf("bone_pose: all match\n");
    return 0;
}