/* Differential replay of the native polygon clip walk (0x8C0488E0).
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
 * window. The original fixtures use random body words. The directed suite
 * builds structured strips with both record widths and chained trailers.
 * See docs/re/native_poly_clip_walk.md. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"
#include "fight/readable_fp.h"
#include "poly_clip_walk.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>


#define ENTRY     0x0C0488E0u
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define BODY      0x0C200000u
#define BODY_SPAN 0x800u
#define STACK_TOP 0x0C208000u
#define OUT       0x0C209000u
#define CASES     4000

static void load_image(unsigned char *buf)
{
    FILE *f = fopen("extract/exe/1ST_READ.unsc.bin", "rb");
    if (!f) { fprintf(stderr, "image absent\n"); exit(2); }
    if (fread(buf + IMG_OFF, 1, IMG_LEN, f) != IMG_LEN) { fprintf(stderr, "image short\n"); exit(2); }
    fclose(f);
}

static unsigned oob_cases;   /* cases the reference cannot run inside its window */
static unsigned nonterm_cases;   /* cases the reference never finishes (step budget exhausted) */
/* A helper entry costs guest instructions, so the instruction budget also
 * bounds the number of walker helper boundaries. */
enum { STEP_BUDGET = 20000 };
typedef struct { uint32_t target, ret, r[16], fr[16], xf[16], sr, fpscr, fpul; } trace_event;
static trace_event trace_ref[STEP_BUDGET];
static unsigned trace_count, native_count, prefix_compared, trace_stop;
static unsigned longest_prefix, total_boundaries;
static int trace_native, trace_bad;
static unsigned directed_slots, directed_parities, directed_widths, directed_starts;

static int walker_helper(uint32_t target, uint32_t ret)
{
    target &= 0x1fffffffu; ret &= 0x1fffffffu;
    return ret >= 0x0c0488f4u && ret <= 0x0c048afau &&
        (target == 0x0c048b00u || target == 0x0c048be0u ||
         target == 0x0c048c20u || target == 0x0c048c40u ||
         target == 0x0c048c80u || target == 0x0c048cc0u);
}

/* A recurrence of the same helper, return site, count and cursor is only a
 * candidate. An exact recurrence must also match the rest of the machine. */
typedef struct { uint32_t target, ret, count, cursor, t; unsigned call; } audit_event;
enum { AUDIT_KEYS = 32768 };
static audit_event audit_keys[AUDIT_KEYS];
static struct {
    unsigned calls, initial_count;
    uint32_t nominal_end;
    audit_event first, last, wrap_before, wrap, nominal_cross, seeded_cross, repeat;
    unsigned repeat_from;
} audit;
static FILE *audit_csv;

static uint32_t get32(const unsigned char *image, uint32_t addr)
{
    const unsigned char *p = image + (addr - BASE);
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 |
           (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void audit_begin(const unsigned char *image)
{
    memset(&audit, 0, sizeof audit);
    if (audit_csv) memset(audit_keys, 0, sizeof audit_keys);
    audit.initial_count = get32(image, BODY + 4);
    audit.nominal_end = BODY + 8;
    for (unsigned i = 0; i < audit.initial_count; ++i)
        audit.nominal_end += (get32(image, audit.nominal_end) & 1u) ? 32u : 8u;
}

static int audit_hook(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int *handled)
{
    (void)ram; (void)handled;
    const uint32_t ret = s->v[VF3_REG_PR] & 0x1fffffffu;
    if (!walker_helper(entry, ret)) return 0;
    audit_event e = { entry, ret, s->v[3], s->v[4], s->v[VF3_REG_SR] & 1u, ++audit.calls };
    if (!audit.first.call) audit.first = e;
    if (audit.last.call && !audit.wrap.call && e.count > audit.last.count &&
        audit.last.count - e.count <= 2u) {
        audit.wrap_before = audit.last;
        audit.wrap = e;
    }
    /* Inspect the next classifier input, not the cursor left by an emit. */
    if (entry == 0x0c048b00u) {
        if (!audit.nominal_cross.call && e.cursor >= audit.nominal_end) audit.nominal_cross = e;
        if (!audit.seeded_cross.call && (e.cursor < BODY || e.cursor >= BODY + BODY_SPAN))
            audit.seeded_cross = e;
    }
    if (audit_csv && !audit.repeat.call) {
        unsigned slot = ((e.ret >> 1) ^ e.count * 2654435761u ^ (e.cursor >> 2)) & (AUDIT_KEYS - 1u);
        while (audit_keys[slot].call) {
            const audit_event *old = &audit_keys[slot];
            if (old->ret == e.ret && old->target == e.target && old->count == e.count &&
                old->cursor == e.cursor && old->t == e.t) {
                audit.repeat_from = old->call;
                audit.repeat = e;
                break;
            }
            slot = (slot + 1u) & (AUDIT_KEYS - 1u);
        }
        if (!audit.repeat.call) audit_keys[slot] = e;
    }
    audit.last = e;
    return 0;
}

static void audit_write(unsigned idx, uint32_t seed, uint32_t failed_pc, unsigned matched)
{
    const audit_event *events[] = { &audit.first, &audit.wrap_before, &audit.wrap,
        &audit.nominal_cross, &audit.seeded_cross, &audit.last, &audit.repeat };
    fprintf(audit_csv, "%u,%08x,%u,%08x,%08x,%u,%u", idx, seed, audit.initial_count,
            audit.nominal_end, failed_pc, audit.repeat_from, matched);
    for (unsigned i = 0; i < sizeof events / sizeof events[0]; ++i) {
        const audit_event *e = events[i];
        fprintf(audit_csv, ",%u,%08x,%08x,%08x,%08x,%u",
                e->call, e->target, e->ret, e->count, e->cursor, e->t);
    }
    fputc('\n', audit_csv);
}

static int trace_hook(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    if (!trace_stop && entry >= 0x0c048a2cu && entry <= 0x0c048a48u &&
        (entry - 0x0c048a2cu) % 4u == 0)
        directed_slots |= 1u << ((entry - 0x0c048a2cu) / 4u);
    if (!walker_helper(entry, s->v[VF3_REG_PR])) return 0;
    if (trace_count == STEP_BUDGET) { *handled = 1; return 0; }
    trace_event *e = &trace_ref[trace_count++];
    e->target = entry; e->ret = s->v[VF3_REG_PR] & 0x1fffffffu;
    memcpy(e->r, s->v, sizeof e->r); e->sr = s->v[VF3_REG_SR];
    memcpy(e->fr, s->v + VF3_REG_FR0, sizeof e->fr);
    memcpy(e->xf, s->v + VF3_REG_XF0, sizeof e->xf);
    e->fpscr = s->v[VF3_REG_FPSCR]; e->fpul = s->v[VF3_REG_FPUL];
    if (!trace_stop) {
        if (e->ret == 0x0c0488f4u) ++directed_starts;
        if (e->ret == 0x0c048ad0u) directed_parities |= 1u;
        if (e->ret == 0x0c048aecu) directed_parities |= 2u;
    }
    if (trace_count == trace_stop) { *handled = 1; return 0; }
    return 0;
}

static void dev_write(void *ctx, uint32_t addr, unsigned size, uint32_t value) { (void)ctx; (void)addr; (void)size; (void)value; }
static uint32_t dev_read(void *ctx, uint32_t addr, unsigned size) { (void)ctx; (void)addr; (void)size; return 0; }

/* the native hook: a helper runs through the generated dispatcher on the native state */
static int native_call(struct vf3_native_aim *a, uint32_t t, uint32_t ret)
{
    if (trace_native && walker_helper(t, ret)) {
        if (native_count >= trace_count) { trace_bad = 1; return 0; }
        trace_event *e = &trace_ref[native_count++];
        if ((t & 0x1fffffffu) != e->target || (ret & 0x1fffffffu) != e->ret ||
            memcmp(a->r, e->r, sizeof e->r) ||
            memcmp(a->fr, e->fr, sizeof e->fr) ||
            memcmp(a->xf, e->xf, sizeof e->xf) ||
            a->sr != e->sr || a->fpscr != e->fpscr || a->fpul != e->fpul) {
            trace_bad = 1;
            return 0;
        }
        if (trace_stop && native_count == trace_stop) return 0;
    }
    vf3_matrix_state hs;
    memset(&hs, 0, sizeof hs);
    for (int i = 0; i < 16; ++i) hs.v[i] = a->r[i];
    for (int i = 0; i < 16; ++i) {
        hs.v[VF3_REG_FR0 + i] = vf3_aim_ubits(a->fr[i]);
        hs.v[VF3_REG_XF0 + i] = vf3_aim_ubits(a->xf[i]);
    }
    hs.v[VF3_REG_FPUL] = a->fpul;
    hs.v[VF3_REG_SR] = a->sr;
    hs.v[VF3_REG_FPSCR] = a->fpscr;
    hs.budget = STEP_BUDGET;
    vf3_ram_win w[1] = { { 0 } };
    w[0].base = BASE; w[0].len = SIZE; w[0].data = (unsigned char *)a->ram;
    vf3_ram_map m = { 0 };
    m.wins = w; m.n = 1; m.device_write = dev_write; m.device_read = dev_read;
    if (!vf3_guest_call(&hs, &m, t, ret)) return 0;
    for (int i = 0; i < 16; ++i) a->r[i] = hs.v[i];
    for (int i = 0; i < 16; ++i) {
        a->fr[i] = vf3_aim_fbits(hs.v[VF3_REG_FR0 + i]);
        a->xf[i] = vf3_aim_fbits(hs.v[VF3_REG_XF0 + i]);
    }
    a->fpul = hs.v[VF3_REG_FPUL];
    a->fpscr = hs.v[VF3_REG_FPSCR];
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

/* Use z as transformed w and keep x positive for the reciprocal. The clip
 * threshold is w=1; half and two select opposite sides without rounding ties. */
static const uint32_t directed_xf[16] = {
    [0] = 0x3f800000u, [5] = 0x3f800000u, [10] = 0x3f800000u, [11] = 0x3f800000u
};

static uint32_t seed_directed(unsigned char *image, unsigned pattern, unsigned layout, int chain)
{
    uint32_t cursor = BODY + 4;
    unsigned strips = chain ? 2u : 1u;
    for (unsigned strip = 0; strip < strips; ++strip) {
        put32(image, cursor, 8);
        cursor += 4;
        for (unsigned i = 0; i < 8; ++i) {
            unsigned inline_record = layout == 1 || (layout == 2 && (i & 1u));
            uint32_t vertex = inline_record ? cursor : BODY + 0x300u + (strip * 8 + i) * 32u;
            if (!inline_record) {
                put32(image, cursor, 0);
                put32(image, cursor + 4, vertex - (cursor + 8));
            }
            put32(image, vertex, 0x3f800000u | inline_record);
            put32(image, vertex + 4, (i & 1u) ? 0x3f000000u : 0u);
            put32(image, vertex + 8, (pattern & (1u << i)) ? 0x3f000000u : 0x40000000u);
            put32(image, vertex + 20, 0x3f800000u);
            /* The reverse walk determines record width from the last word. */
            put32(image, vertex + 28, inline_record);
            cursor += inline_record ? 32u : 8u;
        }
        put32(image, cursor, strip + 1 < strips ? 0x80u : 0u);
        if (strip + 1 < strips) cursor += 4;
    }
    return cursor;
}

static unsigned directed_record_width(const unsigned char *image, uint32_t address, uint32_t trailer)
{
    uint32_t cursor = BODY + 4;
    while (cursor < trailer) {
        unsigned count = get32(image, cursor);
        cursor += 4;
        for (unsigned i = 0; i < count; ++i) {
            const unsigned width = (get32(image, cursor) & 1u) ? 32u : 8u;
            if (cursor == address) return width;
            cursor += width;
        }
        if (cursor >= trailer) break;
        cursor += 4; /* chain marker */
    }
    return 0;
}

static int export_probe(const char *path, unsigned first, unsigned count)
{
    const uint32_t trigger = 0x8c063d36u;
    FILE *out = fopen(path, "w");
    unsigned char *image = calloc(1, SIZE);
    if (!out || !image) {
        if (out) fclose(out);
        free(image);
        return 2;
    }
    fprintf(out, "entry %08x 8c0488e0\n", trigger);
    for (unsigned k = 0; k < count; ++k) {
        unsigned id = first + k;
        unsigned layout = id < 768 ? id / 256 : 2;
        memset(image + BODY - BASE, 0, BODY_SPAN);
        seed_directed(image, id & 255u, layout, id >= 768);
        if (k) fprintf(out, "seed %08x\n", trigger);
        fprintf(out, "# directed fixture %u\ntarget %08x 0c0488e0\n", id, trigger);
        fprintf(out, "reg %08x pr 0c063d38\nreg %08x fpscr 00040001\nreg %08x sr 60000000\n",
                trigger, trigger, trigger);
        for (unsigned i = 0; i < 16; ++i) {
            const uint32_t reg = i == 4 ? BODY + 4 : i == 6 ? OUT :
                                 i == 12 ? 0x3f800000u : i == 15 ? STACK_TOP : 0;
            fprintf(out, "reg %08x r%u %08x\n", trigger, i, reg);
            fprintf(out, "reg %08x fr%u %08x\n", trigger, i, i == 15 ? 0x3f800000u : 0);
            fprintf(out, "reg %08x xf%u %08x\n", trigger, i, directed_xf[i]);
        }
        for (uint32_t addr = BODY; addr < BODY + BODY_SPAN; addr += 4)
            fprintf(out, "ram %08x %08x %08x\n", trigger, addr, get32(image, addr));
    }
    free(image);
    return fclose(out) ? 2 : 0;
}

static int run_case(unsigned idx, uint32_t seed, const unsigned char *init, unsigned char *refimg, unsigned char *natimg,
                    uint32_t expected_trailer)
{
    memcpy(refimg, init, SIZE);
    memcpy(natimg, init, SIZE);

    uint32_t regs[16];
    for (int i = 0; i < 16; ++i) regs[i] = expected_trailer ? 0u : next();
    regs[4] = BODY + 4u;                       /* the walk reads the count, then steps from here */
    regs[15] = STACK_TOP;
    regs[6] = OUT;                             /* the emit routines write the output through r6 */
    const uint32_t sr = 0x60000000u;          /* T clear: the walk runs.  T set tail-jumps to 0x8C047CE0 (not modelled here) */
    const uint32_t pr = RETURN_PC;
    const uint32_t r12 = expected_trailer ? 0x3f800000u : regs[12] & ~1u;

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
    if (expected_trailer) {
        memcpy(s.v + VF3_REG_XF0, directed_xf, sizeof directed_xf);
        s.v[VF3_REG_FR0 + 15] = 0x3f800000u;
    }
    s.budget = STEP_BUDGET;
    vf3_sq_model = 1;
    if (!expected_trailer) audit_begin(init);
    trace_stop = trace_count = 0;
    directed_slots = directed_parities = directed_starts = directed_widths = 0;
    vf3_family_override = expected_trailer ? trace_hook : audit_hook;
    const int ref_ok = vf3_matrix_family(ENTRY, &s, &m);
    vf3_family_override = NULL;
    if (expected_trailer) {
        if (!ref_ok || m.oob || s.v[4] != expected_trailer) return 2;
        for (unsigned i = 0; i < trace_count; ++i) {
            const trace_event *e = &trace_ref[i];
            if (e->target != 0x0c048b00u) continue;
            unsigned width = directed_record_width(init, e->r[4], expected_trailer);
            if (!width) return 2;
            directed_widths |= width == 32 ? 2u : 1u;
        }
        trace_native = 1; native_count = 0; trace_bad = 0;
    }
    /* the fixture drives a helper outside the window: counted, not compared */
    if (m.oob) { oob_cases++; fprintf(stderr, "case %u: reference reads outside the window\n", idx); return 1; }
    /* the reference's step budget ran out (the counter wrapped): the walk does not terminate on this
     * fixture, so there is no reference answer to compare against.  Counted, not compared. */
    int prefix = !ref_ok && s.budget == 0xFFFFFFFFu;
    uint32_t budget_pc = s.failed_pc;
    if (prefix) {
        nonterm_cases++;
        trace_stop = audit.calls;
        if (!audit.wrap.call || !trace_stop || trace_stop > STEP_BUDGET) {
            if (audit_csv) audit_write(idx, seed, budget_pc, 0);
            fprintf(stderr, "case %u: budget hit without a diagnosed count wrap or usable trace\n", idx);
            return 1;
        }
        memcpy(refimg, init, SIZE);
        memset(&s, 0, sizeof s);
        for (int i = 0; i < 16; ++i) s.v[i] = regs[i];
        s.v[12] = r12; s.v[15] = STACK_TOP;
        s.v[VF3_REG_PR] = pr; s.v[VF3_REG_SR] = sr; s.v[VF3_REG_FPSCR] = 0x00040001u;
        s.budget = STEP_BUDGET; m.oob = 0; trace_count = 0;
        vf3_family_override = trace_hook;
        (void)vf3_matrix_family(ENTRY, &s, &m);
        vf3_family_override = NULL;
        if (trace_count != trace_stop || m.oob) {
            if (audit_csv) audit_write(idx, seed, budget_pc, 0);
            fprintf(stderr, "case %u: reference prefix incomplete (%u, oob %u)\n", idx, trace_count, m.oob);
            return 1;
        }
        trace_native = 1; native_count = 0; trace_bad = 0;
    } else if (!ref_ok) { fprintf(stderr, "case %u: reference failed (failed_pc %08x lost_pc %08x)\n", idx, s.failed_pc, s.lost_pc); return 1; }

    /* native: the same registers on its own copy of the RAM */
    static vf3_native_aim a;             /* large: keep it off the stack */
    memset(&a, 0, sizeof a);
    a.ram = (float *)natimg; a.ram_base = BASE; a.ram_bytes = SIZE;
    for (int i = 0; i < 16; ++i) a.r[i] = regs[i];
    a.r[12] = r12; a.r[15] = STACK_TOP;
    a.pr = pr; a.sr = sr; a.fpscr = 0x00040001u;
    if (expected_trailer) {
        memcpy(a.xf, directed_xf, sizeof directed_xf);
        a.fr[15] = 1.0f;
    }
    a.call = native_call; a.device_write = dev_write; a.device_read = dev_read; a.device_ctx = NULL;
    memset(a.sq_buf, 0, sizeof a.sq_buf); memset(a.sq_qacr, 0, sizeof a.sq_qacr);
    a.sq_model = 1; a.ta_flush = NULL; a.ta_flush_dest = 0;
    const int nat_ok = vf3_native_poly_clip_walk(&a);
    trace_native = 0;

    if (prefix) {
        int bad = nat_ok || trace_bad || native_count != trace_stop || memcmp(natimg, refimg, SIZE);
        if (audit_csv) audit_write(idx, seed, budget_pc, bad ? 0 : native_count);
        if (bad) fprintf(stderr, "case %u: prefix mismatch (events %u, trace %d, ram %d)\n", idx, native_count, trace_bad, memcmp(natimg, refimg, SIZE) != 0);
        else {
            prefix_compared++;
            total_boundaries += trace_stop;
            if (trace_stop > longest_prefix) longest_prefix = trace_stop;
        }
        return bad;
    }

    int bad = 0;
    if (expected_trailer && (trace_bad || native_count != trace_count)) {
        fprintf(stderr, "directed case %u: helper trace mismatch at %u of %u\n", idx, native_count, trace_count);
        bad++;
    }
    if (expected_trailer &&
        (memcmp(a.fr, s.v + VF3_REG_FR0, sizeof a.fr) ||
         memcmp(a.xf, s.v + VF3_REG_XF0, sizeof a.xf) ||
         a.fpscr != s.v[VF3_REG_FPSCR] || a.fpul != s.v[VF3_REG_FPUL] ||
         a.sr != s.v[VF3_REG_SR])) {
        fprintf(stderr, "directed case %u: final floating-point or status state differs\n", idx);
        bad++;
    }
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

int main(int argc, char **argv)
{
    if (argc == 5 && !strcmp(argv[1], "--probe-patch")) {
        char *first_end, *count_end;
        unsigned long first = strtoul(argv[3], &first_end, 10);
        unsigned long count = strtoul(argv[4], &count_end, 10);
        if (*first_end || *count_end || first >= 1024 || !count || count > 1024 - first) return 2;
        return export_probe(argv[2], (unsigned)first, (unsigned)count);
    }
    int directed = argc == 2 && !strcmp(argv[1], "--directed");
    if (argc != 1 && !directed) {
        if (argc != 3 || strcmp(argv[1], "--audit")) {
            fprintf(stderr, "usage: %s [--audit report.csv | --directed | --probe-patch patch FIRST COUNT]\n", argv[0]);
            return 2;
        }
        audit_csv = fopen(argv[2], "w");
        if (!audit_csv) { perror(argv[2]); return 2; }
        const char *labels[] = { "first", "wrap_before", "wrap", "nominal_cross",
            "seeded_cross", "last", "repeat_candidate" };
        fputs("case,seed,initial_count,nominal_end,failed_pc,repeat_from_call,matched_boundaries", audit_csv);
        for (unsigned i = 0; i < sizeof labels / sizeof labels[0]; ++i)
            fprintf(audit_csv, ",%s_call,%s_target,%s_ret,%s_r3,%s_r4,%s_t",
                    labels[i], labels[i], labels[i], labels[i], labels[i], labels[i]);
        fputc('\n', audit_csv);
    }
    unsigned char *init = malloc(SIZE), *refimg = malloc(SIZE), *natimg = malloc(SIZE);
    if (!init || !refimg || !natimg) return 2;
    int failures = 0;
    if (directed) {
        unsigned count = 0, rejected = 0, slots = 0, parities = 0, widths = 0, chains = 0;
        memset(init, 0, SIZE);
        load_image(init);
        for (unsigned i = 0; i < 1024; ++i) {
            unsigned layout = i < 768 ? i / 256 : 2;
            int chain = i >= 768;
            memset(init + BODY - BASE, 0, BODY_SPAN);
            uint32_t trailer = seed_directed(init, i & 255u, layout, chain);
            int result = run_case(i, 0, init, refimg, natimg, trailer);
            if (result == 2) { ++rejected; continue; }
            if (result) { ++failures; continue; }
            if ((directed_slots & ~slots) || (directed_parities & ~parities) ||
                (directed_widths & ~widths) || (chain && !chains && directed_starts == 2))
                printf("directed witness: pattern %02x layout %u chain %d slots %02x parities %u widths %u starts %u\n",
                       i & 255u, layout, chain, directed_slots, directed_parities, directed_widths, directed_starts);
            ++count;
            slots |= directed_slots; parities |= directed_parities; widths |= directed_widths;
            chains += chain && directed_starts == 2;
        }
        printf("directed: %u compared, %u rejected, %d mismatches, slots %02x parities %u widths %u chains %u\n",
               count, rejected, failures, slots, parities, widths, chains);
        free(init); free(refimg); free(natimg);
        /* Uniform 000/111 runs exit or leave the scan on a transition.
         * Every dispatch therefore has a mixed three-vertex history. */
        return failures || rejected || slots != 0x7eu || parities != 3u || widths != 3u || chains != 256;
    }
    memset(init, 0, SIZE);
    load_image(init);
    for (unsigned c = 0; c < CASES; ++c) {
        const uint32_t seed = rng;
        seed_body(init);
        failures += run_case(c, seed, init, refimg, natimg, 0) != 0;
    }
    if (audit_csv && fclose(audit_csv)) { perror("audit CSV"); return 2; }
    free(init); free(refimg); free(natimg);
    printf("poly_clip_walk: %u cases skipped (reference reads outside the window)\n", oob_cases);
    printf("poly_clip_walk: %u cases have no terminating reference result\n", nonterm_cases);
    printf("poly_clip_walk: %u budget-hit cases matched over %u helper boundaries (max %u per case)\n",
           prefix_compared, total_boundaries, longest_prefix);
    printf("poly_clip_walk: %u of %d cases compared\n", CASES - oob_cases - nonterm_cases, CASES);
    if (failures) { printf("poly_clip_walk: %d of %d cases FAIL\n", failures, CASES); return 1; }
    printf("poly_clip_walk: all %u compared cases match\n", CASES - oob_cases - nonterm_cases);
    return 0;
}
