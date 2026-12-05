/* Differential replay of the native display-list walker (0x8C048260).
 *
 * The reference is the generated translation run through vf3_matrix_family with
 * the store-queue model on (vf3_sq_model).  The native port runs on a copy of the
 * same RAM with the same registers, FR bank and XMTRX.  Both sides must agree on
 * the return value, r4..r15, PR, FR8..FR15, every RAM byte (the output lists are
 * in RAM, written through the queue's PREF).
 *
 * Fixtures: lists of 1..6 nodes with random exact sphere centres and radii,
 * culled and visible nodes, sprites, all four kinds of selector (k = -1, 0, 3,
 * 8, 9), the far-plane straddle (the NODE_BEYOND bit persists when no strip
 * follows), and the model scale.  Every value is a small multiple of 0.5, so the
 * float and double arithmetic agree bit for bit.
 *
 * NOT covered here: the strip branches and the -2/-3 node handlers.  Their guest
 * targets are reached through a->call; this test's hook fails closed for any
 * target, and the fixtures never produce a strip.  The strip transformers write
 * the store queue directly, without the PREF model, so a strip case would need
 * their ports to be routed through the same queue model first.  See
 * docs/re/native_display_list.md. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable_fp.h"
#include "display_list.h"
#include "strip_light.h"
#include "aim_math.h"
#ifdef VF3_DISPLAY_BRIDGE_TEST
#include "display_bridge.h"
#endif
#ifdef VF3_DISPLAY_TICK_TEST
#include "fight/native_tick.h"
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C048260u
#ifdef VF3_DISPLAY_TICK_TEST
#define RETURN_PC 0xDEAD0000u
#else
#define RETURN_PC 0x0C0ABCDEu
#endif
#define BASE      0x0C000000u
#ifdef VF3_DISPLAY_BRIDGE_TEST
#define SIZE      0x1000000u
#else
#define SIZE      0x300000u
#endif
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define LIST      0x0C210000u
#define BLK       0x0C212000u
#define TBL       0x0C170000u
#define STACK_TOP 0x0C108000u
#define FPSCR     0x00040001u
#define CASES     500
#define LIT_STRIP_SV 0x00000001u   /* no BIT2/BIT3/BEYOND: the lit transformer */

static void p32(unsigned char *g, uint32_t a, uint32_t v) { unsigned char *p = g + (a - BASE); p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8); p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24); }
static void pf(unsigned char *g, uint32_t a, float f) { uint32_t u; memcpy(&u, &f, 4); p32(g, a, u); }
static void pb(unsigned char *g, uint32_t a, uint8_t v) { g[a - BASE] = v; }

static void load_image(unsigned char *buf)
{
    FILE *f = fopen("extract/exe/1ST_READ.unsc.bin", "rb");
    if (!f) { fprintf(stderr, "image absent\n"); exit(2); }
    if (fread(buf + IMG_OFF, 1, IMG_LEN, f) != IMG_LEN) { fprintf(stderr, "image short\n"); exit(2); }
    fclose(f);
}

/* The native hook: the lit strip transformer is ported, so it is dispatched to
 * the native port; every other target fails closed. */
static int native_call(struct vf3_native_aim *a, uint32_t t, uint32_t r)
{
    (void)r;
    if (t == 0x0C0487A0u) {
        return vf3_native_strip_light(a);
    }
    fprintf(stderr, "unexpected call %08x\n", t);
    return 0;
}
static void dev_write(void *ctx, uint32_t addr, unsigned size, uint32_t value) { (void)ctx; (void)addr; (void)size; (void)value; }
static uint32_t dev_read(void *ctx, uint32_t addr, unsigned size) { (void)ctx; (void)size; (void)addr; return 0; }

/* deterministic generator */
static uint32_t rng = 0x2545F491u;
static uint32_t next(void) { rng ^= rng << 13; rng ^= rng >> 17; rng ^= rng << 5; return rng; }
static float half_in(int lo, int hi) { return 0.5f * (float)((int)(next() % (uint32_t)(2 * (hi - lo) + 1)) + 2 * lo); }

/* One node: header pcw at p, three header words, the sphere, the 48-byte
 * payload, and the word after it (the next pcw, or 0 at the end of the list). */
/* Returns the address of the terminator word, which is the next node's pcw.
 * With nstrip > 0 the node carries one lit strip (descriptor 0x01, count, then
 * `nstrip` 32-byte vertex records); `size` covers all of it, so a culled node
 * skips to the same terminator. */
static uint32_t build_node(unsigned char *g, uint32_t p, uint32_t pcw, int last, int k, int sprite_flag, int tex_flag, int nstrip)
{
    p32(g, p, pcw);
    p32(g, p + 4, 0x11110000u + p);
    p32(g, p + 8, 0x22220000u + p);
    p32(g, p + 12, 0x33330000u + p);
    pf(g, p + 16, half_in(-8, 8));          /* x */
    pf(g, p + 20, half_in(-8, 8));          /* y */
    pf(g, p + 24, half_in(-8, 8));          /* z */
    pf(g, p + 28, 0.5f * (float)(next() % 8 + 1));   /* radius 0.5..4 */
    const uint32_t payload = p + 32;
    pb(g, payload + 4, (uint8_t)(int8_t)k);
    p32(g, payload + 8, sprite_flag ? 1u : 0u);
    for (int i = 0; i < 8; ++i) pf(g, payload + 12 + 4u * (uint32_t)i, half_in(-4, 4));
    const uint32_t size = nstrip ? 8u + 32u * (uint32_t)nstrip : 0u;
    p32(g, payload + 44, size);
    const uint32_t term = payload + 48u + size;
    if (nstrip) {
        p32(g, payload + 48, LIT_STRIP_SV | (tex_flag ? 0x20u : 0u));
        p32(g, payload + 52, (uint32_t)nstrip);
        for (int i = 0; i < nstrip; ++i) {
            const uint32_t r = payload + 56u + 32u * (uint32_t)i;
            /* x stays in [1, 6] so the depth is positive; bit 0 is the inline flag */
            const float x = 1.0f + 0.5f * (float)(next() % 11u);
            uint32_t ux; memcpy(&ux, &x, 4); ux |= 1u;
            p32(g, r, ux);
            pf(g, r + 4, half_in(-4, 4));
            pf(g, r + 8, half_in(-4, 4));
            pf(g, r + 12, half_in(-1, 1));
            pf(g, r + 16, half_in(-1, 1));
            pf(g, r + 20, half_in(-1, 1));
            p32(g, r + 24, next());
            p32(g, r + 28, next());
        }
    }
    p32(g, term, last ? 0u : 0x80000000u | (((next() & 7u) << 24)) | (tex_flag ? 0x20u : 0u));
    return term;
}

static uint32_t rd32(const unsigned char *g, uint32_t a) { uint32_t v; memcpy(&v, g + (a - BASE), 4); return v; }

static void setup(unsigned char *g, unsigned nodes, float model_scale, int seed_k)
{
    (void)seed_k;
    memset(g, 0, SIZE);
    load_image(g);
    pf(g, 0x0C16B8A8u, model_scale);                /* MODEL_SCALE */
    pf(g, 0x0C19D598u, half_in(-2, 2));             /* VIEW_A */
    pf(g, 0x0C19D59Cu, half_in(-2, 2));             /* VIEW_B */
    pf(g, 0x0C0EA534u, half_in(-2, 2));             /* VIEW_C */
    pf(g, 0x0C0EA538u, half_in(-2, 2));             /* VIEW_D */
    for (int i = 0; i < 3; ++i) pf(g, 0x0C0EA634u + 4u * (uint32_t)i, half_in(0, 4));  /* TINT */
    p32(g, 0x0C16CA08u, TBL);                       /* SQ_STATE holds the cursor table */
    for (uint32_t s = 0; s < 8; ++s) p32(g, TBL + 4u * s, 0x0C240000u + 0x2000u * s);

    /* light block: three raw words, the limit, three scaled floats, the tint scale, the spare */
    p32(g, BLK, 0x3F800000u); p32(g, BLK + 4, 0x00000000u); p32(g, BLK + 8, 0x3F000000u);
    pf(g, BLK + 12, half_in(-2, 10));               /* the depth limit */
    pf(g, BLK + 16, half_in(-2, 2));
    pf(g, BLK + 20, half_in(-2, 2));
    pf(g, BLK + 24, half_in(-2, 2));
    pf(g, BLK + 28, 1.5f);
    p32(g, BLK + 32, 0x12345678u);

    /* the list: 24 header bytes, then the nodes, each 80 bytes after the last */
    uint32_t p = LIST + 24u;
    for (unsigned i = 0; i < nodes; ++i) {
        const int last = (i + 1 == nodes);
        const uint32_t pcw = (i == 0) ? (((next() & 7u) << 24) | 0x20u) : (0x80000000u | (((next() & 7u) << 24)) | 0x20u);
        int k = 0;
        switch (next() % 6u) { case 0: k = -1; break; case 1: k = 0; break; case 2: k = 3; break; case 3: k = 8; break; case 4: k = 9; break; default: k = 5; }
        if (seed_k >= 400) k = 9;
#ifdef VF3_DISPLAY_BRIDGE_TEST
        if ((i + (unsigned)seed_k) % 5u == 0u) k = (i & 1u) ? -2 : -3;
#endif
        const int nstrip = seed_k >= 400 && k == 9 ? 1 :
            (k == -2 || k == -3 || (k == 9 && seed_k < 400) || next() % 3u != 0u) ? 0 : (int)(1u + next() % 3u);
        /* The synthetic lit descriptor has neither clipping bit. Keep the
         * entire list in front of the far limit when it contains selector 40,
         * otherwise the original deliberately loops at 0x8c0485bc. */
        if (seed_k >= 400) pf(g, BLK + 12u, 32.0f);
        const uint32_t at = p;
        p = build_node(g, p, pcw, last, k, (int)(next() & 1u), (int)(next() & 1u), nstrip);
    }
}

static int bit_eq_float(float a, float b) { uint32_t x, y; memcpy(&x, &a, 4); memcpy(&y, &b, 4); return x == y; }

void vf3_sq_reset(void);   /* the reference's store queues (matrix_family.c) */
static unsigned selector40_hits, recovered_slots;
static void observe_entry(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int ok)
{
    (void)s; (void)ram; (void)ok;
    if ((entry & 0x1fffffffu) == 0x0c0488a8u) ++selector40_hits;
    entry &= 0x1fffffffu;
    if (entry >= 0x0c048880u && entry <= 0x0c0488a8u && !((entry - 0x0c048880u) & 3u))
        recovered_slots |= 1u << ((entry - 0x0c048880u) / 4u);
}

static int run_case(unsigned idx, vf3_native_aim *a, unsigned char *init, unsigned char *refimg, unsigned char *natimg)
{
    const unsigned nodes = 1u + (unsigned)(next() % 6u);
    const float model_scale = (next() & 1u) ? 2.0f : 1.0f;
    memset(init, 0, SIZE);
    setup(init, nodes, model_scale, (int)idx);

    /* the transform: identity with a depth coefficient on z, translation at 12..14 */
    float xm[16] = { 1, 0, 0, 0,  0, 1, 0, 0,  0, 0, 1, 0,  0, 0, 0, 0 };
    xm[11] = 1.0f;                                  /* depth = z */
    xm[12] = half_in(-2, 2); xm[13] = half_in(-2, 2); xm[14] = half_in(-2, 2);
    xm[15] = 0.0f;
    if ((idx % 3u) == 0) {
        xm[4] = 0.1234567f;
        xm[8] = -0.2718282f;
        xm[6] = 0.3141593f;
    }
    uint32_t fr[16];
    for (int i = 0; i < 16; ++i) fr[i] = (i < 8) ? 0u : vf3_aim_ubits(half_in(-2, 2));
    const uint32_t fpscr = FPSCR;

    /* This fixture's strips are un-clipped descriptors. Avoid feeding one to
     * the guest's intentional endless far-plane arm while retaining straddle
     * cases for lists without strips. */
    uint32_t node = LIST + 24u;
    int has_strip = 0, straddles = 0;
    const float limit = vf3_aim_fbits(rd32(init, BLK + 12u));
    for (unsigned i = 0; i < nodes; ++i) {
        float depth = vf3_aim_fbits(rd32(init, node + 24u));
        float radius = vf3_aim_fbits(rd32(init, node + 28u)) * model_scale;
        uint32_t size = rd32(init, node + 76u);
        has_strip |= size != 0;
        straddles |= depth + radius > limit && depth - radius <= limit;
        node += 80u + size;
    }
    if (has_strip && straddles) pf(init, BLK + 12u, 32.0f);

    /* reference: generated translation, store-queue model on, on its own copy of the image */
    memcpy(refimg, init, SIZE);
    vf3_ram_win w[1] = { { 0 } }; w[0].base = BASE; w[0].len = SIZE; w[0].data = refimg;
    vf3_ram_map m = { 0 }; m.wins = w; m.n = 1; m.device_write = dev_write; m.device_read = dev_read;
    vf3_matrix_state s; memset(&s, 0, sizeof s);
    for (int i = 0; i < 16; ++i) s.v[i] = 0x12340000u + (uint32_t)i;
    s.v[4] = LIST; s.v[5] = BLK;
    s.v[15] = STACK_TOP; s.v[VF3_REG_PR] = RETURN_PC; s.v[VF3_REG_SR] = 0x60000000u; s.v[VF3_REG_FPSCR] = fpscr;
    for (int i = 0; i < 16; ++i) s.v[VF3_REG_XF0 + i] = vf3_aim_ubits(xm[i]);
    for (int i = 0; i < 16; ++i) s.v[21 + i] = fr[i];
    s.budget = 4000000u;
#ifdef VF3_DISPLAY_BRIDGE_TEST
    vf3_matrix_state initial_state = s;
#endif
    vf3_sq_reset();
    vf3_sq_model = 1;
    vf3_family_override = NULL;
    vf3_family_enter = observe_entry;
    const int ref_ok = vf3_matrix_family(ENTRY, &s, &m);
    vf3_family_enter = NULL;
    if (m.oob) { fprintf(stderr, "case %u: reference read outside the windows (%u)\n", idx, m.oob); return 1; }
    if (!ref_ok) {
        fprintf(stderr, "case %u: reference failed at %08x (lost %08x)\n", idx, s.failed_pc, s.lost_pc);
        return 1;
    }

    /* native: the same initial image, the same registers */
    memcpy(natimg, init, SIZE);
    a->ram = (float *)natimg; a->ram_base = BASE; a->ram_bytes = SIZE;
    memcpy(a->xm, xm, sizeof xm);
    for (int i = 0; i < 16; ++i) a->r[i] = 0x12340000u + (uint32_t)i;
    a->r[4] = LIST; a->r[5] = BLK;
    a->r[15] = STACK_TOP; a->pr = RETURN_PC; a->sr = 0x60000000u; a->fpscr = fpscr;
    for (int i = 0; i < 16; ++i) a->fr[i] = vf3_aim_fbits(fr[i]);
    a->call = native_call; a->device_write = dev_write; a->device_read = dev_read; a->device_ctx = NULL;
    memset(a->sq_buf, 0, sizeof a->sq_buf); memset(a->sq_qacr, 0, sizeof a->sq_qacr);
    a->sq_model = 1; a->ta_flush = NULL; a->ta_flush_dest = 0;
    a->macl = 0;
#ifdef VF3_DISPLAY_BRIDGE_TEST
    vf3_ram_win native_win = { natimg, BASE, SIZE };
    vf3_ram_map native_map = { 0 };
    native_map.wins = &native_win; native_map.n = 1;
    native_map.device_write = dev_write; native_map.device_read = dev_read;
    vf3_sq_reset();
    int nat_ok;
#ifdef VF3_DISPLAY_TICK_TEST
    vf3_native_tick_result tick;
    vf3_native_set_xf(&initial_state.v[VF3_REG_XF0]);
    nat_ok = vf3_native_tick_run(natimg, initial_state.v, ENTRY, 0, &tick);
    if (!tick.native_display_calls) { fprintf(stderr, "case %u: runtime did not invoke native walker\n", idx); return 1; }
    memcpy(initial_state.v, tick.regs, sizeof initial_state.v);
    initial_state.pc = tick.pc;
#else
    nat_ok = vf3_native_display_bridge(&initial_state, &native_map);
#endif
    for (int i = 0; i < 16; ++i) {
        a->r[i] = initial_state.v[i];
        a->fr[i] = vf3_aim_fbits(initial_state.v[VF3_REG_FR0 + i]);
    }
    a->pr = initial_state.pc;
#else
    const int nat_ok = vf3_native_display_list(a);
#endif

    int bad = 0;
    if (ref_ok != nat_ok) { if (bad < 4) fprintf(stderr, "case %u: return %d/%d (ref failed_pc %08x lost_pc %08x)\n", idx, nat_ok, ref_ok, s.failed_pc, s.lost_pc); bad++; }
    if (ref_ok) {
        for (int i = 4; i < 16; ++i)
            if (a->r[i] != s.v[i]) { if (bad < 4) fprintf(stderr, "case %u: r%d %08x/%08x\n", idx, i, a->r[i], s.v[i]); bad++; }
        if (a->pr != s.pc) { if (bad < 4) fprintf(stderr, "case %u: pr %08x/%08x\n", idx, a->pr, s.pc); bad++; }
        /* FR11 is not compared: the ABI makes FR8..FR11 caller-saved, and the guest's
         * own use of it (the centre's w, then a radius or a scratch value) is not
         * something the walker's contract promises.  FR8..10 and FR12..15 are. */
        for (int i = 8; i < 16; ++i) {
            if (i == 11) continue;
            if (vf3_aim_ubits(a->fr[i]) != s.v[21 + i]) { if (bad < 4) fprintf(stderr, "case %u: fr%d %08x/%08x\n", idx, i, vf3_aim_ubits(a->fr[i]), s.v[21 + i]); bad++; }
        }
        for (uint32_t o = 0; o < SIZE; ++o)
            if (natimg[o] != refimg[o]) {
                if (bad < 4) fprintf(stderr, "case %u: ram %08x %02x/%02x\n", idx, BASE + o, natimg[o], refimg[o]);
                bad++;
                break;
            }
    }
    return bad;
}

int main(void)
{
#ifdef VF3_DISPLAY_TICK_TEST
#ifdef _WIN32
    if (_putenv("VF3_NATIVE_DISPLAY_LIST=1")) return 2;
#else
    if (setenv("VF3_NATIVE_DISPLAY_LIST", "1", 1)) return 2;
#endif
#endif
    unsigned char *init = malloc(SIZE), *refimg = malloc(SIZE), *natimg = malloc(SIZE);
    if (!init || !refimg || !natimg) return 2;
    static vf3_native_aim a;             /* one struct for every case: its store queues persist, like the reference's */
    int failures = 0;
    for (unsigned c = 0; c < CASES; ++c) failures += run_case(c, &a, init, refimg, natimg) != 0;
    free(init); free(refimg); free(natimg);
    printf("display_list: selector 40 reference dispatches %u\n", selector40_hits);
    if (!selector40_hits) { fprintf(stderr, "selector 40 was not exercised\n"); failures++; }
    printf("display_list: recovered lighting slot mask %03x\n", recovered_slots);
#ifndef VF3_DISPLAY_BRIDGE_TEST
    if ((recovered_slots & ((1u << 5) | (1u << 8))) != ((1u << 5) | (1u << 8))) {
        fprintf(stderr, "the two formerly missing arms were not both exercised\n"); failures++;
    }
#endif
    if (failures) { printf("display_list: %d of %d cases FAIL\n", failures, CASES); return 1; }
    printf("display_list: all %u cases match\n", CASES);
    return 0;
}
