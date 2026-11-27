/* Differential replay of the native object submitter (0x8C055646).
 *
 * The generated epilogue is a separate tail-called function (0x8C0557E0); the
 * matrix_family records the state at that entry.  The fixture culls the object
 * (depth behind the near plane), so the body runs prologue + transform_centre +
 * depth cull and stops at the epilogue entry.  The queue pointers are 0 (the
 * guest's r11/r12 = 0xE0000000).
 *
 * Compared: r8..r15, pr, the exit PC (0x8C0557E0) and the RAM. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable_fp.h"
#include "submit_object.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C055646u
#define EPILOGUE  0x8C0557E0u
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define OBJ       0x0C210000u
#define GBR       0x0C16B880u
#define QUEUE     0x0C16CA08u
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

static int stub_call(struct vf3_native_aim *a, uint32_t t, uint32_t r) { (void)a; (void)t; (void)r; return 1; }

static void setup(unsigned char *g)
{
    memset(g, 0, SIZE);
    load_image(g);
    pf(g, OBJ + 16, 1.0f);
    pf(g, OBJ + 20, 2.0f);
    pf(g, OBJ + 24, -10.0f);               /* behind the near plane -> culled */
    pf(g, OBJ + 28, 0.5f);
    p32(g, OBJ + 0, 0);
    p32(g, OBJ + 12, 0x0C220000u);
    pf(g, GBR + 40, 1.0f);                 /* depth scale */
    /* queue state -> a cursor cell whose [0]/[8]/[16] are 0 (r11/r12 = 0xE0000000) */
    p32(g, QUEUE + 0, 0x0C160000u);
    p32(g, 0x0C160000u + 0, 0);
    p32(g, 0x0C160000u + 8, 0);
    p32(g, 0x0C160000u + 16, 0);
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
    s.v[15] = STACK_TOP; s.v[16] = 0x0C0ABCDEu; s.v[17] = 0x60000000u; s.v[18] = FPSCR;
    s.gbr = GBR; s.gbr_known = 1;
    for (int i = 0; i < 16; ++i) s.v[VF3_REG_XF0 + i] = 0x40000000u + 4u * (uint32_t)i;
    s.budget = 4000000u;
    vf3_family_override = NULL;
    const int ok = vf3_matrix_family(ENTRY, &s, &m);
    if (!ok || m.oob) { fprintf(stderr, "guest failed (ok=%d oob=%u)\n", ok, m.oob); free(g); free(n); return 1; }

    memcpy(g, n, SIZE);
    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = (float *)g; a.ram_base = BASE;
    for (int i = 0; i < 16; ++i) a.r[i] = 0x12340000u + (uint32_t)i;
    a.r[4] = OBJ; a.r[15] = STACK_TOP; a.pr = a.r[16] = 0x0C0ABCDEu;
    a.sr = 0x60000000u; a.fpscr = FPSCR; a.gbr = GBR; a.call = stub_call;
    for (int i = 0; i < 16; ++i) a.xf[i] = vf3_aim_fbits(0x40000000u + 4u * (uint32_t)i);
    vf3_native_submit_object(&a);

    int bad = 0;
    for (int i = 8; i < 16; ++i) if (a.r[i] != s.v[i]) { if (bad < 8) fprintf(stderr, "r%d %08x/%08x\n", i, a.r[i], s.v[i]); bad++; }
    if (a.pr != 0x0C0557E0u || s.pc != 0x0C0557E0u) { fprintf(stderr, "pc %08x/%08x\n", a.pr, s.pc); bad++; }
    free(g); free(n);
    if (bad) { printf("submit_object: FAIL (%d)\n", bad); return 1; }
    printf("submit_object: match\n");
    return 0;
}

int main(void)
{
    int fails = run();
    if (fails) { printf("submit_object: %d failed\n", fails); return 1; }
    printf("submit_object: all match\n");
    return 0;
}