/* state_rotate.c - native 0x8C06DEC6, the fighter-vector rotator.
 *
 * Transcribed instruction by instruction from the generated body (fight_adapters_0),
 * in the order the guest runs it.  The branch at 0x8C06DF5E is a plain `bt` (no delay
 * slot); the `bra` at 0x8C06DF6E has its delay slot (the store of FR6 at offset 980)
 * on the not-taken arm, as the disassembly shows.
 *
 * Pool reads (from the image, not invented): the struct global at 0x0C06DFCC, the
 * vector offset 256 at 0x0C06DFC4, the turned-vector offset 984 at 0x0C06DFC6, the
 * normalised-pair offset 968 at 0x0C06DFC8, the constant -1.0 at 0x0C06DFDC, the
 * constant 0.5 at 0x0C06DFE4 and the rotation helper at 0x0C06DFE0.
 *
 * The helper is the native rotation (vf3_native_rot_pair) with r4 = angle, r5 = sp-20,
 * r6 = sp-24 (the frame's two floats) and the return address 0x0C06DEF6.
 *
 * FR width is 4 (FPSCR.SZ = 0).  The FP arithmetic goes through the same FPSCR-rounded
 * wrappers as the rotation helper.  SR.T is the result of the one comparison that sets
 * it (fr7 > fr3); every later instruction leaves it alone. */
#include "state_rotate.h"
#include "rot_pair.h"
#include "aim_math.h"
#include <fenv.h>
#include <math.h>
#include <stdint.h>

#define R(n) (a->r[(n)])
#define F(n) (a->fr[(n)])

#define RET_ROT 0x0C06DEF6u

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }
static void w32(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u32(a, p, v); }
static uint32_t sext16(uint32_t lo) { return (uint32_t)(int32_t)(int16_t)(uint16_t)lo; }
static uint32_t u16(vf3_native_aim *a, uint32_t p)
{
    return (uint32_t)vf3_aim_u8(a, p) | ((uint32_t)vf3_aim_u8(a, p + 1) << 8);
}

/* matrix_load / matrix_store of one FR register (FR width 4) */
static void ld(vf3_native_aim *a, unsigned n, uint32_t addr) { F(n) = vf3_aim_fbits(u32(a, addr)); }
static void st(vf3_native_aim *a, unsigned n, uint32_t addr) { w32(a, addr, vf3_aim_ubits(F(n))); }
static void mv(vf3_native_aim *a, unsigned dst, unsigned src) { F(dst) = F(src); }

/* FPSCR-rounded binary op with the DN flush, as the rotation helper. */
static float fop(vf3_native_aim *a, float x, float y, char op)
{
    int old = fegetround();
    fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float z;
    if (op == '+') z = x + y;
    else if (op == '-') z = x - y;
    else z = x * y;
    fesetround(old);
    uint32_t u = vf3_aim_ubits(z);
    if ((a->fpscr & 0x40000u) && !(u & 0x7f800000u) && (u & 0x7fffffu)) u &= 0x80000000u;
    return vf3_aim_fbits(u);
}

/* Fused multiply-add rounded once: x*y + z. */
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

void vf3_native_state_rotate(vf3_native_aim *a)
{
    const uint32_t s = R(15);

    /* prologue */
    R(15) = s - 4u;  w32(a, R(15), R(14));
    R(15) = s - 8u;  st(a, 15, R(15));
    R(15) = s - 12u; st(a, 14, R(15));
    R(3) = u32(a, 0x0C06DFCCu);
    R(15) = s - 16u; w32(a, R(15), R(16));
    R(14) = u32(a, R(3));
    F(3) = 0.0f;
    R(0) = sext16(u16(a, R(14) + 30u));
    R(15) = s - 24u;
    R(5) = R(15);
    R(6) = R(15);
    R(4) = R(0);
    R(0) = sext16(u16(a, 0x0C06DFC4u));              /* 256 */
    ld(a, 15, R(14) + R(0));
    R(0) += 8u;
    ld(a, 14, R(14) + R(0));
    R(0) = 4u;
    w32(a, R(15) + R(0), vf3_aim_ubits(F(3)));       /* the frame's second word: 0.0 */
    R(0) = 0x0C06DFDCu;
    ld(a, 3, R(0));                                  /* -1.0 */
    st(a, 3, R(15));
    R(2) = u32(a, 0x0C06DFE0u);                      /* the rotation helper */

    /* the rotation helper: A = *r5 (sp-20), B = *r6 (sp-24) */
    R(16) = RET_ROT;
    R(5) += 4u;
    vf3_native_rot_pair(a);

    R(0) = 4u;
    ld(a, 2, R(15));                                 /* -cos */
    ld(a, 3, R(15) + R(0));                          /* -sin */
    R(0) = sext16(u16(a, 0x0C06DFC6u));              /* 984 */
    F(14) = fop(a, F(14), F(2), '+');
    F(15) = fop(a, F(15), F(3), '+');
    st(a, 15, R(14) + R(0));
    R(0) += 4u;
    st(a, 14, R(14) + R(0));
    R(0) = 0x70u;
    ld(a, 4, R(14) + R(0));
    R(0) = 0x78u;
    mv(a, 7, 14);
    mv(a, 11, 4);
    F(11) = fop(a, F(11), F(15), '-');
    ld(a, 5, R(14) + R(0));
    F(7) = fop(a, F(7), F(4), '*');
    R(0) += 0x40u;                                   /* 0xB8 */
    mv(a, 10, 14);
    F(15) = fop(a, F(15), F(5), '*');
    ld(a, 8, R(14) + R(0));
    R(0) += 8u;                                      /* 0xC0 */
    F(10) = fop(a, F(10), F(5), '-');
    mv(a, 3, 7);
    ld(a, 6, R(14) + R(0));
    R(0) = 0x0C06DFE4u;
    mv(a, 7, 15);
    F(7) = fop(a, F(7), F(3), '-');
    mv(a, 3, 4);
    F(3) = fop(a, F(3), F(8), '+');
    ld(a, 9, R(0));                                  /* 0.5 */
    R(0) = 4u;
    st(a, 3, R(15) + R(0));
    R(0) = 4u;
    mv(a, 2, 5);
    F(2) = fop(a, F(2), F(6), '+');
    st(a, 2, R(15));
    ld(a, 1, R(15) + R(0));
    F(1) = fop(a, F(1), F(9), '*');
    st(a, 1, R(15) + R(0));
    ld(a, 3, R(15));
    F(3) = fop(a, F(3), F(9), '*');
    st(a, 3, R(15));
    mv(a, 0, 10);
    F(7) = fmac(a, F(0), F(1), F(7));
    mv(a, 0, 11);
    mv(a, 2, 7);
    F(2) = fmac(a, F(0), F(3), F(2));
    F(3) = 0.0f;
    mv(a, 7, 2);

    /* fcmp/gt fr3, fr7: T = fr7 > fr3 */
    const int t = F(7) > F(3);
    a->sr = (a->sr & ~1u) | (t ? 1u : 0u);
    if (t) {
        /* T path: the store order is 8, 6, 4, 5 from 968 */
        R(0) = sext16(u16(a, 0x0C06DFC8u));
        st(a, 8, R(14) + R(0));
        R(0) += 4u; st(a, 6, R(14) + R(0));
        R(0) += 4u; st(a, 4, R(14) + R(0));
        R(0) += 4u; st(a, 5, R(14) + R(0));
    } else {
        /* not-taken path: 4, 5, 8, then fr6 in the bra's delay slot */
        R(0) = sext16(u16(a, 0x0C06DFC8u));
        st(a, 4, R(14) + R(0));
        R(0) += 4u; st(a, 5, R(14) + R(0));
        R(0) += 4u; st(a, 8, R(14) + R(0));
        R(0) += 4u; st(a, 6, R(14) + R(0));
    }

    /* epilogue: the saved r16, fr14, fr15 and r14 */
    R(15) += 8u;                                     /* sp-16 */
    R(16) = u32(a, R(15));
    R(15) += 4u;
    ld(a, 14, R(15));
    R(15) += 4u;
    ld(a, 15, R(15));
    R(15) += 4u;
    const uint32_t target = R(16);
    R(14) = u32(a, R(15));                           /* saved r14 at sp0-4 */
    R(15) += 4u;                                     /* back to sp0 */
    a->pr = target;
}
