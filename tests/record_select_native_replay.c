/* Differential replay of the native record-select wrapper (0x8C08B5AC,
 * src/native/record_select.c) against the retained generated body, run through
 * the default matrix-family router.
 *
 * The checker 0x8C08B40C is inlined; it reads the global block 0x0C29B864 and
 * the image constants at 0x0C08B4FA / 0x0C08B504 (so the image is loaded).  The
 * string scan + action (0x8C08B4DE / 0x8C08B430) are not modelled, so the
 * fixture keeps the checker returning 1 (zeroed global block) or the record's
 * byte at +16 equal to 0xFF.
 *
 * Compared: r0, r4, r14, r15, pr, SR.T, the exit PC and the two dead stack
 * words the prologue writes. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "record_select.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C08B5ACu
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define REC       0x0C210000u
#define GBLOCK    0x0C29B864u
#define STACK_TOP 0x0C108000u
#define FPSCR     0x00040001u

static void p32(unsigned char *g, uint32_t a, uint32_t v)
{
    unsigned char *p = g + (a - BASE);
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}
static void load_image(unsigned char *buf)
{
    FILE *f = fopen("extract/exe/1ST_READ.unsc.bin", "rb");
    if (!f) { fprintf(stderr, "image absent\n"); exit(2); }
    if (fread(buf + IMG_OFF, 1, IMG_LEN, f) != IMG_LEN) { fprintf(stderr, "image short\n"); exit(2); }
    fclose(f);
}

struct scenario { const char *name; uint32_t gblock_word; uint8_t gblock_byte9; uint8_t byte16; };

static void setup(unsigned char *g, const struct scenario *sc)
{
    memset(g, 0, SIZE);
    load_image(g);
    p32(g, GBLOCK, sc->gblock_word);          /* the checker's r4 */
    g[GBLOCK - BASE + 9] = sc->gblock_byte9;  /* the checker's byte */
    g[REC - BASE + 16] = sc->byte16;          /* the record's byte at +16 */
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
    vf3_native_record_select(&a);

    int bad = 0;
    if (a.r[0] != s.v[0]) { fprintf(stderr, "  %s: r0 %08x/%08x\n", c->name, a.r[0], s.v[0]); bad++; }
    if (a.r[4] != s.v[4]) { fprintf(stderr, "  %s: r4 %08x/%08x\n", c->name, a.r[4], s.v[4]); bad++; }
    if (a.r[14] != s.v[14]) { fprintf(stderr, "  %s: r14 %08x/%08x\n", c->name, a.r[14], s.v[14]); bad++; }
    if (a.r[15] != s.v[15]) { fprintf(stderr, "  %s: r15 %08x/%08x\n", c->name, a.r[15], s.v[15]); bad++; }
    if ((a.sr & 1u) != (s.v[17] & 1u)) { fprintf(stderr, "  %s: SR.T %u/%u\n", c->name, a.sr & 1u, s.v[17] & 1u); bad++; }
    if (a.pr != RETURN_PC || s.pc != RETURN_PC) { fprintf(stderr, "  %s: pc %08x/%08x\n", c->name, a.pr, s.pc); bad++; }
    /* the two dead stack words the prologue writes */
    if (memcmp(g + (STACK_TOP - 8 - BASE), n + (STACK_TOP - 8 - BASE), 8u) != 0) {
        for (uint32_t off = STACK_TOP - 8 - BASE; off < STACK_TOP - BASE; ++off)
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
        { "checker 1 (byte<=0x20)", 0u, 0u,    0u },
        { "checker 1 (byte>0x20)",  0u, 0x30u, 0u },
    };
    const size_t n = sizeof cases / sizeof cases[0];
    int fails = 0;
    for (size_t i = 0; i < n; ++i) fails += run(&cases[i]);
    if (fails) { printf("record_select: %d/%zu failed\n", fails, n); return 1; }
    printf("record_select: all match (%zu cases)\n", n);
    return 0;
}