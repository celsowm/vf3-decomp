/* wall_band.c - native 0x8C0BF4B2, the wall-band probe leaf.
 *
 * Transcribed instruction by instruction from the generated body
 * (fight_adapters_2.c).  Call-free leaf: r4 = the output float pointer; the
 * global block pointer (0x0C0BF550) and the band table (0x0C0BF554) are read
 * from the pool at run time (they live in the 1ST_READ image).  The low nibble
 * of the byte at block+0x1C indexes the table (stride 4); fr3 = table[index] is
 * stored to *r4 and fr0 = fr4 - fr3 is the return value.
 *
 * FR width is four (FPSCR.SZ = 0); the subtract goes through the same
 * FPSCR-rounded wrapper as the other native FP leaves. */
#include "wall_band.h"
#include "aim_math.h"
#include <fenv.h>
#include <stdint.h>

#define R(n) (a->r[(n)])
#define F(n) (a->fr[(n)])

#define POOL_BLOCK 0x0C0BF550u
#define POOL_TABLE 0x0C0BF554u

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }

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

void vf3_native_wall_band(vf3_native_aim *a)
{
    R(5) = u32(a, POOL_BLOCK);
    R(1) = u32(a, POOL_TABLE);

    R(0) = (uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, R(5) + 0x1Cu);
    R(0) = (R(0) & 15u) << 2;                          /* the table index */

    F(3) = vf3_aim_fbits(u32(a, R(1) + R(0)));         /* fr3 = table[index] */
    vf3_aim_set_u32(a, R(4), vf3_aim_ubits(F(3)));     /* *r4 = fr3 */
    F(0) = F(4);
    F(0) = fop(a, F(0), F(3), '-');                    /* fr0 = fr4 - fr3 */
}