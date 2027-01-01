/* display_list.c - native 0x8C048260 (display_list), the model display-list walker.
 *
 * A plain-C transcription of the readable port src/fight/display_list.c onto
 * `vf3_native_aim`.  The readable port is the specification; the reading (the
 * layout of a list, the cull tests, the staging of headers and sprites) is in
 * that file's header and is not repeated here.
 *
 * Differences from the readable, all deliberate:
 *   - the guest's strip transformers and the -2/-3 node handlers are not
 *     inlined: a call goes through a->call with the registers the readable's
 *     call_strip sets, and the registers the callee leaves are read back.  A
 *     target the hook does not map returns 0 (fail closed).
 *   - the sphere transform accumulates each four-element dot in double and
 *     rounds once, matching the SH-4 FTRV model used by the reference.
 *   - the stores go through vf3_aim_store32 and the PREFs through vf3_aim_pref,
 *     so the store-queue model of the reference (sq_model) is reproduced.
 *
 * Only the register file, FR bank, XMTRX, PR, SR, the macl and the RAM are part
 * of the contract; the walker leaves r0..r3 alone and restores r8..r14, FR12..15
 * and PR from the frame it saves. */
#include "display_list.h"
#include "aim_math.h"

#include <fenv.h>
#include <math.h>
#include <stddef.h>
#include <stdint.h>

#define R(n) (a->r[(n)])
#define F(n) (a->fr[(n)])

enum {
    MODEL_SCALE = 0x0C16B8A8, VIEW_A = 0x0C19D598, VIEW_B = 0x0C19D59C,
    VIEW_C = 0x0C0EA534, VIEW_D = 0x0C0EA538, TINT = 0x0C0EA634, STAGE = 0x0C1A5920,
    SQ_STATE = 0x0C16CA08, QACR0 = 0xFF000038u, QACR1 = 0xFF00003Cu,
    SQ_REGION = 0xE0000000u, SQ_ADDR_MASK = 0x03FFFFFFu, SLOT = 32,
    SAVED_BYTES = 48, FRAME_BYTES = 40, LIST_HEADER = 24,
    ENTRY_LIT_STRIP = 0x0C0487A0u, ENTRY_QUAD_STRIP = 0x0C048600u, ENTRY_STRIP_F60 = 0x0C048F60u,
    ENTRY_STRIP_8E0 = 0x0C0488E0u, ENTRY_STRIP_D60 = 0x0C048D60u,
    ENTRY_NODE_M2 = 0x0C049080u, ENTRY_NODE_M3 = 0x0C0499E0u,
    RET_LIT = 0x0C04855Eu, RET_QUAD = 0x0C048570u, RET_F60 = 0x0C048578u,
    RET_8E0 = 0x0C0485ACu, RET_D60 = 0x0C0485B6u, RET_M2 = 0x0C04849Cu, RET_M3 = 0x0C0484B2u,
    PCW_LIST_SHIFT = 24, PCW_LIST_MASK = 7,
    NODE_BEYOND = 1,
    STRIP_BLEND_MASK = 3, STRIP_BLEND_SHIFT = 27, STRIP_NO_FOG = 0x40, STRIP_SELECT_8E0 = 0x10,
    STRIP_SELECT_BIT3 = 8, STRIP_SELECT_BIT2 = 4, STRIP_TEX_FLAG = 0x20,
    HDR_FOG_BIT = 2, HDR_SENT = 0x10,
    SPRITE_OFF = 12, SIZE_OFF = 44, STRIPS_OFF = 48, PAYLOAD_K = 4, PAYLOAD_WORD = 8
};

typedef struct {
    vf3_native_aim *a;
    uint32_t frame;                  /* sp after the prologue */
    uint32_t list, cursor, sq;       /* r4, r5, r6 */
    uint32_t pcw, hdr1, hdr2, hdr3;  /* the current node's header words */
    uint32_t selector;               /* r8 while strips run */
    uint32_t limit, tint_scale, table, spare;  /* r12, r13, r10, r7 */
    int32_t last_list;               /* r11 */
    float view_a, view_b, view_c, view_d, tint[3];
} walker;

static uint32_t rd(vf3_native_aim *a, uint32_t addr) { return vf3_aim_u32(a, addr); }
static float rdf(vf3_native_aim *a, uint32_t addr) { return vf3_aim_fbits(vf3_aim_u32(a, addr)); }
static void wr(vf3_native_aim *a, uint32_t addr, uint32_t v) { vf3_aim_store32(a, addr, v); }
static void wrf(vf3_native_aim *a, uint32_t addr, float f) { vf3_aim_store32(a, addr, vf3_aim_ubits(f)); }
static float fneg(float f) { return vf3_aim_fbits(vf3_aim_ubits(f) ^ 0x80000000u); }

/* One float operation under the FPSCR rounding mode (RM bit 0: toward zero). */
static float fop(vf3_native_aim *a, float x, float y, char op)
{
    const int old = fegetround();
    fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float z;
    if (op == '+') z = x + y;
    else if (op == '-') z = x - y;
    else if (op == '/') z = x / y;
    else z = x * y;
    fesetround(old);
    return vf3_aim_flush(a, z);
}

/* Match the FTRV model's product order and its choice of NaN payload when
 * both operands are NaNs. The host environment is restored after the dot. */
static float transform_row(vf3_native_aim *a, const float *m, int row,
                           const float v[4])
{
    fenv_t env;
    fegetenv(&env);
    fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile double sum = 0;
    for (int j = 0; j < 4; ++j) {
        float x = m[row + 4 * j], y = v[j];
        uint32_t xb = vf3_aim_ubits(x), yb = vf3_aim_ubits(y);
        volatile double term;
        if ((xb & 0x7fffffffu) > 0x7f800000u &&
            (yb & 0x7fffffffu) > 0x7f800000u)
            term = (double)vf3_aim_fbits((row ? yb : xb) | 0x00400000u);
        else
            term = (double)x * (double)y;
        if (j == 0 || !isnan(sum)) sum = j == 0 ? term : sum + term;
    }
    volatile float result = (float)sum;
    fesetenv(&env);
    return vf3_aim_flush(a, result);
}

void vf3_native_display_transform(vf3_native_aim *a, const float input[4], float output[4])
{
    float values[4];
    for (int i = 0; i < 4; ++i) values[i] = transform_row(a, a->xm, i, input);
    for (int i = 0; i < 4; ++i) output[i] = values[i];
}

static void read_header(vf3_native_aim *a, walker *w)
{
    (void)a;
    w->hdr1 = rd(a, w->list);
    w->hdr2 = rd(a, w->list + 4u);
    w->hdr3 = rd(a, w->list + 8u);
    w->list += 12u;
}

/* Point r6 at the node's list slot; reprogram the store queue when the list changes. */
static void select_list(vf3_native_aim *a, walker *w, int32_t slot)
{
    w->cursor = rd(a, w->table + (uint32_t)slot);
    if (slot != w->last_list) {
        wr(a, QACR0, w->cursor >> 24);
        wr(a, QACR1, w->cursor >> 24);
    }
    w->last_list = slot;
    w->sq = SQ_REGION | (w->cursor & SQ_ADDR_MASK);
}

/* The sprite's eight words at src, scaled by the tint triple (word 0 only by
 * 1.0, word 4 not at all) and written to the 32 bytes at dst. */
static void write_sprite(vf3_native_aim *a, const walker *w, uint32_t src, uint32_t dst)
{
    float v[8];
    for (int i = 0; i < 8; ++i) v[i] = rdf(a, src + 4u * (uint32_t)i);
    const float *t = w->tint;
    v[0] = fop(a, v[0], 1.0f, '*');
    v[1] = fop(a, v[1], t[0], '*');
    v[2] = fop(a, v[2], t[1], '*');
    v[3] = fop(a, v[3], t[2], '*');
    v[5] = fop(a, v[5], t[0], '*');
    v[6] = fop(a, v[6], t[1], '*');
    v[7] = fop(a, v[7], t[2], '*');
    for (int i = 0; i < 8; ++i) { F(i) = v[i]; wrf(a, dst + 4u * (uint32_t)i, v[i]); }
    F(11) = t[2];
}

/* Put the registers the strip transformers read into the file and call one
 * through the hook.  The callee's r4, r5, r6, r8 and r12 are read back. */
static int call_strip(vf3_native_aim *a, walker *w, uint32_t entry, uint32_t ret,
                      uint32_t strip, int t_flag)
{
    R(0) = strip;
    R(1) = strip;
    R(3) = w->frame + 36u;
    R(4) = w->list;
    R(5) = w->cursor;
    R(6) = w->sq;
    R(7) = w->spare;
    R(8) = w->selector;
    R(9) = STAGE + 16u;
    R(10) = w->table;
    R(11) = (uint32_t)w->last_list;
    R(12) = w->limit;
    R(13) = w->tint_scale;
    a->sr = (a->sr & ~1u) | (t_flag ? 1u : 0u);
    R(15) = w->frame;
    a->pr = ret;
    if (!a->call(a, entry, ret)) return 0;
    w->list = R(4);
    w->cursor = R(5);
    w->sq = R(6);
    w->selector = R(8);
    w->limit = R(12);
    return 1;
}

/* Cull path: skip the node, drawing only its sprite.  Returns 1 at the end of the list. */
static int skip_node(vf3_native_aim *a, walker *w)
{
    const uint32_t payload = w->list;
    wr(a, w->sq, w->pcw);
    const uint32_t size = rd(a, payload + SIZE_OFF);
    w->list = payload + STRIPS_OFF + size;
    const uint32_t emit_pcw = w->pcw;
    w->pcw = rd(a, w->list);
    w->list += 4u;
    if (w->pcw == 0u) return 1;

    const uint32_t word = rd(a, payload + PAYLOAD_WORD);
    if (!(word & 1u) && (emit_pcw & STRIP_TEX_FLAG)) {
        wr(a, w->sq + 4u, 0u);
        wr(a, w->sq + 8u, 0u);
        wr(a, w->sq + 12u, 0u);
        vf3_aim_pref(a, w->sq);
        write_sprite(a, w, payload + SPRITE_OFF, w->sq + SLOT);
        w->cursor += 2u * SLOT;
        vf3_aim_pref(a, w->sq + SLOT);
        w->sq += 2u * SLOT;
        wr(a, w->table + (uint32_t)w->last_list, w->cursor);
    }
    read_header(a, w);
    return 0;
}

/* Write the polygon header slot of one strip (patched from the staged node
 * header) and flush it. */
static void write_strip_header(vf3_native_aim *a, walker *w, uint32_t strip)
{
    const uint32_t hdr0 = (rd(a, STAGE) & ~(uint32_t)HDR_FOG_BIT) | ((strip & STRIP_NO_FOG) >> 5);
    const int already_sent = (hdr0 & HDR_SENT) != 0;
    if (!already_sent) wr(a, STAGE, hdr0 | HDR_SENT);
    const uint32_t blend = (strip & STRIP_BLEND_MASK) << STRIP_BLEND_SHIFT;
    const uint32_t hdr1 = (rd(a, STAGE + 4u) & ~(STRIP_BLEND_MASK << STRIP_BLEND_SHIFT)) | blend;
    wr(a, w->sq + 8u, rd(a, STAGE + 8u));
    wr(a, w->sq + 12u, rd(a, STAGE + 12u));
    wr(a, w->sq, hdr0);
    wr(a, w->sq + 4u, hdr1);
    w->cursor += SLOT;
    vf3_aim_pref(a, w->sq);
    w->sq += SLOT;
    if (!already_sent) {                  /* the staged sprite slot goes out behind the first header */
        vf3_aim_pref(a, w->sq);
        w->sq += SLOT;
        w->cursor += SLOT;
    }
}

int vf3_native_display_list(vf3_native_aim *a)
{
    if (a->fpscr & 0x00100000u) return 0;
    walker w;
    for (size_t i = 0; i < sizeof w; ++i) ((unsigned char *)&w)[i] = 0;
    w.a = a;
    const uint32_t sp0 = R(15), pr = a->pr, macl = a->macl;

    /* the frame: the saved FR12..15 and r14..r8, then PR (48 bytes) */
    uint32_t saved[16];
    for (int i = 0; i < 4; ++i) saved[i] = vf3_aim_ubits(F(15 - i));
    for (int i = 0; i < 7; ++i) saved[4 + i] = R(14 - i);
    for (int i = 0; i < 4; ++i) wr(a, sp0 - 4u * (uint32_t)(i + 1), saved[i]);
    for (int i = 0; i < 7; ++i) wr(a, sp0 - 16u - 4u * (uint32_t)(i + 1), saved[4 + i]);
    wr(a, sp0 - 48u, pr);
    w.frame = sp0 - SAVED_BYTES - FRAME_BYTES;

    /* model scale: its reciprocal scales the light block, the magnitude the sphere radii; reset to 1 */
    w.list = R(4) + LIST_HEADER;
    const float model_scale = rdf(a, MODEL_SCALE);
    const float inv_scale = fop(a, 1.0f, model_scale, '/');
    const float radius_scale = vf3_aim_fbits(vf3_aim_ubits(model_scale) & 0x7FFFFFFFu);
    wrf(a, MODEL_SCALE, 1.0f);
    w.view_a = rdf(a, VIEW_A);
    w.view_b = rdf(a, VIEW_B);
    w.view_c = rdf(a, VIEW_C);
    w.view_d = rdf(a, VIEW_D);
    for (int i = 0; i < 3; ++i) w.tint[i] = rdf(a, TINT + 4u * (uint32_t)i);
    wrf(a, w.frame, 1.0f);
    wrf(a, w.frame + 4u, radius_scale);
    wr(a, w.frame + 8u, vf3_aim_ubits(w.view_a));
    wr(a, w.frame + 12u, vf3_aim_ubits(w.view_b));
    wr(a, w.frame + 16u, vf3_aim_ubits(w.view_c));
    wr(a, w.frame + 20u, vf3_aim_ubits(w.view_d));
    for (int i = 0; i < 3; ++i) wr(a, w.frame + 24u + 4u * (uint32_t)i, vf3_aim_ubits(w.tint[i]));
    wr(a, w.frame + 36u, STAGE);

    /* light block */
    const uint32_t blk = R(5);
    F(10) = vf3_aim_fbits(rd(a, blk));
    F(8) = vf3_aim_fbits(rd(a, blk + 4u));
    F(9) = vf3_aim_fbits(rd(a, blk + 8u));
    w.limit = rd(a, blk + 12u);
    F(14) = fop(a, rdf(a, blk + 16u), inv_scale, '*');
    F(12) = fop(a, rdf(a, blk + 20u), inv_scale, '*');
    F(13) = fop(a, rdf(a, blk + 24u), inv_scale, '*');
    w.tint_scale = rd(a, blk + 28u);
    w.spare = rd(a, blk + 32u);
    R(7) = w.spare;                      /* the guest keeps the spare word in r7 */
    w.table = rd(a, SQ_STATE);
    w.last_list = -1;

    w.pcw = rd(a, w.list);
    w.list += 4u;
    read_header(a, &w);
    R(15) = w.frame;

    for (;;) {
        F(11) = 1.0f;
        /* sphere centre and radius, centre through XMTRX (the four rows of ftrv) */
        const float cx = vf3_aim_fbits(rd(a, w.list));
        const float cy = vf3_aim_fbits(rd(a, w.list + 4u));
        const float cz = vf3_aim_fbits(rd(a, w.list + 8u));
        float t[4];
        const float v[4] = { cx, cy, cz, 1.0f };
        vf3_native_display_transform(a, v, t);
        const float x = t[0], y = t[1], z = t[2];
        const float depth = t[3];
        const float radius = fop(a, rdf(a, w.list + 12u), radius_scale, '*');
        w.list += 16u;
        select_list(a, &w, (int32_t)(((w.pcw >> PCW_LIST_SHIFT) & PCW_LIST_MASK) << 2));

        /* depth range against the limit */
        const float limit = vf3_aim_fbits(w.limit);
        const float far_edge = fop(a, depth, radius, '+');
        const int reaches = far_edge > limit;
        const float near_edge = fop(a, fop(a, far_edge, radius, '-'), radius, '-');
        w.limit &= ~(uint32_t)NODE_BEYOND;
        if (reaches) w.limit += NODE_BEYOND;
        int culled = reaches && near_edge > limit;

        const uint32_t payload = w.list;
        if (!culled) {
            /* the staged header tracks how far the tests got */
            const float neg_r = fneg(radius);
            const float low_y = fop(a, w.view_a, neg_r, '*');
            const float low_z = fop(a, w.view_b, neg_r, '*');
            wr(a, STAGE + 12u, w.hdr3);
            wr(a, STAGE + 8u, w.hdr2);
            if (!(y > low_y) || !(z > low_z)) {
                culled = 1;
            } else {
                const float high_y = fop(a, fop(a, w.view_c, x, '*'), low_y, '-');
                wr(a, STAGE + 4u, w.hdr1);
                if (y > high_y) {
                    culled = 1;
                } else {
                    const float high_z = fop(a, fop(a, w.view_d, x, '*'), low_z, '-');
                    wr(a, STAGE, w.pcw);
                    if (z > high_z) culled = 1;
                }
            }
        }
        if (culled) {
            if (skip_node(a, &w)) break;
            continue;
        }

        /* visible: stage the sprite, derive the lighting selector */
        const uint32_t sprite_word = rd(a, payload + PAYLOAD_WORD);
        const int32_t k = (int8_t)vf3_aim_u8(a, payload + PAYLOAD_K);
        F(15) = vf3_aim_fbits(sprite_word);
        w.list = payload + STRIPS_OFF;
        if (!(sprite_word & 1u)) write_sprite(a, &w, payload + SPRITE_OFF, w.sq + SLOT);

        int reset = 0;
        if (k >= 0) {
            F(15) = fop(a, vf3_aim_fbits(sprite_word), vf3_aim_fbits(w.tint_scale), '*');
            w.selector = (uint32_t)k << 2;
            if (k > 8) w.selector = (w.selector == 64u) ? 36u : 40u;
        } else if (k == -2 || k == -3) {
            w.selector = (uint32_t)k;
            if (!call_strip(a, &w, k == -2 ? ENTRY_NODE_M2 : ENTRY_NODE_M3,
                            k == -2 ? RET_M2 : RET_M3, (uint32_t)k, 0))
                return 0;
            if (a->sr & 1u) break;
            w.pcw = w.selector;
            read_header(a, &w);
            continue;
        } else {
            reset = 1;
        }
        if (reset) { w.selector = 0; F(15) = vf3_aim_fbits(0x3F800000u); }

        /* the node's strips */
        for (;;) {
            const int32_t strip = (int32_t)rd(a, w.list);
            w.list += 4u;
            if (strip <= 0) {
                w.pcw = (uint32_t)strip;
                wr(a, w.table + (uint32_t)w.last_list, w.cursor);
                if (strip == 0) goto done;
                read_header(a, &w);
                break;
            }
            write_strip_header(a, &w, (uint32_t)strip);

            const int beyond = (w.limit & NODE_BEYOND) != 0;
            w.limit &= ~(uint32_t)NODE_BEYOND;
            const uint32_t sv = (uint32_t)strip;
            if (beyond) {
                if (!(sv & STRIP_NO_FOG)) w.limit += 1u;
                const int t_flag = !(sv & STRIP_TEX_FLAG);
                if (sv & STRIP_SELECT_8E0) {
                    if (!call_strip(a, &w, ENTRY_STRIP_8E0, RET_8E0, sv, t_flag)) return 0;
                } else if (sv & STRIP_SELECT_BIT3) {
                    if (!call_strip(a, &w, ENTRY_STRIP_D60, RET_D60, sv, t_flag)) return 0;
                } else {
                    return 0;               /* the original spins forever here: fail closed */
                }
            } else if (sv & STRIP_SELECT_BIT3) {
                if (!call_strip(a, &w, ENTRY_STRIP_F60, RET_F60, sv, !(sv & STRIP_SELECT_BIT2))) return 0;
            } else if (sv & STRIP_SELECT_BIT2) {
                if (!call_strip(a, &w, ENTRY_QUAD_STRIP, RET_QUAD, sv, 0)) return 0;
            } else {
                if (!call_strip(a, &w, ENTRY_LIT_STRIP, RET_LIT, sv, 1)) return 0;
            }
        }
    }
done:
    for (int i = 0; i < 4; ++i) F(15 - i) = vf3_aim_fbits(saved[i]);
    for (int i = 0; i < 7; ++i) R(14 - i) = saved[4 + i];
    R(4) = w.list;
    R(5) = w.cursor;
    R(6) = w.sq;
    R(15) = sp0;
    a->pr = pr;
    a->macl = macl;
    return 1;
}
