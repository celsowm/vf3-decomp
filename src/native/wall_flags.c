/* wall_flags.c - native 0x8C0CAB30, classify a fighter's contact with the ring
 * boundary into three direction masks.
 *
 * Transcribed from the readable spec (src/fight/wall_flags.c) into the native
 * shape.  The helpers 0x8C0CA6C6 (ring_probe), 0x8C0CAA9C (range_flag),
 * 0x8C0BF4B2 (wall_band), 0x8C0769C6 (count_leading) and 0x8C042C20 (div_s32)
 * are native leaves.  The depth scan's NEAR_FN (0x8C06E8A2) is not modelled -
 * the type-1 path that reaches it fails closed (returns 0).
 *
 * The FP arithmetic is FPSCR-rounded (bit 0 = toward zero); FR width is four.
 * The prologue/epilogue save and restore r8..r14, fr13..fr15 and pr. */
#include "wall_flags.h"
#include "ring_probe.h"
#include "range_flag.h"
#include "wall_band.h"
#include "count_leading.h"
#include "div_helpers.h"
#include "aim_math.h"
#include <fenv.h>
#include <math.h>
#include <stdint.h>

#define R(n) (a->r[(n)])
#define F(n) (a->fr[(n)])
#define SIGN 0x80000000u

#define SET_T(c) (a->sr = (a->sr & ~1u) | ((c) ? 1u : 0u))
#define TST(x, y) SET_T((((x) & (y))) == 0u)
#define U8(addr) vf3_aim_u8(a, (addr))
#define S8(addr) ((uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, (addr)))

enum { STEPS = 28, TYPE_A = 0x0C0EA1E2u, TYPE_B = 0x0C0EA1BEu, SCAN_TABLE = 0x0C0EA1FEu,
       DEPTH_FN = 0x0C042C20u, SPEED_FN = 0x8C0BF4B2u, MASK_TABLE = 0x0C110994u };

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }
static void w32(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u32(a, p, v); }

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

#define FADD(d, m) F(d) = fop(a, F(d), F(m), '+')
#define FSUB(d, m) F(d) = fop(a, F(d), F(m), '-')
#define FMUL(d, m) F(d) = fop(a, F(d), F(m), '*')
#define FMAC(n, m) F(n) = fmac(a, F(0), F(m), F(n))
#define FMOV(d, m) F(d) = F(m)
#define GT(m, n)   (F(n) > F(m))

#define CALL(fn, ret) do { a->pr = (ret); fn(a); R(15) = f; } while (0)

/* SHLD: a negative count shifts right (logical), a positive one left; only the low 5 bits count. */
static uint32_t shld(uint32_t v, uint32_t n)
{
    const uint32_t c = n & 31u;
    if ((n & SIGN) == 0) return v << c;
    const uint32_t r = (0u - n) & 31u;
    return r == 0 ? 0u : v >> r;
}

int vf3_native_wall_flags(vf3_native_aim *a)
{
    const uint32_t rm = (a->fpscr >> 20) & 3u;
    if (rm >= 2u || (a->fpscr & 0x00180000u)) return 0;
    const uint32_t sp0 = R(15), pr0 = a->pr, f = sp0 - 104;
    const uint32_t saved[7] = { R(14), R(13), R(12), R(11), R(10), R(9), R(8) };
    const uint32_t saved_fr[3] = { vf3_aim_ubits(F(15)), vf3_aim_ubits(F(14)), vf3_aim_ubits(F(13)) };
    for (int i = 0; i < 7; ++i) w32(a, sp0 - 4u * (uint32_t)(i + 1), saved[i]);
    w32(a, sp0 - 32, saved_fr[0]);
    w32(a, sp0 - 36, saved_fr[1]);
    w32(a, sp0 - 40, saved_fr[2]);
    w32(a, sp0 - 44, (pr0 & 0x0FFFFFFFu) | 0x8C000000u);
    R(14) = R(4);
    R(3) = 0x0C29B864u;
    R(15) = f;
    w32(a, f + 28, R(3));
    R(2) = 0x0C29BCC4u;
    w32(a, f + 32, R(2));
    R(4) = R(14);
    CALL(vf3_native_ring_probe, 0x8C0CAB56u);
    R(4) = R(14);
    CALL(vf3_native_range_flag, 0x8C0CAB5Au);

    R(0) = 72;
    R(5) = u32(a, R(14));
    R(3) = u32(a, R(14) + R(0));
    w32(a, f + 16, R(3));
    R(3) = 0x20000000u;
    TST(R(5), R(3));
    R(10) = 0;
    if (!(a->sr & 1u)) { R(8) = 1; goto have_flag8; }
    R(2) = u32(a, f + 16);
    R(3) = 0x100;
    TST(R(3), R(2));
    if (a->sr & 1u) R(8) = R(10); else R(8) = 1;
have_flag8:
    R(11) = R(10);
    F(3) = vf3_aim_fbits(0x3E999999u);
    R(0) = 4;
    R(12) = R(11);
    R(9) = R(11);
    w32(a, f + R(0), vf3_aim_ubits(F(3)));
    R(0) = 20;
    F(4) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(3) = 0x185C;
    F(7) = vf3_aim_fbits(0x3D4CCCCCu);
    R(0) = 4;
    R(3) += R(14);
    FMOV(3, 4);
    F(4) = vf3_aim_fbits(u32(a, f + R(0)));
    R(0) = 0x138C;
    FADD(4, 3);
    R(13) = 0x80000000u;
    R(7) = u32(a, R(14) + R(0));
    w32(a, f + 48, R(3));
    R(4) = R(13);
    R(2) = 0x12AC;
    R(2) += R(14);
    w32(a, f + 52, R(2));
    R(3) = 0x15A8;
    R(3) += R(14);
    w32(a, f + 56, R(3));
    R(3) = 44;
    R(2) = 0x185C;
    R(2) += R(14);
    w32(a, f + 40, R(2));
    R(1) = 28;
    w32(a, f + 44, R(3));
    R(0) = u32(a, f + 28);
    R(0) = U8(R(0) + R(1));
    R(0) &= 15;
    SET_T(R(0) == 4);
    w32(a, f, R(0));
    if (R(0) == 4) goto type_a;
    SET_T(R(0) == 1);
    if (R(0) != 1) { R(6) = TYPE_B; goto type_done; }
type_a:
    R(6) = TYPE_A;
type_done:
    R(2) = STEPS;
    w32(a, f + 8, R(2));

step:
    R(3) = u32(a, f + 56);
    R(0) = 4;
    R(3) += 4;
    w32(a, f + 56, R(3));
    R(3) -= 4;
    F(3) = vf3_aim_fbits(u32(a, R(3)));
    R(3) = u32(a, f + 52);
    F(5) = vf3_aim_fbits(u32(a, R(7) + R(0)));
    R(7) += 12;
    R(3) += 4;
    w32(a, f + 52, R(3));
    R(3) -= 4;
    R(2) = S8(R(6));
    F(8) = vf3_aim_fbits(u32(a, R(3)));
    w32(a, f + 24, R(2));
    R(2) <<= 2;
    R(0) = u32(a, f + 48);
    FSUB(5, 8);
    R(3) = u32(a, R(0) + R(2));
    w32(a, f, R(3));
    R(2) = u32(a, f + 44);
    R(2) &= R(3);
    w32(a, f + 24, R(2));
    R(1) = u32(a, f + 40);
    R(1) += 4;
    w32(a, f + 40, R(1));
    R(1) -= 4;
    w32(a, R(1), R(3));
    R(3) = u32(a, f + 24);
    FMOV(6, 7);
    TST(R(3), R(3));
    FADD(6, 3);
    if (a->sr & 1u) {
        w32(a, f + 24, R(10));
    } else {
        R(3) = 1;
        w32(a, f + 24, R(3));
    }
    R(0) = u32(a, f);
    TST(32, R(0));
    FMOV(8, 5);
    if (a->sr & 1u) {
        w32(a, f + 36, R(10));
    } else {
        R(2) = 1;
        w32(a, f + 36, R(2));
    }
    FSUB(8, 4);
    R(0) = u32(a, f);
    TST(2, R(0));
    FSUB(5, 6);
    if (!(a->sr & 1u)) goto bit_b;

    R(3) = u32(a, f + 24);
    TST(R(3), R(3));
    if (a->sr & 1u) goto scan_x;
    R(3) = 0x800;
    TST(R(5), R(3));
    if (a->sr & 1u) goto scan_y;
scan_x:
    F(3) = 0;
    SET_T(GT(3, 8));
    if (a->sr & 1u) goto scan_x2;
    TST(R(8), R(8));
    if (!(a->sr & 1u)) goto scan_x2;
    R(3) = u32(a, f + 36);
    TST(R(3), R(3));
    if (a->sr & 1u) goto set_r12;
    R(2) = 0x800;
    TST(R(5), R(2));
    if (a->sr & 1u) goto scan_x2;
set_r12:
    R(12) |= R(4);
scan_x2:
    F(3) = 0;
    SET_T(GT(3, 5));
    if (!(a->sr & 1u)) R(9) |= R(4);
    goto step_end;
scan_y:
    F(3) = 0;
    SET_T(GT(3, 5));
    if (!(a->sr & 1u)) R(11) |= R(4);
    goto step_end;
bit_b:
    R(2) = u32(a, f + 16);
    R(3) = 0x08000000u;
    TST(R(3), R(2));
    if (a->sr & 1u) R(11) |= R(4);
step_end:
    R(3) = u32(a, f + 8);
    R(4) >>= 1;
    R(6) += 1;
    R(3) -= 1;
    TST(R(3), R(3));
    w32(a, f + 8, R(3));
    if (!(a->sr & 1u)) goto step;

    R(0) = 97;
    R(0) = U8(R(14) + R(0));
    SET_T(R(0) == 9);
    if (R(0) == 9) goto speed;
    R(0) = 0x98;
    R(3) = u32(a, f + 32);
    R(2) = 0x2000;
    R(1) = u32(a, R(3) + R(0));
    TST(R(2), R(1));
    if (!(a->sr & 1u)) goto check_speed;
speed:
    R(0) = 0x434;
    R(4) = R(15);
    R(3) = SPEED_FN;
    R(4) += 4;
    F(4) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    CALL(vf3_native_wall_band, 0x8C0CACDAu);
    F(3) = 0;
    SET_T(GT(3, 0));
    if (!(a->sr & 1u)) { R(12) = R(10); goto masks_done; }
check_speed:
    TST(R(11), R(11));
    if (!(a->sr & 1u)) goto mask_filter;
    R(0) = 0x1A04;
    R(0) = u32(a, R(14) + R(0));
    TST(4, R(0));
    if (!(a->sr & 1u)) goto mask_filter;
    R(12) = R(10);
    goto masks_done;
mask_filter:
    R(0) = 0x1A04;
    R(3) = 0x00800000u;
    R(2) = u32(a, R(14) + R(0));
    TST(R(3), R(2));
    if (!(a->sr & 1u)) {
        R(0) = 0x1A20;
        R(1) = U8(R(14) + R(0));
        R(0) = MASK_TABLE;
        R(1) <<= 2;
        R(3) = u32(a, R(0) + R(1));
        R(2) = ~R(3);
        w32(a, f, R(3));
        R(12) &= R(2);
    }
    R(3) = ~R(9);
    R(2) = ~R(11);
    R(12) &= R(3);
    R(12) &= R(2);
masks_done:
    R(0) = 0x14E0;
    R(8) = SCAN_TABLE;
    w32(a, R(14) + R(0), R(12));
    R(0) = 0x13D0;
    w32(a, R(14) + R(0), R(9));
    R(0) -= 8;
    w32(a, R(14) + R(0), R(11));
    w32(a, f, R(12));
    w32(a, f + 8, R(10));
    R(12) = 0x8C0769C6u;
    R(4) = u32(a, f);
    CALL(vf3_native_count_leading, 0x8C0CAD40u);
    for (;;) {
        SET_T(R(0) == 32);
        R(4) = R(0);
        if (R(0) == 32) break;
        R(0) = R(4);
        R(5) = S8(R(8) + R(0));
        R(2) = u32(a, f + 8);
        R(3) = -R(5);
        R(5) = R(13);
        R(5) = shld(R(5), R(3));
        R(3) = -R(4);
        R(4) = R(13);
        R(4) = shld(R(4), R(3));
        R(4) = ~R(4);
        R(5) |= R(2);
        w32(a, f + 8, R(5));
        R(3) = u32(a, f);
        R(4) &= R(3);
        w32(a, f, R(4));
        R(4) = u32(a, f);
        CALL(vf3_native_count_leading, 0x8C0CAD40u);
    }
    R(0) = 0x14D4;
    R(3) = u32(a, f + 8);
    w32(a, R(14) + R(0), R(3));
    w32(a, f, R(9));
    R(9) = R(10);
    R(4) = u32(a, f);
    CALL(vf3_native_count_leading, 0x8C0CAD74u);
    for (;;) {
        SET_T(R(0) == 32);
        R(4) = R(0);
        if (R(0) == 32) break;
        R(0) = R(4);
        R(5) = S8(R(8) + R(0));
        R(2) = u32(a, f);
        R(3) = -R(5);
        R(5) = R(13);
        R(5) = shld(R(5), R(3));
        R(3) = -R(4);
        R(4) = R(13);
        R(4) = shld(R(4), R(3));
        R(4) = ~R(4);
        R(4) &= R(2);
        R(9) |= R(5);
        w32(a, f, R(4));
        R(4) = u32(a, f);
        CALL(vf3_native_count_leading, 0x8C0CAD74u);
    }
    R(0) = 0x13C4;
    w32(a, R(14) + R(0), R(9));
    w32(a, f, R(11));
    R(11) = R(10);
    R(4) = u32(a, f);
    CALL(vf3_native_count_leading, 0x8C0CADA2u);
    for (;;) {
        SET_T(R(0) == 32);
        R(4) = R(0);
        if (R(0) == 32) break;
        R(0) = R(4);
        R(5) = S8(R(8) + R(0));
        R(2) = u32(a, f);
        R(3) = -R(5);
        R(5) = R(13);
        R(5) = shld(R(5), R(3));
        R(3) = -R(4);
        R(4) = R(13);
        R(4) = shld(R(4), R(3));
        R(4) = ~R(4);
        R(4) &= R(2);
        R(11) |= R(5);
        w32(a, f, R(4));
        R(4) = u32(a, f);
        CALL(vf3_native_count_leading, 0x8C0CADA2u);
    }

    R(0) = 0x13B4;
    w32(a, R(14) + R(0), R(11));
    R(2) = u32(a, f + 16);
    R(3) = 0x100;
    F(14) = 0;
    TST(R(3), R(2));
    FMOV(15, 14);
    FMOV(13, 14);
    if (a->sr & 1u) goto store_normal;

    R(0) = u32(a, f + 28);
    R(1) = 28;
    R(0) = U8(R(0) + R(1));
    R(0) &= 15;
    SET_T(R(0) == 1);
    if (R(0) != 1) goto depth_scan;
    /* the NEAR_FN depth path (0x8C06E8A2) is not modelled */
    return 0;

depth_scan:
    R(0) = 0x2258;
    R(5) = 6;
    R(3) = 0x0C119698u;
    R(4) = R(5);
    F(8) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) += 4;
    F(7) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) += 27;
    R(7) = U8(R(14) + R(0));
    w32(a, f + 16, R(3));
    R(7) = R(7) & 0xFFu;
depth_step:
    R(3) = R(5);
    R(3) -= R(4);
    w32(a, f, R(3));
    R(6) = u32(a, f + 16);
    R(2) = DEPTH_FN;
    R(6) += R(3);
    R(1) = S8(R(6));
    R(0) = 4;
    CALL(vf3_native_div_s32, 0x8C0CAE7Au);
    R(3) = 0x185C;
    R(6) = (uint32_t)(int32_t)(int8_t)R(0);
    R(6) <<= 2;
    R(3) += R(14);
    R(6) += R(3);
    R(6) = u32(a, R(6));
    R(2) = 4;
    TST(R(2), R(6));
    if (a->sr & 1u) {
        F(4) = 0;
        FMOV(5, 4);
    } else {
        FMOV(5, 8);
        FMOV(4, 7);
    }
    R(4) -= 1;
    SET_T(R(4) == 0);
    if (R(4) != 0) goto depth_step;

    R(3) = 0x12AC;
    R(4) = 28;
    R(0) = 0x138C;
    R(3) += R(14);
    R(5) = u32(a, R(14) + R(0));
    w32(a, f + 8, R(3));
    R(2) = 0x15A8;
    R(2) += R(14);
    w32(a, f + 16, R(2));
cell:
    R(3) = u32(a, f + 8);
    R(0) = 4;
    F(6) = vf3_aim_fbits(u32(a, R(5) + R(0)));
    R(3) += 4;
    w32(a, f + 8, R(3));
    R(3) -= 4;
    R(2) = u32(a, f + 16);
    F(10) = vf3_aim_fbits(u32(a, R(3)));
    R(2) += 4;
    FSUB(6, 10);
    w32(a, f + 16, R(2));
    R(2) -= 4;
    F(9) = vf3_aim_fbits(u32(a, R(2)));
    SET_T(GT(6, 9));
    R(5) += 12;
    if (!(a->sr & 1u)) goto cell_next;
    FSUB(9, 6);
    R(0) = 4;
    FMOV(3, 9);
    SET_T(GT(15, 3));
    w32(a, f + R(0), vf3_aim_ubits(F(9)));
    if (!(a->sr & 1u)) goto cell_next;
    R(0) = R(4);
    SET_T(R(0) == 13);
    FMOV(5, 8);
    FMOV(4, 7);
    if (R(0) == 13) goto take_depth;
    R(3) = 13;
    SET_T((int32_t)R(4) > (int32_t)R(3));
    R(6) = 2;
    R(6) &= R(7);
    if ((int32_t)R(4) > (int32_t)R(3)) {
        TST(R(6), R(6));
        if (a->sr & 1u) goto cell_next;
        goto take_depth;
    }
    TST(R(6), R(6));
    if (!(a->sr & 1u)) goto cell_next;
take_depth:
    R(0) = 4;
    F(15) = vf3_aim_fbits(u32(a, f + R(0)));
cell_next:
    R(4) -= 1;
    SET_T(R(4) == 0);
    if (R(4) != 0) goto cell;

    R(2) = u32(a, R(14));
    R(3) = 0x800;
    TST(R(3), R(2));
    if (!(a->sr & 1u)) {
        F(6) = vf3_aim_fbits(0x40000000u);
        FMUL(4, 6);
        FMUL(5, 6);
    }
    FMOV(14, 4);
    FMOV(13, 5);

store_normal:
    R(0) = 0x13A8;
    R(15) += 60;
    w32(a, R(14) + R(0), vf3_aim_ubits(F(13)));
    R(0) += 4;
    w32(a, R(14) + R(0), vf3_aim_ubits(F(15)));
    R(0) += 4;
    w32(a, R(14) + R(0), vf3_aim_ubits(F(14)));
    F(13) = vf3_aim_fbits(saved_fr[2]);
    F(14) = vf3_aim_fbits(saved_fr[1]);
    F(15) = vf3_aim_fbits(saved_fr[0]);
    R(8) = saved[6];
    R(9) = saved[5];
    R(10) = saved[4];
    R(11) = saved[3];
    R(12) = saved[2];
    R(13) = saved[1];
    R(14) = saved[0];
    a->pr = pr0;
    R(15) = sp0;
    return 1;
}