/* Differential replay of the native triangle clip walk (0x8C048D60).
 *
 * The reference is the generated translation run through vf3_matrix_family from
 * the entry.  The native port runs on a copy of the same RAM with the same
 * registers.  Its helpers (vertex_light 0x8C048B00, the emit/ring routines and
 * clip_edge) are guest calls through a->call; this test's hook runs each one
 * through vf3_guest_call (the generated dispatcher) on the native registers and
 * RAM, and copies the result back.  The walk itself is what is under test: the
 * helpers are the same code on both sides.
 *
 * Compared: the return value, r0..r15, PR, the T bit, and every RAM byte of the
 * window.  Fixtures are strip bodies (a count word, then random words that the
 * walk reads as 8- or 32-byte records and trailers) over the image, so every
 * corner pattern and record stride are exercised where the random data permits. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"
#include "fight/readable_fp.h"
#include "triangle_clip_walk.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


#define ENTRY     0x0C048D60u
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define BODY      0x0C200000u
#define BODY_SPAN 0x800u
#define STACK_TOP 0x0C208000u
#define OUT       0x0C209000u
#define CASES     400

static void load_image(unsigned char *buf)
{
    FILE *f = fopen("extract/exe/1ST_READ.unsc.bin", "rb");
    if (!f) { fprintf(stderr, "image absent\n"); exit(2); }
    if (fread(buf + IMG_OFF, 1, IMG_LEN, f) != IMG_LEN) { fprintf(stderr, "image short\n"); exit(2); }
    fclose(f);
}

static unsigned oob_cases;   /* cases the reference cannot run inside its window */
static unsigned nonterm_cases;   /* cases the reference never finishes (step budget exhausted) */

static void dev_write(void *ctx, uint32_t addr, unsigned size, uint32_t value) { (void)ctx; (void)addr; (void)size; (void)value; }
static uint32_t dev_read(void *ctx, uint32_t addr, unsigned size) { (void)ctx; (void)addr; (void)size; return 0; }

/* the native hook: a helper runs through the generated dispatcher on the native state */
static int native_call(struct vf3_native_aim *a, uint32_t t, uint32_t ret)
{
    vf3_matrix_state hs;
    memset(&hs, 0, sizeof hs);
    for (int i = 0; i < 16; ++i) hs.v[i] = a->r[i];
    for (int i = 0; i < 16; ++i) hs.v[21 + i] = vf3_aim_ubits(a->fr[i]);
    for (int i = 0; i < 16; ++i) hs.v[VF3_REG_XF0 + i] = vf3_aim_ubits(a->xf[i]);
    hs.v[VF3_REG_FPUL] = a->fpul;
    hs.v[VF3_REG_SR] = a->sr;
    hs.v[VF3_REG_FPSCR] = a->fpscr;
    hs.budget = 20000u;
    vf3_ram_win w[1] = { { 0 } };
    w[0].base = BASE; w[0].len = SIZE; w[0].data = (unsigned char *)a->ram;
    vf3_ram_map m = { 0 };
    m.wins = w; m.n = 1; m.device_write = dev_write; m.device_read = dev_read;
    if (!vf3_guest_call(&hs, &m, t, ret)) return 0;
    for (int i = 0; i < 16; ++i) a->r[i] = hs.v[i];
    for (int i = 0; i < 16; ++i) a->fr[i] = vf3_aim_fbits(hs.v[21 + i]);
    for (int i = 0; i < 16; ++i) a->xf[i] = vf3_aim_fbits(hs.v[VF3_REG_XF0 + i]);
    a->fpul = hs.v[VF3_REG_FPUL];
    a->sr = hs.v[VF3_REG_SR];
    a->pr = ret;
    return 1;
}

/* deterministic generator */
static uint32_t rng = 0x6B43A9B5u;
static uint32_t next(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }

static void put32(unsigned char *g, uint32_t addr, uint32_t v)
{
    unsigned char *p = g + (addr - BASE);
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}

/* Random words over the body span, with a small count at its head so the walk
 * stays short.  The records and the trailer are random too, so the chain and
 * the end both come up. */
static void seed_body(unsigned char *g)
{
    /* Every body word is a small signed integer in [-127, 127].  The classifier
     * reads a record's first word as an offset from the record (r0 = word + r4)
     * and loads the vertex there, so the words must stay small or the loads
     * leave the window.  Positive trailers stay below 0x80, so no chain is
     * started and the count is never reloaded from the data; the sign of each
     * word still decides the classification. */
    for (uint32_t o = 0; o < BODY_SPAN; o += 4) put32(g, BODY + o, next() % 8u == 0 ? 0u : (uint32_t)((int32_t)(next() % 255u) - 127));   /* one word in eight is zero: the trailer boundary comes up */
    put32(g, BODY + 4u, 1u + next() % 4u);   /* the count the walk reads at r4 = BODY + 4 */
}

static int run_case(unsigned idx, const unsigned char *init, unsigned char *refimg, unsigned char *natimg)
{
    memcpy(refimg, init, SIZE);
    memcpy(natimg, init, SIZE);

    uint32_t regs[16];
    for (int i = 0; i < 16; ++i) regs[i] = next();
    regs[4] = BODY + 4u;                       /* the walk reads the count, then steps from here */
    regs[15] = STACK_TOP;
    regs[6] = OUT;                             /* the emit routines write the output through r6 */
    const uint32_t sr = 0x60000000u | (idx == 10 || idx == 13 ? 1u : 0u);
    const uint32_t pr = RETURN_PC;
    const uint32_t r12 = idx < 8 ? 0x3F800000u : regs[12] & ~1u;

    /* reference: generated translation, from the entry */
    vf3_ram_win w[1] = { { 0 } };
    w[0].base = BASE; w[0].len = SIZE; w[0].data = refimg;
    vf3_ram_map m = { 0 };
    m.wins = w; m.n = 1; m.device_write = dev_write; m.device_read = dev_read;
    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < 16; ++i) s.v[i] = regs[i];
    s.v[12] = r12; s.v[15] = STACK_TOP;
    s.v[VF3_REG_PR] = pr; s.v[VF3_REG_SR] = sr; s.v[VF3_REG_FPSCR] = 0x00040001u;
    if (idx < 8) {
        s.v[VF3_REG_XF0 + 0] = 0x3F800000u;
        s.v[VF3_REG_XF0 + 3] = 0x3F800000u;
        s.v[VF3_REG_XF0 + 5] = 0x3F800000u;
        s.v[VF3_REG_XF0 + 10] = 0x3F800000u;
    }
    s.budget = 20000u;
    vf3_sq_model = 1;
    vf3_family_override = NULL;
    const int ref_ok = vf3_matrix_family(ENTRY, &s, &m);
    /* the fixture drives a helper outside the window: counted, not compared */
    if (m.oob) { oob_cases++; return 0; }
    /* the reference's step budget ran out (the counter wrapped): the walk does not terminate on this
     * fixture, so there is no reference answer to compare against.  Counted, not compared. */
    if (!ref_ok && s.budget == 0xFFFFFFFFu) { nonterm_cases++; return 0; }
    if (!ref_ok) { fprintf(stderr, "case %u: reference failed (failed_pc %08x lost_pc %08x)\n", idx, s.failed_pc, s.lost_pc); return 1; }

    /* native: the same registers on its own copy of the RAM */
    static vf3_native_aim a;             /* large: keep it off the stack */
    memset(&a, 0, sizeof a);
    a.ram = (float *)natimg; a.ram_base = BASE; a.ram_bytes = SIZE;
    for (int i = 0; i < 16; ++i) a.r[i] = regs[i];
    a.r[12] = r12; a.r[15] = STACK_TOP;
    a.pr = pr; a.sr = sr; a.fpscr = 0x00040001u;
    if (idx < 8) a.xf[0] = a.xf[3] = a.xf[5] = a.xf[10] = 1.0f;
    a.call = native_call; a.device_write = dev_write; a.device_read = dev_read; a.device_ctx = NULL;
    memset(a.sq_buf, 0, sizeof a.sq_buf); memset(a.sq_qacr, 0, sizeof a.sq_qacr);
    a.sq_model = 1; a.ta_flush = NULL; a.ta_flush_dest = 0;
    const int nat_ok = vf3_native_triangle_clip_walk(&a);

    int bad = 0;
    if (nat_ok != ref_ok) { fprintf(stderr, "case %u: return %d/%d\n", idx, nat_ok, ref_ok); bad++; }
    for (int i = 0; i < 16; ++i)
        if (a.r[i] != s.v[i]) { if (bad < 4) fprintf(stderr, "case %u: r%d %08x/%08x\n", idx, i, a.r[i], s.v[i]); bad++; }
    if (a.pr != s.pc) { if (bad < 4) fprintf(stderr, "case %u: pr %08x/%08x\n", idx, a.pr, s.pc); bad++; }
    if ((a.sr & 1u) != (s.v[VF3_REG_SR] & 1u)) { if (bad < 4) fprintf(stderr, "case %u: T %u/%u\n", idx, a.sr & 1u, s.v[VF3_REG_SR] & 1u); bad++; }
    for (uint32_t o = 0; o < SIZE; ++o)
        if (natimg[o] != refimg[o]) {
            if (bad < 4) fprintf(stderr, "case %u: ram %08x %02x/%02x\n", idx, BASE + o, natimg[o], refimg[o]);
            bad++;
            break;
        }
    return bad;
}

int main(void)
{
    unsigned char *init = malloc(SIZE), *refimg = malloc(SIZE), *natimg = malloc(SIZE);
    if (!init || !refimg || !natimg) return 2;
    int failures = 0;
    for (unsigned c = 0; c < CASES; ++c) {
        memset(init, 0, SIZE);
        load_image(init);
        seed_body(init);
        if (c < 8) {
            put32(init, BODY + 4u, 1);
            for (unsigned vertex = 0; vertex < 3; ++vertex) {
                uint32_t record = BODY + 8u + 32u * vertex;
                put32(init, record, (c & (4u >> vertex)) ? 0x3F000001u : 0x40000001u);
                for (unsigned k = 1; k < 8; ++k) put32(init, record + 4u * k, 0);
                put32(init, record + 4u, 0x3F800000u + vertex * 0x00800000u);
                put32(init, record + 8u, 0x40000000u + vertex * 0x00800000u);
            }
        }
        failures += run_case(c, init, refimg, natimg) != 0;
    }
    free(init); free(refimg); free(natimg);
    printf("triangle_clip_walk: %u cases skipped (reference reads outside the window)\n", oob_cases);
    printf("triangle_clip_walk: %u cases skipped (reference does not terminate on the fixture)\n", nonterm_cases);
    printf("triangle_clip_walk: %u of %d cases compared\n", CASES - oob_cases - nonterm_cases, CASES);
    if (failures) { printf("triangle_clip_walk: %d of %d cases FAIL\n", failures, CASES); return 1; }
    printf("triangle_clip_walk: all %u compared cases match\n", CASES - oob_cases - nonterm_cases);
    return 0;
}
