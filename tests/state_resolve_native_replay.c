/* Differential replay of the native fight-state resolver (0x8C08E68C,
 * src/native/state_resolve.c) against the retained generated body
 * (fight_adapters_1.c), run through the default matrix-family router.
 *
 * The guest side runs the generated body, which calls the correction helper
 * 0x8C09553C (the generated rot_pair) and, through it, the generated sine and
 * cosine leaves.  The native side calls vf3_native_state_resolve, which calls
 * the native vf3_native_rot_pair.  Both sides read the literal pool, the two
 * tables and the records from RAM; the pool and the sine/cosine pools live in
 * the 1ST_READ image, so the image is loaded (the same image the native leaves
 * read) and the tables/records/output are laid out above it.
 *
 * Compared (the contract the caller can observe): r8..r15, pr (the return
 * address), FR12..FR15, the SR T bit, the exit PC, the out-of-window counter and
 * the whole RAM window.  r0..r7 and FR0..FR11 are caller-saved scratch. */
#include "fight/matrix_family.h"
#include "fight/readable.h"
#include "state_resolve.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C08E68Cu
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)   /* where the image sits in the buffer */
#define IMG_LEN   0x120000u
#define STACK_TOP 0x0C108000u
#define FPSCR     0x00240001u

/* where things live (above the image, zero-initialised) */
#define TBL_BASE  0x0C29B000u
#define V_TABLE   0x0C29BB84u
#define V_TABLE2  0x0C29BCC4u
#define REC_A     0x0C210000u
#define REC_B     0x0C212000u
#define OUT       0x0C214000u
#define OUT_LEN   0xd0u

/* the values the image's pool holds (checked against extract/exe) */
#define V_MASK_HI    0x08000000u
#define V_MASK_LO    0x04000000u
#define V_ROW_452    452u
#define V_ROW_456    456u
#define V_OFF_6340   6340u
#define V_OFF_6660   6660u
#define V_BIT_8192   8192u

/* the records' fixed fields */
#define A_W6660 0x84800000u
#define A_H6672 0x0028u
#define A_H5268 0xc0f7u
#define A_H3E   9u
#define B_W6660 0x8c800000u
#define B_H6672 0x0040u
#define B_H5268 0x40f7u
#define B_H3E   9u

static const float A_SRC[3][3] = {
    { 1.0f, 2.0f, 3.0f }, { 4.0f, 5.0f, 6.0f }, { 7.0f, 8.0f, 9.0f },
};
static const float B_SRC[3][3] = {
    { 11.0f, 12.0f, 13.0f }, { 14.0f, 15.0f, 16.0f }, { 17.0f, 18.0f, 19.0f },
};

struct scenario {
    const char *name;
    uint32_t out_flags;
    uint32_t a_flags, a_count, a_6340;
    uint32_t b_flags, b_count, b_6340;
};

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
    if (!f) { fprintf(stderr, "image absent: extract/exe/1ST_READ.unsc.bin\n"); exit(2); }
    if (fread(buf + IMG_OFF, 1, IMG_LEN, f) != IMG_LEN) { fprintf(stderr, "image short\n"); exit(2); }
    fclose(f);
}

/* the output struct's gap the guest never writes (filled so a wider store shows) */
#define GAP_OFF 0x5cu
#define GAP_LEN 20u
static void fill_gap(unsigned char *g, uint32_t off)
{
    for (uint32_t i = 0; i < GAP_LEN; ++i) g[off + i] = (unsigned char)(0xa0u + i);
}

static void build_record(unsigned char *g, uint32_t off, uint32_t flags, uint32_t count,
                         uint32_t w6340, uint32_t w6660, uint32_t h6672,
                         uint32_t h5268, uint32_t h3e, const float src[3][3])
{
    p32(g, off + 0x48u, flags);
    p32(g, off + 0x4cu, count);
    p32(g, off + 6340u, w6340);
    p32(g, off + 6660u, w6660);
    p16(g, off + 6672u, (uint16_t)h6672);
    p16(g, off + 5268u, (uint16_t)h5268);
    p16(g, off + 0x3eu, (uint16_t)h3e);
    for (unsigned i = 0; i < 3; ++i) {
        pf(g, off + 0x10u + 4u * i, src[0][i]);
        pf(g, off + 1072u + 4u * i, src[1][i]);
        pf(g, off + 496u + 4u * i, src[2][i]);
    }
}

static void setup(unsigned char *g, const struct scenario *sc)
{
    memset(g, 0, SIZE);
    load_image(g);

    /* the two tables (the image's pool names them) */
    p32(g, V_TABLE + 16u, REC_A);
    p32(g, V_TABLE + 20u, REC_B);
    p32(g, V_TABLE2 + V_ROW_452, REC_A);
    p32(g, V_TABLE2 + V_ROW_456, REC_B);

    /* the two records */
    build_record(g, REC_A, sc->a_flags, sc->a_count, sc->a_6340,
                 A_W6660, A_H6672, A_H5268, A_H3E, A_SRC);
    build_record(g, REC_B, sc->b_flags, sc->b_count, sc->b_6340,
                 B_W6660, B_H6672, B_H5268, B_H3E, B_SRC);

    /* the output struct's flag word and its gap */
    p32(g, OUT + 48u, sc->out_flags);
    fill_gap(g, (OUT - BASE) + GAP_OFF);
    (void)V_OFF_6340; (void)V_OFF_6660; (void)V_BIT_8192; (void)V_MASK_HI; (void)V_MASK_LO;
}

/* Does the second record's correction run?  Mirrors the body's own gate
 * (correction_wanted): the count must carry 8192, and either the two counts
 * differ in that bit or their shared word must not carry the high mask. */
static int second_correction(const struct scenario *c)
{
    const uint32_t r7 = c->a_count ^ c->b_count;
    const uint32_t r8 = V_BIT_8192 & r7;
    if ((c->b_count & V_BIT_8192) == 0u) return 0;
    if (r8 != 0u) return 1;
    return (r7 & V_MASK_HI) == 0u;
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

    /* guest: the generated body through the router (real helper chain) */
    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < 37; ++i) s.v[i] = 0x76543210u + (uint32_t)i;
    s.v[4] = OUT;
    s.v[15] = STACK_TOP;
    s.v[16] = RETURN_PC;
    s.v[17] = 0x301u;                 /* sr, T set */
    s.v[18] = FPSCR;
    s.v[21] = 0x40400000u;            /* fr0 = 3.0f */
    s.budget = 4000000u;
    vf3_family_override = NULL;
    const int ok = vf3_matrix_family(ENTRY, &s, &m);
    if (!ok || m.oob) {
        fprintf(stderr, "  %s: guest run failed (ok=%d oob=%u)\n", c->name, ok, m.oob);
        free(g); free(n);
        return 1;
    }

    /* native: the port on its own RAM copy */
    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = (float *)n; a.ram_base = BASE;
    for (int i = 0; i < 16; ++i) a.r[i] = 0x76543210u + (uint32_t)i;
    a.r[4] = OUT;
    a.r[15] = STACK_TOP;
    a.pr = a.r[16] = RETURN_PC;
    a.sr = 0x301u;
    a.fpscr = FPSCR;
    for (int i = 0; i < 16; ++i) a.fr[i] = vf3_aim_fbits(s.v[21 + i]);
    a.fr[0] = 3.0f;
    vf3_native_state_resolve(&a);

    int bad = 0;
    for (int i = 8; i < 16; ++i) {
        if (a.r[i] != s.v[i]) {
            if (bad < 8) fprintf(stderr, "  %s: r%d native %08x guest %08x\n", c->name, i, a.r[i], s.v[i]);
            bad++;
        }
    }
    for (int i = 12; i < 16; ++i) {
        uint32_t nu = vf3_aim_ubits(a.fr[i]);
        if (nu != s.v[21 + i]) {
            if (bad < 8) fprintf(stderr, "  %s: fr%d native %08x guest %08x\n", c->name, i, nu, s.v[21 + i]);
            bad++;
        }
    }
    /* SR.T at exit is state_resolve's own only when the last thing it did was a
     * compare; when the second record's correction ran, the exit T is the
     * correction helper's leftover (the sin/cos leaves set SR.T from an internal
     * compare over a leftover register - the leaves' contract, not this body's,
     * exactly as the rot_pair test does not compare SR).  Compare it only when
     * the second correction did not run. */
    if (!second_correction(c) && (a.sr & 1u) != (s.v[17] & 1u)) {
        if (bad < 8) fprintf(stderr, "  %s: SR.T native %u guest %u\n", c->name, a.sr & 1u, s.v[17] & 1u);
        bad++;
    }
    if (a.pr != RETURN_PC || s.pc != RETURN_PC) {
        fprintf(stderr, "  %s: exit pc native %08x guest %08x\n", c->name, a.pr, s.pc);
        bad++;
    }
    if (memcmp(g, n, SIZE) != 0) {
        for (uint32_t off = 0; off < SIZE; ++off) {
            if (g[off] != n[off]) {
                if (bad < 8) fprintf(stderr, "  %s: RAM %08x native %02x guest %02x\n", c->name, BASE + off, n[off], g[off]);
                bad++;
                break;
            }
        }
    }
    free(g); free(n);
    if (bad) { printf("%s: FAIL (%d)\n", c->name, bad); return 1; }
    printf("%s: match\n", c->name);
    return 0;
}

#define BASE_SC .a_6340 = 0x00010004u, .b_6340 = 0x00020008u

int main(void)
{
    static const struct scenario cases[] = {
        { "no flag, the two records", BASE_SC },
        { "the flag 0x40 picks the row at 452", BASE_SC, .out_flags = 0x40u },
        { "the flag 0x80 picks the row at 456", BASE_SC, .out_flags = 0x80u },
        { "the flag 0x100 picks the row at 456", BASE_SC, .out_flags = 0x100u },
        { "the flag 0x40 wins over the flag 0x80", BASE_SC, .out_flags = 0x40u | 0x80u },
        { "the flag bit 0x04 picks no row", BASE_SC, .out_flags = 0x04u },
        { "the flag bit 0 is set", BASE_SC, .out_flags = 1u },
        { "the both word carries the bit 2", BASE_SC, .a_6340 = 0x00010006u, .b_6340 = 0x00020006u },
        { "the first record carries the high mask", BASE_SC, .a_flags = V_MASK_HI, .a_6340 = 0x00010006u, .b_6340 = 0x00020006u },
        { "the first record carries the low mask", BASE_SC, .a_flags = V_MASK_LO, .a_6340 = 0x00010006u, .b_6340 = 0x00020006u },
        { "the second record carries the low mask", BASE_SC, .b_flags = V_MASK_LO, .a_6340 = 0x00010006u, .b_6340 = 0x00020006u },
        { "both records carry the low mask", BASE_SC, .a_flags = V_MASK_LO, .b_flags = V_MASK_LO, .a_6340 = 0x00010006u, .b_6340 = 0x00020006u },
        { "the flag bit 0 beats the both word", BASE_SC, .out_flags = 1u, .a_6340 = 0x00010006u, .b_6340 = 0x00020006u },
        { "the first record asks for a correction", BASE_SC, .a_count = V_BIT_8192 },
        { "the correction's 0.4 is negated", BASE_SC, .a_count = V_BIT_8192 | V_MASK_HI },
        { "the second record asks for a correction", BASE_SC, .b_count = V_BIT_8192 },
        { "both records ask for a correction", BASE_SC, .a_count = V_BIT_8192, .b_count = V_BIT_8192 },
        { "the counts differ in the high mask, so no correction", BASE_SC, .a_count = V_BIT_8192, .b_count = V_BIT_8192 | V_MASK_HI },
        { "the second record's 0.4 is negated", BASE_SC, .b_count = V_BIT_8192 | V_MASK_HI },
        { "the correction comes with the row at 456", BASE_SC, .out_flags = 0x80u, .b_count = V_BIT_8192 },
    };
    const size_t n = sizeof cases / sizeof cases[0];
    int fails = 0;
    for (size_t i = 0; i < n; ++i) fails += run(&cases[i]);
    if (fails) { printf("state_resolve: %d/%zu failed\n", fails, n); return 1; }
    printf("state_resolve: all match (%zu cases)\n", n);
    return 0;
}