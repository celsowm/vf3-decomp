/* Differential replay of the native 2D rotation helper (0x8C09553C,
 * src/native/rot_pair.c) against the retained generated body (the away_batch
 * carriers), run through the default matrix-family router.
 *
 * The guest side calls the sine and cosine through the router as the body does; the
 * native side calls the native leaves (sin_cos.c).  The pool words at 0x0C0956F0 /
 * 0x0C0956F4 are read from the 1ST_READ image (little-endian): 0x0C03A6E0 (sine) and
 * 0x0C03A140 (cosine).
 *
 * Compared (the contract the caller can observe): r8..r16, FR12..FR15, the exit PC
 * (the return address) and the whole RAM window.  r0..r7 and the other FR registers
 * are caller-saved scratch: the generated chain's sine/cosine callees leave their own
 * leftovers there, and the native leaves are not required to reproduce them. */
#include "fight/matrix_family.h"
#include "fight/readable.h"
#include "fight/family_hooks.h"
#include "fight/readable_fp.h"
#include "rot_pair.h"
#include "sin_cos.h"

#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BASE  0x0C010000u
#define SIZE  0x200000u
#define SP0   0x0C1F0000u
#define A_ADDR 0x0C180000u
#define B_ADDR 0x0C180010u
#define PR0   0x0C0ABCDEu
#define POOL_SIN 0x0C0956F0u
#define POOL_COS 0x0C0956F4u
#define SIN_ENTRY 0x0C03A6E0u
#define COS_ENTRY 0x0C03A140u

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
    /* the generated sine/cosine read their own literal pools from RAM: load the image */
    FILE *f = fopen("extract/exe/1ST_READ.unsc.bin", "rb");
    if (!f) { fprintf(stderr, "image absent: extract/exe/1ST_READ.unsc.bin\n"); exit(2); }
    if (fread(buf, 1, 0x120000u, f) != 0x120000u) { fprintf(stderr, "image short\n"); exit(2); }
    fclose(f);
}

struct scenario {
    const char *name;
    uint32_t angle;    /* r4, the low 16 bits are the angle */
    float av, bv;      /* the pair */
    uint32_t fpscr;
};

static const struct scenario cases[] = {
    { "zero angle",        0x0000u, 1.5f,  -2.25f, 0x00040001u },
    { "quarter turn",      0x4000u, 3.0f,   0.5f,  0x00040001u },
    { "half turn",         0x8000u, -4.0f,  1.25f, 0x00040001u },
    { "three-quarter",     0xC000u, 0.75f, -8.0f,  0x00040001u },
    { "generic angle",     0x1234u, 2.0f,   6.5f,  0x00040001u },
    { "negative wrap",     0xF000u, -1.0f,  3.0f,  0x00040001u },
    { "high mirror bit",   0xA5C3u, 10.0f, -0.125f, 0x00240001u },
    { "rm toward zero",    0x2468u, 1.0f,   1.0f,  0x00240001u },
    { "inexact products",  0x1B3Du, 1.0000001f, 0.3333333f, 0x00040001u },
    { "inexact negative",  0xD9A1u, -0.7777777f, 1.2345679f, 0x00040001u },
    { "full mantissas",    0x0F31u, 16777215.0f, 16777213.0f, 0x00040001u },
    { "full mantissas rm",  0x7E05u, 8388607.5f, -16777211.0f, 0x00240001u },
};

static int run(const struct scenario *c)
{
    unsigned char *g = calloc(1, SIZE), *n = calloc(1, SIZE);
    if (!g || !n) exit(2);
    load_image(g);
    p32(g, POOL_SIN, SIN_ENTRY);
    p32(g, POOL_COS, COS_ENTRY);
    pf(g, A_ADDR, c->av);
    pf(g, B_ADDR, c->bv);
    for (int i = 0; i < 16; ++i) p32(g, SP0 - 4u * (uint32_t)(i + 1), 0xA5000000u + (uint32_t)i);
    memcpy(n, g, SIZE);

    vf3_ram_win w[1] = {{0}};
    w[0].base = BASE; w[0].len = SIZE; w[0].data = g;
    vf3_ram_map m = {0};
    m.wins = w; m.n = 1;

    /* guest: the generated body through the router (no readable override) */
    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < 16; ++i) s.v[i] = 0x12340000u + (uint32_t)i;
    s.v[4] = c->angle;
    s.v[5] = A_ADDR;
    s.v[6] = B_ADDR;
    s.v[15] = SP0;
    s.v[16] = PR0;
    s.v[17] = 0x60000000u;
    s.v[18] = c->fpscr;
    for (int i = 0; i < 16; ++i) {
        float fv = (float)i / 8.0f - 0.5f;
        uint32_t u; memcpy(&u, &fv, 4);
        s.v[VF3_REG_FR0 + i] = u;
    }
    s.budget = 4000000u;
    vf3_family_override = NULL;
    const vf3_matrix_state initial = s;
    int ok = vf3_matrix_family(0x0C09553Cu, &s, &m);
    if (!ok || m.oob) {
        fprintf(stderr, "  %s: guest run failed (ok=%d oob=%u)\n", c->name, ok, m.oob);
        free(g); free(n);
        return 1;
    }

    /* native: the port on its own RAM copy */
    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = (float *)n; a.ram_base = BASE;
    for (int i = 0; i < 16; ++i) {
        a.r[i] = initial.v[i];
        a.fr[i] = 0.0f;
        uint32_t u = initial.v[VF3_REG_FR0 + i];
        memcpy(&a.fr[i], &u, 4);
    }
    a.r[4] = c->angle; a.r[5] = A_ADDR; a.r[6] = B_ADDR;
    a.r[15] = SP0; a.pr = a.r[16] = PR0;
    a.sr = 0x60000000u; a.fpscr = c->fpscr;
    a.r[16] = PR0;
    vf3_native_rot_pair(&a);

    int bad = 0;
    /* the callees on their own: the router's sine/cosine against the native leaves */
    for (int which = 0; which < 2; ++which) {
        vf3_matrix_state cs;
        memset(&cs, 0, sizeof cs);
        cs.v[4] = c->angle;
        cs.v[15] = SP0;
        cs.v[16] = PR0;
        cs.v[17] = 0x60000000u;
        cs.v[18] = c->fpscr;
        cs.budget = 4000000u;
        const uint32_t entry = which ? COS_ENTRY : SIN_ENTRY;
        unsigned char *cg = calloc(1, SIZE);
        if (!cg) exit(2);
        load_image(cg);
        p32(cg, POOL_SIN, SIN_ENTRY);
        p32(cg, POOL_COS, COS_ENTRY);
        vf3_ram_win cw[1] = {{0}};
        cw[0].base = BASE; cw[0].len = SIZE; cw[0].data = cg;
        vf3_ram_map cm = {0};
        cm.wins = cw; cm.n = 1;
        const int cok = vf3_matrix_family(entry, &cs, &cm);
        free(cg);
        if (!cok) {
            fprintf(stderr, "  %s: %s router callee failed\n", c->name, which ? "cos" : "sin");
            bad++;
            continue;
        }
        /* a private native RAM: the leaf writes its dead stack word, which must not reach `n` */
        unsigned char *cn = calloc(1, SIZE);
        if (!cn) exit(2);
        load_image(cn);
        p32(cn, POOL_SIN, SIN_ENTRY);
        p32(cn, POOL_COS, COS_ENTRY);
        vf3_native_aim ca;
        memset(&ca, 0, sizeof ca);
        ca.ram = (float *)cn; ca.ram_base = BASE;
        ca.r[4] = c->angle; ca.r[15] = SP0; ca.pr = ca.r[16] = PR0;
        ca.sr = 0x60000000u; ca.fpscr = c->fpscr;
        if (which) vf3_native_cos_u16(&ca); else vf3_native_sin_u16(&ca);
        free(cn);
        uint32_t nbits; memcpy(&nbits, &ca.fr[0], 4);
        if (nbits != cs.v[VF3_REG_FR0]) {
            if (bad < 8) fprintf(stderr, "  %s: %s FR0 native %08x router %08x\n", c->name, which ? "cos" : "sin", nbits, cs.v[VF3_REG_FR0]);
            bad++;
        }
    }
    for (int i = 8; i < 17; ++i) {
        if (a.r[i] != s.v[i]) {
            if (bad < 8) fprintf(stderr, "  %s: r%d native %08x guest %08x\n", c->name, i, a.r[i], s.v[i]);
            bad++;
        }
    }
    for (int i = 12; i < 16; ++i) {
        uint32_t nu; memcpy(&nu, &a.fr[i], 4);
        if (nu != s.v[VF3_REG_FR0 + i]) {
            if (bad < 8) fprintf(stderr, "  %s: fr%d native %08x guest %08x\n", c->name, i, nu, s.v[VF3_REG_FR0 + i]);
            bad++;
        }
    }
    if (s.pc != PR0) { fprintf(stderr, "  %s: exit pc %08x want %08x\n", c->name, s.pc, PR0); bad++; }
    if (memcmp(g, n, SIZE) != 0) {
        for (uint32_t off = 0; off < SIZE; ++off) {
            if (g[off] != n[off]) {
                if (bad < 8) fprintf(stderr, "  %s: RAM %08x native %02x guest %02x\n", c->name, BASE + off, n[off], g[off]);
                bad++;
            }
        }
    }
    (void)initial;
    free(g); free(n);
    if (bad) { printf("%s: FAIL (%d)\n", c->name, bad); return 1; }
    printf("%s: match\n", c->name);
    return 0;
}

int main(void)
{
    int fails = 0;
    const size_t n = sizeof cases / sizeof cases[0];
    for (size_t i = 0; i < n; ++i) fails += run(&cases[i]);
    if (fails) { printf("rot pair: %d/%u failed\n", fails, (unsigned)n); return 1; }
    printf("rot pair: all match (%u cases)\n", (unsigned)n);
    return 0;
}
