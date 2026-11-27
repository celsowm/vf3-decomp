/* anim_channels.c - native 0x8C09D670, the 63-channel animation sampler.
 *
 * Transcribed from the readable spec (src/fight/anim_channels.c) into the
 * native shape: guest registers in a->r[], the FR bank in a->fr[], SR in
 * a->sr, FPSCR in a->fpscr.  The record at obj+0x1D00 is
 * { u8 *stream @0, u8 *key_counts @4, float *data @8, u8 type[63] @12 }; each
 * channel yields one float at the output cursor (which advances by 4).
 *
 * The only reachable helper is FINISH 0x8C09D408 (vf3_native_negate_run).  The
 * wide 16-bit-key copy (0x8C09D838) is a tail-call taken only when the frame
 * length exceeds 255; the captured fights never reach it, so it is not modelled
 * (the entry sets SR.T and returns).  The FP arithmetic is FPSCR-rounded (bit 0
 * = toward zero, as vf3_fpu_binary); FR width is four (FPSCR.SZ = 0).
 *
 * Frame (f = sp0 - 48): f+0 the output cursor cell, f+4 the running output
 * cursor, f+8 the last type byte (type + 0xFE), f+12 the previous key time,
 * f+16 the stream cursor.  The prologue/epilogue save and restore
 * r8/r9/r11/r12/r13/r14 and pr, so the compared exit state is the caller's. */
#include "anim_channels.h"
#include "negate_run.h"
#include "aim_math.h"
#include <fenv.h>
#include <math.h>
#include <stdint.h>

#define R(n) (a->r[(n)])
#define F(n) (a->fr[(n)])

enum { LEN_OFF = 0x1A00, REC_OFF = 0x1D00, CHANNELS = 63,
       RET_FINISH = 0x8C09D816, LIT_SCALE = 0x0C09D830, LIT_MINUS_ONE = 0x0C09D834 };

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }
static void w32(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u32(a, p, v); }
static uint32_t u16(vf3_native_aim *a, uint32_t p) { return vf3_aim_h16(a, p); }
static uint8_t u8(vf3_native_aim *a, uint32_t p) { return (uint8_t)vf3_aim_u8(a, p); }

static float fop(vf3_native_aim *a, float x, float y, char op)
{
    int old = fegetround();
    fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float z;
    if (op == '+') z = x + y;
    else if (op == '-') z = x - y;
    else if (op == '/') z = x / y;
    else z = x * y;
    fesetround(old);
    uint32_t u = vf3_aim_ubits(z);
    if ((a->fpscr & 0x40000u) && !(u & 0x7f800000u) && (u & 0x7fffffu)) u &= 0x80000000u;
    return vf3_aim_fbits(u);
}
static float fmac(vf3_native_aim *a, float x, float y, float z)
{
    int old = fegetround();
    fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float r = fmaf(x, y, z);
    fesetround(old);
    uint32_t u = vf3_aim_ubits(r);
    if ((a->fpscr & 0x40000u) && !(u & 0x7f800000u) && (u & 0x7fffffu)) u &= 0x80000000u;
    return vf3_aim_fbits(u);
}
static float from_int(vf3_native_aim *a, int32_t v)
{
    int old = fegetround();
    fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float z = (float)v;
    fesetround(old);
    return z;
}

#define FADD(d, m) F(d) = fop(a, F(d), F(m), '+')
#define FSUB(d, m) F(d) = fop(a, F(d), F(m), '-')
#define FMUL(d, m) F(d) = fop(a, F(d), F(m), '*')
#define FDIV(d, m) F(d) = fop(a, F(d), F(m), '/')
#define FMAC(n, m) F(n) = fmac(a, F(0), F(m), F(n))

void vf3_native_anim_channels(vf3_native_aim *a)
{
    const uint32_t sp0 = R(15);
    const uint32_t pr0 = a->pr;
    const uint32_t frame = sp0 - 28u - 20u;
    const uint32_t t = R(6), obj = R(4);
    const uint32_t frame_len = u16(a, obj + LEN_OFF);

    R(0) = LEN_OFF; R(2) = 0xFF; R(3) = frame_len;
    if (frame_len > 0xFF) {                              /* the wide copy: not modelled */
        a->sr |= 1u;
        a->pr = pr0;
        return;
    }
    a->sr &= ~1u;

    const uint32_t saved[6] = { R(14), R(13), R(12), R(11), R(9), R(8) };
    for (int i = 0; i < 6; ++i) w32(a, sp0 - 4u * (uint32_t)(i + 1), saved[i]);
    w32(a, sp0 - 28u, pr0);
    R(15) = frame;

    const uint32_t cell = R(5);
    w32(a, frame, cell);
    R(0) = REC_OFF;
    const uint32_t rec = u32(a, obj + REC_OFF);
    R(8) = rec;
    uint32_t stream = u32(a, rec);                      /* frame+16 */
    w32(a, frame + 16, stream);
    R(14) = u32(a, rec + 8);                            /* data cursor */
    R(12) = u32(a, rec + 4);                            /* key counts cursor */
    R(3) = cell;
    uint32_t out = u32(a, cell);                        /* frame+4 */
    R(2) = out;
    w32(a, frame + 4, out);

    for (uint32_t ch = 0; ch < CHANNELS; ++ch) {
        R(9) = ch;
        R(5) = rec + 12u + ch;
        const uint32_t type_raw = (uint32_t)(int32_t)(int8_t)u8(a, rec + 12u + ch);
        const uint32_t type = type_raw & 0xFF;
        R(5) = type_raw; R(7) = type; R(0) = type;
        vf3_aim_set_u8(a, frame + 8, (uint8_t)(type_raw + 0xFE));

        if (type == 1) {
            F(4) = vf3_aim_fbits(u32(a, R(14)));
            R(14) += 4;
        } else if (type < 1) {
            R(5) = 1;
            F(4) = 0.0f;
        } else {
            const uint32_t linear = (type_raw + 0xFEu) & 0xFF;   /* 0 for type 2 */
            const int is_linear = (int8_t)linear == 0;
            stream += 1;
            w32(a, frame + 16, stream);
            R(13) = 0;
            const uint32_t n = u8(a, stream);
            R(5) = n;
            uint32_t prev = 0x100;
            w32(a, frame + 12, prev);
            R(0) = LEN_OFF;
            R(7) = (uint32_t)u16(a, obj + LEN_OFF) << 8;

            int hit = 0;
            if (n != 0) {
                for (;;) {
                    R(7) = u8(a, R(13) + R(12));
                    if ((int32_t)n > (int32_t)R(13)) {
                        R(7) <<= 8;
                    } else {
                        R(7) = (uint32_t)u16(a, obj + LEN_OFF) << 8;
                        break;
                    }
                    if ((int32_t)R(7) > (int32_t)t) break;
                    if (R(7) == t) { hit = 1; break; }
                    R(13) += 1;
                    prev = R(7);
                    w32(a, frame + 12, prev);
                }
            }

            R(0) = (uint32_t)(int32_t)(int8_t)linear;
            if (hit) {
                R(12) += n;
                R(7) = R(13) + 1;
                if (!is_linear) {
                    R(13) = n; R(11) = R(7);
                    R(13) += n; R(5) = n + R(13);
                    R(11) <<= 1; R(5) += 2; R(7) += R(11);
                }
                R(7) = (R(7) << 2) + R(14);
                F(4) = vf3_aim_fbits(u32(a, R(7)));
                R(5) += 2;
                R(14) += R(5) << 2;
            } else {
                R(11) = R(7) - prev;                        /* key interval */
                R(1) = t - prev;                            /* time into it */
                if (is_linear) {
                    F(3) = from_int(a, (int32_t)R(11));
                    R(7) = (R(13) << 2) + R(14);
                    F(2) = from_int(a, (int32_t)R(1));
                    F(4) = vf3_aim_fbits(u32(a, R(7)));
                    R(7) += 4;
                    R(12) += n;
                    F(5) = vf3_aim_fbits(u32(a, R(7)));
                    FSUB(5, 4);
                    F(6) = F(2);
                    FDIV(6, 3);
                    F(0) = F(5);
                    F(7) = F(2);
                    FMAC(4, 6);                             /* F4 = F0*F6 + F4 */
                } else {
                    R(7) = R(13) * 3;
                    R(2) = R(13);
                    F(3) = from_int(a, (int32_t)R(1));
                    R(7) = (R(7) << 2) + R(14);
                    F(2) = from_int(a, (int32_t)R(11));
                    F(8) = vf3_aim_fbits(u32(a, R(7) + 4));  /* tangent in */
                    F(5) = F(3);
                    F(9) = vf3_aim_fbits(u32(a, R(7) + 8));  /* tangent out */
                    F(1) = vf3_aim_fbits(u32(a, R(7) + 12)); /* next value */
                    R(0) = LIT_SCALE & 0x0FFFFFFFu;
                    FDIV(5, 2);                             /* u = (t-t0)/(t1-t0) */
                    F(4) = vf3_aim_fbits(u32(a, LIT_SCALE));
                    F(10) = F(3);
                    FMUL(9, 4);
                    R(0) = LIT_MINUS_ONE & 0x0FFFFFFFu;
                    F(7) = vf3_aim_fbits(u32(a, LIT_MINUS_ONE));
                    FMUL(8, 4);
                    F(11) = vf3_aim_fbits(u32(a, R(7)));    /* this value */
                    F(4) = F(9); F(0) = F(8); F(6) = F(5);
                    FMUL(4, 5);
                    FADD(6, 7);
                    F(3) = F(4);
                    FMAC(3, 6);                             /* F3 = F0*F6 + F3 */
                    F(0) = F(10);
                    F(8) = F(11);
                    R(2) = n; R(1) = n;
                    R(2) <<= 1;
                    R(12) += n;
                    F(4) = F(3);
                    FMUL(4, 6);
                    R(2) += R(1);
                    R(5) = R(2);
                    FMAC(8, 4);                             /* F8 = F0*F4 + F8 */
                    F(4) = F(6);
                    FADD(4, 6);
                    F(6) = F(11);
                    FSUB(6, 1);
                    F(0) = F(5);
                    FADD(4, 7);
                    FMUL(4, 6);
                    FMUL(4, 5);
                    FMAC(8, 4);                             /* F8 = F0*F4 + F8 */
                    F(4) = F(8);
                    R(5) += 2;
                }
                R(5) += 2;
                R(14) += R(5) << 2;
            }
        }

        w32(a, out, vf3_aim_ubits(F(4)));               /* the channel's value */
        out += 4;
        w32(a, frame + 4, out);
        R(3) = out;
        R(5) = CHANNELS;
    }

    R(9) = CHANNELS;
    R(5) = CHANNELS;
    a->sr |= 1u;
    R(4) = u32(a, u32(a, frame));
    R(15) = frame;
    a->pr = RET_FINISH;
    vf3_native_negate_run(a);

    R(3) = u32(a, frame + 4);
    R(2) = u32(a, frame);
    w32(a, R(2), R(3));
    R(15) = sp0;
    static const int pushed[6] = { 14, 13, 12, 11, 9, 8 };
    for (int i = 0; i < 6; ++i) R(pushed[i]) = saved[i];
    a->pr = pr0;
}