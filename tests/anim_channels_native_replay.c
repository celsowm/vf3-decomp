/* Differential replay of the native 63-channel animation sampler (0x8C09D670,
 * src/native/anim_channels.c) against the retained generated body, run through
 * the default matrix-family router.
 *
 * The record (r4), the output-cursor cell (r5) and the animation record it
 * points at sit above the 1ST_READ image (which carries the routine's literal
 * pool and the FINISH leaf 0x8C09D408).  The fixture lays out a 63-entry type
 * array and, per kind, the stream / key-count / data cursors the body walks.
 *
 * Compared: r8..r15, pr, FR4..FR11, SR.T, the out-of-window counter and the
 * output buffer / record / animation-record RAM. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "anim_channels.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C09D670u
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define OBJ       0x0C210000u
#define REC       0x0C218000u
#define CELL      0x0C219000u
#define OUTBUF    0x0C21A000u
#define STREAM    0x0C21B000u
#define KEYCNT    0x0C21B100u
#define DATA      0x0C21B200u
#define STACK_TOP 0x0C108000u
#define FPSCR     0x00040001u

static void p32(unsigned char *g, uint32_t a, uint32_t v)
{
    unsigned char *p = g + (a - BASE);
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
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

/* kind: 0 = all type 0, 1 = all type 1 (stream floats), 2 = all type 2 (linear
 * keyed, 2 keys), 3 = all type 3 (cubic keyed, 2 keys). */
struct scenario { const char *name; int kind; uint32_t time; };

static void setup(unsigned char *g, const struct scenario *sc)
{
    memset(g, 0, SIZE);
    load_image(g);
    p16(g, OBJ + 0x1A00, 100);              /* frame length <= 255 */
    p32(g, OBJ + 0x1D00, REC);
    p32(g, REC + 0, STREAM);
    p32(g, REC + 4, KEYCNT);
    p32(g, REC + 8, DATA);
    p32(g, CELL, OUTBUF);

    for (unsigned ch = 0; ch < 63; ++ch) {
        g[REC - BASE + 12 + ch] = (uint8_t)sc->kind;
    }
    if (sc->kind == 1) {
        for (unsigned i = 0; i < 63; ++i) pf(g, DATA + i * 4, 1.0f + (float)i);
    } else if (sc->kind == 2 || sc->kind == 3) {
        /* 2 keys per channel; key times 10 and 20 (1/256 units) in KEYCNT;
         * stream holds the per-channel key count (2); data holds the values. */
        for (unsigned ch = 0; ch < 64; ++ch) {
            g[STREAM - BASE + ch] = 2;                  /* n keys (stream pre-increments) */
            g[KEYCNT - BASE + ch * 2 + 0] = 10;
            g[KEYCNT - BASE + ch * 2 + 1] = 20;
        }
        g[STREAM - BASE + 0] = 0;                        /* distinct: the pre-increment must skip it */
        uint32_t d = DATA;
        for (unsigned ch = 0; ch < 64; ++ch) {
            if (sc->kind == 2) {
                for (unsigned k = 0; k < 8; ++k) pf(g, d + k * 4, (float)(ch * 10 + k));
                d += 8 * 4;
            } else {
                for (unsigned k = 0; k < 16; ++k) pf(g, d + k * 4, (float)(ch * 10 + k) * 0.5f);
                d += 16 * 4;
            }
        }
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
    s.v[4] = OBJ;
    s.v[5] = CELL;
    s.v[6] = c->time;
    s.v[15] = STACK_TOP;
    s.v[16] = RETURN_PC;
    s.v[17] = 0x60000000u;
    s.v[18] = FPSCR;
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
    a.r[4] = OBJ; a.r[5] = CELL; a.r[6] = c->time; a.r[15] = STACK_TOP;
    a.pr = a.r[16] = RETURN_PC;
    a.sr = 0x60000000u; a.fpscr = FPSCR;
    vf3_native_anim_channels(&a);

    int bad = 0;
    for (int i = 8; i < 16; ++i) {
        if (a.r[i] != s.v[i]) {
            if (bad < 8) fprintf(stderr, "  %s: r%d native %08x guest %08x\n", c->name, i, a.r[i], s.v[i]);
            bad++;
        }
    }
    for (int i = 4; i < 12; ++i) {
        uint32_t nu = vf3_aim_ubits(a.fr[i]), gu = s.v[21 + i];
        if (nu != gu) {
            if (bad < 8) fprintf(stderr, "  %s: fr%d native %08x guest %08x\n", c->name, i, nu, gu);
            bad++;
        }
    }
    if ((a.sr & 1u) != (s.v[17] & 1u)) { fprintf(stderr, "  %s: SR.T %u/%u\n", c->name, a.sr & 1u, s.v[17] & 1u); bad++; }
    if (a.pr != RETURN_PC || s.pc != RETURN_PC) { fprintf(stderr, "  %s: exit pc %08x/%08x\n", c->name, a.pr, s.pc); bad++; }
    /* the outputs live in the output buffer, the object record, the anim
     * record and the cursor cell; the dead stack words below the frame are the
     * helper's own. */
    struct { uint32_t addr, len; } regions[] = {
        { OUTBUF, 0x400u }, { OBJ, 0x2000u }, { REC, 0x200u }, { CELL, 0x10u },
    };
    for (size_t r = 0; r < sizeof regions / sizeof regions[0]; ++r)
        for (uint32_t off = regions[r].addr - BASE; off < regions[r].addr - BASE + regions[r].len; ++off)
            if (g[off] != n[off]) {
                if (bad < 8) fprintf(stderr, "  %s: RAM %08x native %02x guest %02x\n", c->name, BASE + off, n[off], g[off]);
                bad++;
                break;
            }
    free(g); free(n);
    if (bad) { printf("%s: FAIL (%d)\n", c->name, bad); return 1; }
    printf("%s: match\n", c->name);
    return 0;
}

int main(void)
{
    static const struct scenario cases[] = {
        { "all type 0",       0, 0u },
        { "all type 1",       1, 0u },
        { "type 1, t=5",      1, 5u },
        { "linear type 2",    2, 15u },
        { "linear t=10",      2, 10u },
        { "cubic hit t=2560", 3, 2560u },
        { "cubic hit t=5120", 3, 5120u },
        { "cubic miss t=2816",3, 2816u },
    };
    const size_t n = sizeof cases / sizeof cases[0];
    int fails = 0;
    for (size_t i = 0; i < n; ++i) fails += run(&cases[i]);
    if (fails) { printf("anim_channels: %d/%zu failed\n", fails, n); return 1; }
    printf("anim_channels: all match (%zu cases)\n", n);
    return 0;
}