/* Differential replay of the native -2 display node handler (0x8C049080).
 *
 * The reference is the generated translation run through vf3_matrix_family from
 * the entry.  The native port runs on a copy of the same RAM with the same
 * registers.  Its helpers (vertex_light 0x8C048B00, the emit/ring routines and
 * clip_edge) are guest calls through a->call; this test's hook runs each one
 * through vf3_guest_call (the generated dispatcher) on the native registers and
 * RAM, and copies the result back.  The walk itself is what is under test: the
 * helpers are the same code on both sides.
 *
 * Compares registers, floating-point registers, PR, T, FPUL and RAM. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"
#include "fight/readable_fp.h"
#include "display_node_m2.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


#define ENTRY     0x0C049080u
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

int vf3_display_clip_recovery_contains(uint32_t);
static unsigned recovery_hits, recovery_slots;
static void recovery_observer(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int ok)
{
    (void)s; (void)ram; (void)ok;
    if (vf3_display_clip_recovery_contains(entry)) {
        ++recovery_hits;
        entry &= 0x1fffffffu;
        if (entry >= 0x0c04952eu && entry <= 0x0c04954au && !((entry - 0x0c04952eu) & 3u))
            recovery_slots |= 1u << ((entry - 0x0c04952eu) / 4u);
    }
}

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
    regs[10] = BODY + 0x400u; regs[11] = 0;
    const uint32_t sr = 0x60000000u;
    const uint32_t pr = RETURN_PC;
    const uint32_t r12 = idx < 4 ? 0x3F800000u : idx < 6 ? 0x40000001u : idx < 14 ? 0x3F800001u : regs[12] & ~1u;

    /* reference: generated translation, from the entry */
    vf3_ram_win w[1] = { { 0 } };
    w[0].base = BASE; w[0].len = SIZE; w[0].data = refimg;
    vf3_ram_map m = { 0 };
    m.wins = w; m.n = 1; m.device_write = dev_write; m.device_read = dev_read;
    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < 16; ++i) s.v[i] = regs[i];
    for (int i = 0; i < 4; ++i) s.v[21 + i] = 0x3F000000u;
    for (int i = 12; i < 16; ++i) s.v[21 + i] = 0x3F000000u;
    s.v[12] = r12; s.v[15] = STACK_TOP;
    s.v[VF3_REG_PR] = pr; s.v[VF3_REG_SR] = sr; s.v[VF3_REG_FPSCR] = 0x00040001u;
    if (idx < 14) {
        s.v[VF3_REG_XF0 + 0] = 0x3F800000u;
        s.v[VF3_REG_XF0 + 3] = idx < 4 || idx >= 6 ? 0x3F800000u : 0;
        s.v[VF3_REG_XF0 + 5] = 0x3F800000u;
        s.v[VF3_REG_XF0 + 10] = 0x3F800000u;
    }
    s.budget = 20000u;
    vf3_sq_model = 1;
    vf3_family_override = NULL;
    vf3_family_enter = recovery_observer;
    const int ref_ok = vf3_matrix_family(ENTRY, &s, &m);
    /* the fixture drives a helper outside the window: counted, not compared */
    if (m.oob) { vf3_family_enter = NULL; oob_cases++; return 1; }
    /* the reference's step budget ran out (the counter wrapped): the walk does not terminate on this
     * fixture, so there is no reference answer to compare against.  Counted, not compared. */
    if (!ref_ok && s.budget == 0xFFFFFFFFu) { vf3_family_enter = NULL; fprintf(stderr, "case %u: reference budget exhausted at %08x (r4 %08x r0 %08x)\n", idx, s.failed_pc, s.v[4], s.v[0]); nonterm_cases++; return 1; }
    if (!ref_ok) { vf3_family_enter = NULL; fprintf(stderr, "case %u: reference failed (failed_pc %08x lost_pc %08x budget %08x)\n", idx, s.failed_pc, s.lost_pc, s.budget); return 1; }

    /* native: the same registers on its own copy of the RAM */
    static vf3_native_aim a;             /* large: keep it off the stack */
    memset(&a, 0, sizeof a);
    a.ram = (float *)natimg; a.ram_base = BASE; a.ram_bytes = SIZE;
    for (int i = 0; i < 16; ++i) a.r[i] = regs[i];
    for (int i = 0; i < 4; ++i) a.fr[i] = 0.5f;
    for (int i = 12; i < 16; ++i) a.fr[i] = 0.5f;
    a.r[12] = r12; a.r[15] = STACK_TOP;
    a.pr = pr; a.sr = sr; a.fpscr = 0x00040001u;
    if (idx < 14) { a.xf[0] = a.xf[5] = a.xf[10] = 1.0f; a.xf[3] = idx < 4 || idx >= 6 ? 1.0f : 0.0f; }
    a.call = native_call; a.device_write = dev_write; a.device_read = dev_read; a.device_ctx = NULL;
    memset(a.sq_buf, 0, sizeof a.sq_buf); memset(a.sq_qacr, 0, sizeof a.sq_qacr);
    a.sq_model = 1; a.ta_flush = NULL; a.ta_flush_dest = 0;
    const int nat_ok = vf3_native_display_node_m2(&a);
    vf3_family_enter = NULL;

    int bad = 0;
    if (nat_ok != ref_ok) { fprintf(stderr, "case %u: return %d/%d\n", idx, nat_ok, ref_ok); bad++; }
    for (int i = 0; i < 16; ++i)
        if (a.r[i] != s.v[i]) { if (bad < 4) fprintf(stderr, "case %u: r%d %08x/%08x\n", idx, i, a.r[i], s.v[i]); bad++; }
    if (a.pr != s.pc) { if (bad < 4) fprintf(stderr, "case %u: pr %08x/%08x\n", idx, a.pr, s.pc); bad++; }
    if ((a.sr & 1u) != (s.v[VF3_REG_SR] & 1u)) { if (bad < 4) fprintf(stderr, "case %u: T %u/%u\n", idx, a.sr & 1u, s.v[VF3_REG_SR] & 1u); bad++; }
    if (a.fpul != s.v[VF3_REG_FPUL]) { if (bad < 4) fprintf(stderr, "case %u: FPUL %08x/%08x\n", idx, a.fpul, s.v[VF3_REG_FPUL]); bad++; }
    for (int i = 0; i < 16; ++i)
        if (vf3_aim_ubits(a.fr[i]) != s.v[21 + i]) {
            if (bad < 4) fprintf(stderr, "case %u: fr%d %08x/%08x\n", idx, i, vf3_aim_ubits(a.fr[i]), s.v[21 + i]);
            bad++;
        }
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
        put32(init, BODY - 16u, 0x3F000000u);
        put32(init, BODY - 12u, 0x3F400000u);
        put32(init, BODY - 8u, 0x3F800000u);
        put32(init, STACK_TOP + 36u, BODY + 0x500u);
        put32(init, STACK_TOP, 0x3F000000u);
        put32(init, STACK_TOP + 24u, 0x3F4CCCCDu);
        put32(init, STACK_TOP + 28u, 0x3F800000u);
        put32(init, STACK_TOP + 32u, 0x40000000u);
        put32(init, BODY + 4u, (c & 1u) ? 0x80000000u : 0u);
        if (c < 14) {
            static const uint32_t descriptors[] = {0x43, 0x0B, 1, 8, 16, 8};
            put32(init, BODY + 4u, c < 6 ? descriptors[c] : 16u);
            put32(init, BODY + 8u, c < 6 && c >= 4 && (c & 1u) ? 1u : 3u);
            for (unsigned k = 0; k < 36; ++k)
                put32(init, BODY + 12u + 4u*k, k % 12u < 3u ? 0x3F800000u : 0u);
            for (unsigned k = 156; k < BODY_SPAN; k += 4) put32(init, BODY + k, 0);
            for (unsigned k = 0; k < 4; ++k) put32(init, BODY + 0x500u + 4u*k, 0x11111111u * k);
            if (c >= 6) for (unsigned k = 0; k < 3; ++k)
                put32(init, BODY + 12u + 56u*k, ((c - 6u) & (1u << k)) ? 0x40000000u : 0x3e800000u);
        }
        failures += run_case(c, init, refimg, natimg) != 0;
    }
    free(init); free(refimg); free(natimg);
    printf("display_node_m2: %u out of window, %u nonterminating; %u of %d compared\n", oob_cases, nonterm_cases, CASES - oob_cases - nonterm_cases, CASES);
    printf("display_node_m2: recovered-branch dispatches %u, slots %02x\n", recovery_hits, recovery_slots);
    if ((recovery_slots & 0x7eu) != 0x7eu) { fprintf(stderr, "recovered branch slots 1..6 were not all exercised\n"); failures++; }
    if (failures) { printf("display_node_m2: %d cases FAIL\n", failures); return 1; }
    printf("display_node_m2: all %u compared cases match\n", CASES - oob_cases - nonterm_cases);
    return 0;
}
