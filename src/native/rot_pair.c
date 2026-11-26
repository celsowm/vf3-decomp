/* rot_pair.c - native 0x8C09553C, the 2D rotation of a float pair by a 16-bit angle.
 *
 * Transcribed instruction by instruction from the generated body (the away_batch
 * carriers), in the order the guest runs it.  The guest reads the sine from the
 * literal pool at 0x0C0956F0 and the cosine from 0x0C0956F4; the native port calls
 * the native leaves vf3_native_sin_u16 / vf3_native_cos_u16 directly.
 *
 *   sin = first lookup  (FR15 after the first call)
 *   cos = second lookup (FR0 after the second call)
 *   A' = cos*A + sin*B    -> *r5
 *   B' = cos*B - sin*A    -> *r6
 *
 * Frame (S = entry r15, FPSCR.SZ = 0): S-4 fr15, S-8 r16, S-16 r4 (angle), S-24 r5,
 * S-20 r6, S-12 the sign-extended angle.  The exit pops fr15 and r16 back and leaves
 * r15 = S.  Scratch registers that the guest leaves with the callee's values (r2, r3,
 * r4 after the cosine) are reproduced as the body leaves them.
 *
 * Only the SZ = 0 store width is modelled (as in the ring probe); FPSCR.RM and the
 * DN flush follow the other native FP leaves. */
#include "rot_pair.h"
#include "sin_cos.h"
#include <fenv.h>
#include <math.h>
#include <stdint.h>

#define R(n) (a->r[(n)])
#define F(n) (a->fr[(n)])

#define POOL_SIN 0x0C0956F0u
#define POOL_COS 0x0C0956F4u

static float rdf(vf3_native_aim *a, uint32_t p) { return vf3_aim_fbits(vf3_aim_u32(a, p)); }
static void wrf(vf3_native_aim *a, uint32_t p, float f) { vf3_aim_set_u32(a, p, vf3_aim_ubits(f)); }

/* FPSCR-rounded binary op with the DN flush, as the other native FP leaves. */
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

/* Fused multiply-add rounded once: x*y + z (FR0 * FRm + FRn). */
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

void vf3_native_rot_pair(vf3_native_aim *a)
{
    const uint32_t s0 = R(15);

    /* prologue: fr15 at S-4, r16 at S-8, then the four words at S-16..S-24 */
    R(15) = s0 - 4u;
    vf3_aim_set_u32(a, R(15), vf3_aim_ubits(F(15)));
    R(15) -= 4u;
    vf3_aim_set_u32(a, R(15), R(16));
    R(15) -= 16u;                                   /* r15 = S-24 */
    vf3_aim_set_u32(a, R(15) + 8u, R(4));
    vf3_aim_set_u32(a, R(15), R(5));
    vf3_aim_set_u32(a, R(15) + 4u, R(6));

    R(4) = vf3_aim_u32(a, R(15) + 8u);
    R(3) = vf3_aim_u32(a, POOL_SIN);
    R(4) = (uint32_t)(int32_t)(int16_t)R(4);
    vf3_aim_set_u32(a, R(15) + 12u, R(4));          /* the sign-extended angle, shared by both lookups */

    R(16) = 0x0C095552u;
    vf3_native_sin_u16(a);                          /* r4 untouched; the sine lands in FR0 */

    R(3) = vf3_aim_u32(a, POOL_COS);
    F(15) = F(0);                                   /* sin */

    R(4) = vf3_aim_u32(a, R(15) + 12u);
    R(16) = 0x0C09555Au;
    vf3_native_cos_u16(a);                          /* r4 becomes 0x4000 - a'; the cosine lands in FR0 */

    R(2) = vf3_aim_u32(a, R(15));                   /* A's address */
    F(7) = F(0);                                    /* cos */
    F(6) = rdf(a, R(2));                            /* A */
    R(3) = vf3_aim_u32(a, R(15) + 4u);              /* B's address */
    F(7) = fop(a, F(7), F(6), '*');                 /* cos*A */
    F(4) = F(0);                                    /* cos */
    F(5) = rdf(a, R(3));                            /* B */
    R(3) = R(2);
    F(0) = F(5);                                    /* B */
    F(4) = fop(a, F(4), F(5), '*');                 /* cos*B */
    F(7) = fmac(a, F(0), F(15), F(7));              /* B*sin + cos*A = A' */
    F(15) = fop(a, F(15), F(6), '*');               /* sin*A */
    F(5) = F(7);
    wrf(a, R(3), F(5));                             /* *A = A' */
    F(4) = fop(a, F(4), F(15), '-');                /* cos*B - sin*A = B' */

    R(3) = vf3_aim_u32(a, R(15) + 4u);              /* B's address */
    R(15) += 16u;                                   /* S-8 */
    R(16) = vf3_aim_u32(a, R(15));
    R(15) += 4u;                                    /* S-4 */
    wrf(a, R(3), F(4));                             /* *B = B' */

    F(15) = rdf(a, R(15));
    R(15) += 4u;                                    /* S */
}
