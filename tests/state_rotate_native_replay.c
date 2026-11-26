/* Differential replay of the native fighter-vector rotator (0x8C06DEC6,
 * src/native/state_rotate.c) against the retained generated body (fight_adapters_0),
 * run through the default matrix-family router.
 *
 * Both sides run from the same RAM: the 1ST_READ image (the body reads its pool from
 * it), the global cell at 0x0C29BBA4 (holding the struct base) and a seeded fighter
 * struct at 0x0C29C000.  The helper
 * is the generated rotation on the guest side and the native rotation on the native
 * side.  Each case seeds the struct differently so both arms of the T test run.
 *
 * Compared: r8..r16, fr12..fr15, SR.T, the exit PC and the whole RAM window. */
#include "fight/matrix_family.h"
#include "fight/readable.h"
#include "fight/family_hooks.h"
#include "fight/readable_fp.h"
#include "state_rotate.h"

#include <fenv.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BASE  0x0C010000u
#define SIZE  0x400000u
#define SP0   0x0C1F0000u
#define PR0   0x0C0ABCDEu
#define GLOBAL 0x0C29BBA4u      /* the cell the pool points at: it holds the struct base */
#define STRUCT 0x0C29C000u      /* the struct itself */
#define STRUCT_LEN 0x400u

static void load_image(unsigned char *buf)
{
    FILE *f = fopen("extract/exe/1ST_READ.unsc.bin", "rb");
    if (!f) { fprintf(stderr, "image absent: extract/exe/1ST_READ.unsc.bin\n"); exit(2); }
    if (fread(buf, 1, 0x120000u, f) != 0x120000u) { fprintf(stderr, "image short\n"); exit(2); }
    fclose(f);
}

static void p32(unsigned char *g, uint32_t a, uint32_t v)
{
    unsigned char *p = g + (a - BASE);
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}

/* deterministic 32-bit LCG */
static uint32_t lcg(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return *s; }

/* seed the struct: a float in [-4, 4) for each word, and the angle at +30 */
static void seed_struct(unsigned char *g, uint32_t seed, uint32_t angle)
{
    uint32_t st = seed * 2654435761u + 1u;
    for (uint32_t off = 0; off < STRUCT_LEN; off += 4) {
        uint32_t r = lcg(&st);
        float f = ((float)(r >> 8) / (float)(1u << 24)) * 8.0f - 4.0f;
        uint32_t u; memcpy(&u, &f, 4);
        p32(g, STRUCT + off, u);
    }
    unsigned char *p = g + (STRUCT + 30u - BASE);
    p[0] = (unsigned char)angle; p[1] = (unsigned char)(angle >> 8);
}

struct scenario {
    const char *name;
    uint32_t angle;
    uint32_t fpscr;
    uint32_t seed;
};

static const struct scenario cases[] = {
    { "zero angle, seed 1",     0x0000u, 0x00040001u, 1 },
    { "quarter turn, seed 2",   0x4000u, 0x00040001u, 2 },
    { "half turn, seed 3",      0x8000u, 0x00040001u, 3 },
    { "three-quarter, seed 4",  0xC000u, 0x00040001u, 4 },
    { "generic, seed 5",        0x1234u, 0x00040001u, 5 },
    { "negative wrap, seed 6",  0xF000u, 0x00040001u, 6 },
    { "high mirror, seed 7",    0xA5C3u, 0x00240001u, 7 },
    { "rm toward zero, seed 8", 0x2468u, 0x00240001u, 8 },
    { "generic, seed 9",        0x0777u, 0x00040001u, 9 },
    { "generic, seed 10",       0x5A5Au, 0x00040001u, 10 },
    { "generic, seed 11",       0xB33Cu, 0x00040001u, 11 },
    { "generic, seed 12",       0x0F0Fu, 0x00240001u, 12 },
};

static int run(const struct scenario *c)
{
    unsigned char *g = calloc(1, SIZE), *n = calloc(1, SIZE);
    if (!g || !n) exit(2);
    load_image(g);
    p32(g, GLOBAL, STRUCT);
    seed_struct(g, c->seed, c->angle);
    memcpy(n, g, SIZE);
    for (int i = 0; i < 16; ++i) p32(g, SP0 - 4u * (uint32_t)(i + 1), 0xA5000000u + (uint32_t)i);
    memcpy(n, g, SIZE);

    vf3_ram_win w[1] = {{0}};
    w[0].base = BASE; w[0].len = SIZE; w[0].data = g;
    vf3_ram_map m = {0};
    m.wins = w; m.n = 1;

    /* the initial FR bank, shared by both sides */
    float fr0[16];
    for (int i = 0; i < 16; ++i) fr0[i] = (float)i / 8.0f - 0.5f;

    /* guest: the generated body through the router */
    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < 16; ++i) s.v[i] = 0x12340000u + (uint32_t)i;
    s.v[15] = SP0;
    s.v[16] = PR0;
    s.v[17] = 0x60000000u;
    s.v[18] = c->fpscr;
    for (int i = 0; i < 16; ++i) {
        uint32_t u; memcpy(&u, &fr0[i], 4);
        s.v[VF3_REG_FR0 + i] = u;
    }
    s.budget = 4000000u;
    vf3_family_override = NULL;
    int ok = vf3_matrix_family(0x0C06DEC6u, &s, &m);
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
        a.r[i] = 0x12340000u + (uint32_t)i;
        a.fr[i] = fr0[i];
    }
    a.r[15] = SP0; a.pr = a.r[16] = PR0;
    a.sr = 0x60000000u; a.fpscr = c->fpscr;
    vf3_native_state_rotate(&a);

    int bad = 0;
    for (int i = 8; i < 17; ++i) {
        if (a.r[i] != s.v[i]) {
            if (bad < 8) fprintf(stderr, "  %s: r%d native %08x guest %08x\n", c->name, i, a.r[i], s.v[i]);
            bad++;
        }
    }
    if ((a.sr & 1u) != (s.v[17] & 1u)) { if (bad < 8) fprintf(stderr, "  %s: T native %u guest %u\n", c->name, a.sr & 1u, s.v[17] & 1u); bad++; }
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
    if (fails) { printf("state rotate: %d/%u failed\n", fails, (unsigned)n); return 1; }
    printf("state rotate: all match (%u cases)\n", (unsigned)n);
    return 0;
}
