/* steer_flags.c - native 0x8C0C6770, the per-frame steering-input builder.
 *
 * Transcribed from the readable spec (src/fight/steer_flags.c) into the native
 * shape: guest registers in a->r[], the FR bank in a->fr[], SR in a->sr, FPSCR
 * in a->fpscr.  The three helpers are the native leaves
 * vf3_native_terrain_height (0x8C068E0E), vf3_native_atan_table (0x8C069624) and
 * vf3_native_terrain_probe_flip (0x8C06911C); the FP arithmetic is FPSCR-rounded
 * (bit 0 = toward zero, as vf3_fpu_binary).  FR width is four (FPSCR.SZ = 0).
 *
 * Frame (f = sp0 - 112): f+0 loop counter / mode, f+4 ring cursor / flag word,
 * f+8 the global block pointer, f+40 the second record, f+44..f+56 the walking
 * pointers.  The prologue/epilogue save and restore r8..r14, fr12..fr15 and pr,
 * so the compared exit state is the caller's. */
#include "steer_flags.h"
#include "terrain_height.h"
#include "atan_table.h"
#include "terrain_probe.h"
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

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }
static void w32(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u32(a, p, v); }
static uint32_t u16(vf3_native_aim *a, uint32_t p) { return vf3_aim_h16(a, p); }
static void w16(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u16(a, p, (uint16_t)v); }
static void ld(vf3_native_aim *a, unsigned n, uint32_t addr) { F(n) = vf3_aim_fbits(u32(a, addr)); }
static void st(vf3_native_aim *a, unsigned n, uint32_t addr) { w32(a, addr, vf3_aim_ubits(F(n))); }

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

#define CALL_TERRAIN(ret) do { a->pr = (ret); vf3_native_terrain_height(a); R(15) = f; } while (0)
#define CALL_ATAN(ret)    do { a->pr = (ret); vf3_native_atan_table(a); R(15) = f; } while (0)
#define CALL_CLEAR(ret)   do { a->pr = (ret); vf3_native_terrain_probe_flip(a); R(15) = f; } while (0)
#define ANGLE(ret) do { F(5) = vf3_aim_fbits(vf3_aim_ubits(F(3)) ^ SIGN); CALL_TERRAIN(ret); } while (0)

/* SHLD: a negative count shifts right (logical), a positive one left; only the low 5 bits count. */
static uint32_t shld(uint32_t v, uint32_t n)
{
    const uint32_t c = n & 31u;
    if ((n & SIGN) == 0) return v << c;
    const uint32_t r = (0u - n) & 31u;
    return r == 0 ? 0u : v >> r;
}

void vf3_native_steer_flags(vf3_native_aim *a)
{
    const uint32_t rm = (a->fpscr >> 20) & 3u;
    if (rm >= 2u || (a->fpscr & 0x00180000u)) return;

    const uint32_t sp0 = R(15);
    const uint32_t pr0 = a->pr;
    const uint32_t f = sp0 - 112;
    const uint32_t saved_r[7] = { R(14), R(13), R(12), R(11), R(10), R(9), R(8) };
    const uint32_t saved_fr[4] = { vf3_aim_ubits(F(15)), vf3_aim_ubits(F(14)),
                                   vf3_aim_ubits(F(13)), vf3_aim_ubits(F(12)) };
    for (int i = 0; i < 7; ++i) w32(a, sp0 - 4u * (uint32_t)(i + 1), saved_r[i]);
    for (int i = 0; i < 4; ++i) w32(a, sp0 - 32u - 4u * (uint32_t)i, saved_fr[i]);
    w32(a, sp0 - 48, (pr0 & 0x0FFFFFFFu) | 0x8C000000u);
    R(1) = 28;
    R(14) = R(4);
    R(4) = 15;
    R(10) = 4;
    R(8) = 0x00800000u;
    R(15) = f;
    w32(a, f + 40, R(5));
    R(3) = 0x0C29B864u;
    R(0) = R(3);
    w32(a, f + 8, R(3));
    R(0) = U8(R(0) + R(1));
    R(4) &= R(0);
    R(0) = 0x138C;
    R(3) = 0x15A8 + R(14);
    R(9) = u32(a, R(14) + R(0));
    R(0) = R(4);
    w32(a, f + 4, R(3));
    R(12) = 0x0C2D0190u;
    R(11) = 0;                                         /* delay slot of the bf/s below */
    w32(a, R(12), R(4) == 2 ? 0u : 1u);
    w32(a, R(12) + 28, R(4) == 7 ? 0u : 1u);
    w32(a, R(12) + 24, R(4) == 13 ? 0u : 1u);
    R(0) = R(4);
    R(1) = u32(a, R(12) + 28);
    R(13) = 28;
    R(3) = u32(a, R(12));
    R(1) |= R(3);
    w32(a, R(12) + 28, R(1));
    w32(a, f, R(13));

    /* 28 boundary points -> angles in the ring at +0x15A8. */
    do {
        R(0) = 8;
        F(4) = vf3_aim_fbits(u32(a, R(9)));
        F(3) = vf3_aim_fbits(u32(a, R(9) + R(0)));
        R(0) = 44;
        R(9) += 12;
        w32(a, f + R(0), vf3_aim_ubits(F(3)));
        ANGLE(0x8C0C681Cu);
        R(2) = u32(a, f + 4);
        F(4) = F(0);
        w32(a, R(2), vf3_aim_ubits(F(4)));
        R(3) = u32(a, f + 4) + 4;
        w32(a, f + 4, R(3));
        R(2) = u32(a, f) - 1;
        w32(a, f, R(2));
    } while (R(2) != 0);

    R(0) = 72;
    R(3) = 0x200;
    R(4) = u32(a, R(14) + R(0));
    TST(R(4), R(3));
    if (a->sr & 1u) goto ring_done;
    R(2) = 0x20000000u;
    TST(R(2), R(4));
    if (!(a->sr & 1u)) goto ring_done;
    R(0) = 0x12E0;
    R(3) = u32(a, f + 40);
    R(5) = 0x15A8;
    F(5) = vf3_aim_fbits(u32(a, R(3) + R(0)));
    R(0) = 0x1A20;
    R(5) += R(14);
    R(4) = S8(R(14) + R(0));
    R(0) = 0x0C110994u;
    R(6) = R(4) & 0xFFu;
    R(4) = R(13);
    R(6) <<= 2;
    R(6) = u32(a, R(0) + R(6));
    do {
        R(7) = R(13);
        R(3) = SIGN;
        R(7) -= R(4);
        R(7) = 0u - R(7);
        R(3) = shld(R(3), R(7));
        TST(R(6), R(3));
        if (!(a->sr & 1u)) {
            F(4) = vf3_aim_fbits(u32(a, R(5)));
            FADD(4, 5);
            w32(a, R(5), vf3_aim_ubits(F(4)));
        }
        R(4) -= 1;
        R(5) += 4;
    } while (R(4) != 0);

ring_done:
    R(4) = 0x15A8 + R(14);
    R(0) = 76;
    F(3) = 0.0f;
    F(15) = vf3_aim_fbits(u32(a, R(4) + R(0)));
    R(4) += 104;
    F(14) = vf3_aim_fbits(u32(a, R(4)));
    FMOV(12, 15);
    FSUB(12, 14);
    if (GT(12, 3)) { F(3) = 0.0f; FMOV(4, 15); } else { F(3) = 0.0f; FMOV(4, 14); }
    if (GT(12, 3)) FMOV(5, 14); else FMOV(5, 15);
    R(0) = 0x1594;
    w32(a, R(14) + R(0), vf3_aim_ubits(F(4)));
    R(0) += 4;
    w32(a, R(14) + R(0), vf3_aim_ubits(F(5)));
    R(4) = u32(a, R(14));
    R(3) = 0x20000000u;
    TST(R(3), R(4));
    R(13) = R(11);
    w32(a, R(12) + 16, (R(4) & R(3)) ? 1u : 0u);

    R(0) = 99;
    R(4) = U8(R(14) + R(0));
    R(0) = 0x138C;
    R(11) = u32(a, R(14) + R(0));
    R(0) = 72;
    R(9) = u32(a, R(14) + R(0));
    R(4) -= 1;
    R(0) = 0x1A04;
    R(3) = u32(a, R(14) + R(0));
    w32(a, f + 4, R(3));
    R(0) = 0x1A20;
    R(2) = U8(R(14) + R(0));
    w32(a, f, R(2));
    w32(a, R(12) + 12, R(4));
    R(3) = u32(a, f + 8);
    R(2) = 0x00C03000u;
    R(1) = u32(a, R(3));
    TST(R(2), R(1));
    if (!(a->sr & 1u)) goto check_1890;
    R(3) = u32(a, f + 8);
    R(2) = 0x00038000u;
    R(1) = u32(a, R(3) + 4);
    TST(R(2), R(1));
    if (a->sr & 1u) goto have_state;
check_1890:
    R(0) = 0x1890;
    R(4) = u32(a, R(14) + R(0));
    TST(R(10), R(4));
    if (!(a->sr & 1u)) goto have_state;
    goto exit_;

have_state:
    R(3) = 0x100;
    TST(R(9), R(3));
    if (!(a->sr & 1u)) goto exit_;
    R(0) = 60;
    R(3) = 0x424;
    R(2) = u16(a, R(14) + R(0));
    SET_T(R(2) == R(3));
    if (R(2) == R(3)) goto exit_;
    R(0) = 76;
    R(3) = 0x100;
    R(2) = u32(a, R(14) + R(0));
    TST(R(3), R(2));
    R(4) = u32(a, R(12) + 16);                          /* delay slot of the bf/s below */
    if (!(a->sr & 1u)) goto l698a;
    R(5) = 0x0003B200u;
    TST(R(9), R(5));
    if (a->sr & 1u) goto l6aec;
    R(5) = 0x3200;
    TST(R(9), R(5));
    if (a->sr & 1u) goto l697a;
    R(3) = 0x200;
    TST(R(9), R(3));
    if (!(a->sr & 1u)) goto l6978;
    R(5) = 0x00028000u;
    TST(R(9), R(5));
    if (!(a->sr & 1u)) goto l697a;
l6978:
    R(13) = 32;
l697a:
    R(3) = R(9);
    TST(R(8), R(3));
    if (a->sr & 1u) goto l698a;
    R(2) = u32(a, R(12) + 12);
    TST(R(2), R(2));
    if (a->sr & 1u) goto l698a;
    goto l6aec;
l698a:
    TST(R(4), R(4));
    R(1) = 1;
    R(13) |= R(1);                                     /* delay slot of the bt/s */
    if (a->sr & 1u) goto l69b8;
    R(3) = 32;
    R(13) |= R(3);
    goto exit_;

l69b8:
    R(6) = 0x185C;
    R(6) += R(14);
    R(4) = u32(a, R(6) + R(0));
    R(0) = 104;
    R(5) = u32(a, R(6) + R(0));
    R(7) = R(4);
    R(6) = u32(a, R(6) + 8);
    R(7) |= R(5);
    R(7) |= R(6);
    TST(R(10), R(7));
    if (a->sr & 1u) goto l69e0;
    R(4) &= R(5);
    TST(R(10), R(4));
    if (!(a->sr & 1u)) goto l69d8;
    R(3) = 64;
    R(13) |= R(3);
l69d8:
    TST(R(10), R(6));
    if (!(a->sr & 1u)) goto l69e0;
    R(2) = 0x80;
    R(13) |= R(2);
l69e0:
    R(12) = 0xFFFFE000u;
    R(3) = 32;
    R(0) = 0x15DC;
    TST(R(13), R(3));
    R(11) = 0x2000;
    F(13) = vf3_aim_fbits(u32(a, R(14) + R(0)));       /* delay slot of the bf/s below */
    if (!(a->sr & 1u)) goto l6a7a;
    R(0) = 0x22C0;
    F(4) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) += 8;
    F(3) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) = 32;
    w32(a, f + R(0), vf3_aim_ubits(F(3)));
    ANGLE(0x8C0C6A02u);
    R(0) = 0x8C0C6AD8u;                                /* mova: 0.25f */
    R(3) = 0x0C069624u;
    F(5) = vf3_aim_fbits(0x3E800000u);
    FMOV(3, 0);
    FMOV(4, 13);
    FSUB(4, 3);
    CALL_ATAN(0x8C0C6A10u);
    R(2) = 0x00100000u;
    R(0) = (uint32_t)(int32_t)(int16_t)R(0);
    TST(R(9), R(2));
    R(4) = (uint32_t)(int32_t)(int16_t)R(0);
    if (!(a->sr & 1u)) R(4) = 0u - R(4);
    R(0) = 0x22BE;
    w16(a, R(14) + R(0), (uint16_t)R(4));
    R(0) += 14;
    F(4) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) += 8;
    F(3) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) = 24;
    w32(a, f + R(0), vf3_aim_ubits(F(3)));
    ANGLE(0x8C0C6A34u);
    R(0) = 12;
    w32(a, f + R(0), vf3_aim_ubits(F(0)));
    R(0) = 0x22D8;
    F(4) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) += 8;
    F(3) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) = 28;
    w32(a, f + R(0), vf3_aim_ubits(F(3)));
    ANGLE(0x8C0C6A4Cu);
    R(0) = 0x8C0C6AE4u;                                /* mova: 0.4f */
    R(3) = 0x0C069624u;
    F(5) = vf3_aim_fbits(0x3ECCCCCCu);
    R(0) = 12;
    F(3) = vf3_aim_fbits(u32(a, f + R(0)));
    FMOV(4, 0);
    FSUB(4, 3);
    CALL_ATAN(0x8C0C6A5Cu);
    R(2) = 0x00100000u;
    R(0) = (uint32_t)(int32_t)(int16_t)R(0);
    TST(R(9), R(2));
    R(4) = (uint32_t)(int32_t)(int16_t)R(0);
    if (!(a->sr & 1u)) R(4) = 0u - R(4);
    if ((int32_t)R(4) > (int32_t)R(11)) R(4) = R(11);
    else if ((int32_t)R(4) < (int32_t)R(12)) R(4) = R(12);
    R(0) = 0x22BC;
    w16(a, R(14) + R(0), (uint16_t)R(4));
l6a7a:
    R(4) = 0xA0;
    TST(R(13), R(4));
    if (!(a->sr & 1u)) goto l6e06;
    R(4) = 0x15A8;
    R(0) = 12;
    R(3) = 0x0C069624u;
    R(4) += R(14);
    F(4) = vf3_aim_fbits(u32(a, R(4) + R(0)));
    R(0) = 32;
    F(6) = vf3_aim_fbits(u32(a, R(4) + R(0)));
    R(0) = 0x8C0C6AE8u;                                /* mova: 0.5f */
    F(5) = vf3_aim_fbits(0x3F000000u);
    FSUB(4, 6);
    CALL_ATAN(0x8C0C6A9Au);
    R(2) = 0x00100000u;
    R(0) = (uint32_t)(int32_t)(int16_t)R(0);
    TST(R(2), R(9));
    R(4) = (uint32_t)(int32_t)(int16_t)R(0);
    if (!(a->sr & 1u)) R(4) = 0u - R(4);
    if ((int32_t)R(4) > (int32_t)R(11)) R(4) = R(11);
    else if ((int32_t)R(4) < (int32_t)R(12)) R(4) = R(12);
    R(0) = 0x22E4;
    w16(a, R(14) + R(0), (uint16_t)R(4));
    goto l6e06;

l6aec:
    TST(R(4), R(4));
    if (!(a->sr & 1u)) goto exit_;
    R(2) = 32;
    TST(R(2), R(9));
    if (a->sr & 1u) goto l6b60;
    R(4) = 0x15A8;
    R(0) = 28;
    R(4) += R(14);
    F(15) = vf3_aim_fbits(u32(a, R(4) + R(0)));
    R(0) = 48;
    F(14) = vf3_aim_fbits(u32(a, R(4) + R(0)));
    R(4) = R(11);
    R(0) = 0x12C8;
    R(4) += 88;
    F(4) = vf3_aim_fbits(u32(a, R(4)));
    F(5) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    FSUB(4, 5);
    SET_T(GT(15, 4));
    R(4) = 8;                                          /* delay slot of the bf/s below */
    if (!GT(15, 4)) goto l6b20;
    R(0) = 0x1878;
    R(5) = u32(a, R(14) + R(0));
    TST(R(10), R(5));
    if (a->sr & 1u) goto l6b22;
l6b20:
    R(13) |= R(4);
l6b22:
    R(5) = 0x94;
    R(0) = 0x12DC;
    R(5) += R(11);
    F(5) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    F(4) = vf3_aim_fbits(u32(a, R(5)));
    FSUB(4, 5);
    SET_T(GT(14, 4));
    if (!GT(14, 4)) goto l6b3a;
    R(0) = 0x188C;
    R(5) = u32(a, R(14) + R(0));
    TST(R(10), R(5));
    if (a->sr & 1u) goto l6b3e;
l6b3a:
    R(3) = 16;
    R(13) |= R(3);
l6b3e:
    R(5) = 24;
    R(5) &= R(13);
    R(0) = R(5);
    if (R(0) != 24) goto l6b52;
    R(0) = 0x8C0C6C00u;                                /* mova: 0.25f */
    FMOV(5, 15);
    F(4) = vf3_aim_fbits(0x3E800000u);
    FSUB(5, 14);                                       /* delay slot of the bra */
    goto l6dac;
l6b52:
    TST(R(13), R(4));
    FMOV(13, 15);                                      /* delay slot of the bt/s */
    if (a->sr & 1u) goto l6d84;
    goto l6e06;

l6b60:
    R(4) = 0xE8;
    R(0) = 0x8C0C6C04u;                                /* mova: 0.05f */
    F(13) = vf3_aim_fbits(0x3D4CCCCCu);
    R(0) = 20;
    R(4) += R(11);
    F(5) = vf3_aim_fbits(u32(a, R(4)));
    R(4) = 0x13C;
    R(4) += R(11);
    F(3) = vf3_aim_fbits(u32(a, R(4)));
    w32(a, f + R(0), vf3_aim_ubits(F(3)));
    R(0) = 0x8C0C6C08u;                                /* mova: 0.1f */
    FMOV(6, 5);
    FSUB(6, 3);
    F(4) = vf3_aim_fbits(0x3DCCCCCCu);
    R(0) = 16;
    F(6) = vf3_aim_fbits(vf3_aim_ubits(F(6)) & 0x7FFFFFFFu);
    FSUB(6, 4);
    w32(a, f + R(0), vf3_aim_ubits(F(6)));
    R(0) = 76;
    R(5) = 0x12AC;
    R(4) = 0xF4;
    R(5) += R(14);
    R(3) = 0x100;
    F(6) = vf3_aim_fbits(u32(a, R(5) + R(0)));
    R(5) += 80;
    R(4) += R(11);
    F(7) = vf3_aim_fbits(u32(a, R(5)));
    F(4) = vf3_aim_fbits(u32(a, R(4)));
    FSUB(5, 6);
    FSUB(4, 7);
    FSUB(5, 13);
    FSUB(4, 13);
    SET_T(GT(15, 5));
    R(13) |= R(3);                                     /* delay slot of the bf/s below */
    if (!GT(15, 5)) goto l6bae;
    SET_T(GT(15, 4));
    if (!GT(15, 4)) goto l6bae;
    R(3) = 0xFFFFFEFFu;
    R(13) &= R(3);
l6bae:
    R(4) = 0xE4;
    R(2) = 0x0C06911Cu;
    R(4) += R(11);
    F(4) = vf3_aim_fbits(u32(a, R(4)));
    R(4) = 0xEC;
    R(4) += R(11);
    F(5) = vf3_aim_fbits(u32(a, R(4)));
    R(4) = R(15);
    R(4) += 52;
    CALL_CLEAR(0x8C0C6BC2u);
    R(9) = 0xFFFFF000u;
    R(4) = R(0);
    TST(R(10), R(4));
    if (a->sr & 1u) goto l6c6c;
    R(3) = u32(a, f + 4);
    TST(R(8), R(3));
    if (a->sr & 1u) goto l6c2c;
    R(5) = 0x0C11096Au;
    for (;;) {
        R(3) = u32(a, f);
        R(4) = S8(R(5));
        R(5) += 1;
        SET_T(R(4) == R(3));
        if (R(4) == R(3)) goto l6c14;
        TST(R(4), R(4));
        if (a->sr & 1u) goto l6c2c;
    }
l6c14:
    R(1) = u32(a, R(12) + 12);
    SET_T((int32_t)R(1) >= 0);
    if ((int32_t)R(1) < 0) goto l6c2c;
    R(0) = 16;
    F(3) = 0.0f;
    F(2) = vf3_aim_fbits(u32(a, f + R(0)));
    R(3) = 0x400;
    SET_T(GT(3, 2));
    R(13) |= R(3);                                     /* delay slot of the bf/s below */
    if (!GT(3, 2)) goto l6c2c;
    R(3) = 32;
    R(13) |= R(3);
l6c2c:
    R(0) = 0x22EC;
    R(2) = 2;
    R(13) |= R(2);
    F(4) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) += 8;
    F(3) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) = 48;
    w32(a, f + R(0), vf3_aim_ubits(F(3)));
    ANGLE(0x8C0C6C44u);
    R(0) = 0x15F4;
    R(3) = 0x0C069624u;
    F(6) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) = 0x8C0C6CE8u;                                /* mova: 0.2f */
    F(5) = vf3_aim_fbits(0x3E4CCCCCu);
    FMOV(4, 0);
    FSUB(4, 6);
    CALL_ATAN(0x8C0C6C54u);
    R(2) = 0x1800;
    R(0) = (uint32_t)(int32_t)(int16_t)R(0);
    R(4) = (uint32_t)(int32_t)(int16_t)R(0);
    if ((int32_t)R(4) > (int32_t)R(2)) R(4) = R(2);
    else if ((int32_t)R(4) < (int32_t)R(9)) R(4) = R(9);
    R(0) = 0x22E8;
    w16(a, R(14) + R(0), (uint16_t)R(4));
l6c6c:
    R(5) = 0x12AC;
    R(0) = 104;
    R(4) = 0x148;
    R(5) += R(14);
    R(3) = 0x200;
    F(5) = vf3_aim_fbits(u32(a, R(5) + R(0)));
    R(0) = 20;
    R(4) += R(11);
    FMOV(3, 5);
    R(5) += 108;
    F(5) = vf3_aim_fbits(u32(a, f + R(0)));
    F(4) = vf3_aim_fbits(u32(a, R(4)));
    FSUB(5, 3);
    F(6) = vf3_aim_fbits(u32(a, R(5)));
    FSUB(4, 6);
    FSUB(5, 13);
    FSUB(4, 13);
    SET_T(GT(14, 5));
    R(13) |= R(3);                                     /* delay slot of the bf/s below */
    if (!GT(14, 5)) goto l6c9c;
    SET_T(GT(14, 4));
    if (!GT(14, 4)) goto l6c9c;
    R(3) = 0xFFFFFDFFu;
    R(13) &= R(3);
l6c9c:
    R(4) = 0x138;
    R(2) = 0x0C06911Cu;
    R(4) += R(11);
    F(4) = vf3_aim_fbits(u32(a, R(4)));
    R(4) = 0x140;
    R(4) += R(11);
    F(5) = vf3_aim_fbits(u32(a, R(4)));
    R(4) = R(15);
    R(4) += 52;
    CALL_CLEAR(0x8C0C6CB0u);
    R(4) = R(0);
    TST(R(10), R(4));
    if (a->sr & 1u) goto l6d4e;
    R(3) = u32(a, f + 4);
    TST(R(8), R(3));
    if (a->sr & 1u) goto l6d10;
    R(5) = 0x0C110976u;
    for (;;) {
        R(3) = u32(a, f);
        R(4) = S8(R(5));
        R(5) += 1;
        SET_T(R(4) == R(3));
        if (R(4) == R(3)) goto l6cf8;
        TST(R(4), R(4));
        if (a->sr & 1u) goto l6d10;
    }
l6cf8:
    R(1) = u32(a, R(12) + 12);
    SET_T((int32_t)R(1) >= 0);
    if ((int32_t)R(1) < 0) goto l6d10;
    R(0) = 16;
    F(3) = 0.0f;
    F(2) = vf3_aim_fbits(u32(a, f + R(0)));
    R(3) = 0x800;
    SET_T(GT(3, 2));
    R(13) |= R(3);                                     /* delay slot of the bf/s below */
    if (!GT(3, 2)) goto l6d10;
    R(3) = 32;
    R(13) |= R(3);
l6d10:
    R(0) = 0x22F8;
    R(13) |= R(10);
    F(4) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) += 8;
    F(3) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) = 36;
    w32(a, f + R(0), vf3_aim_ubits(F(3)));
    ANGLE(0x8C0C6D26u);
    R(0) = 0x1610;
    R(3) = 0x0C069624u;
    F(6) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) = 0x8C0C6DE8u;                                /* mova: 0.2f */
    F(5) = vf3_aim_fbits(0x3E4CCCCCu);
    FMOV(4, 0);
    FSUB(4, 6);
    CALL_ATAN(0x8C0C6D36u);
    R(2) = 0x1800;
    R(0) = (uint32_t)(int32_t)(int16_t)R(0);
    R(4) = (uint32_t)(int32_t)(int16_t)R(0);
    if ((int32_t)R(4) > (int32_t)R(2)) R(4) = R(2);
    else if ((int32_t)R(4) < (int32_t)R(9)) R(4) = R(9);
    R(0) = 0x22EA;
    w16(a, R(14) + R(0), (uint16_t)R(4));
l6d4e:
    R(4) = 6;
    R(4) &= R(13);
    R(0) = R(4);
    if (R(0) != 6) goto l6dfc;
    R(3) = 0x400;
    TST(R(13), R(3));
    if (!(a->sr & 1u)) goto l6d84;
    R(1) = 0x800;
    TST(R(13), R(1));
    if (!(a->sr & 1u)) goto l6d7a;
    R(3) = 32;
    TST(R(13), R(3));
    if (a->sr & 1u) goto l6d88;
    R(4) = 0x300;
    R(5) = R(4);
    R(5) &= R(13);
    SET_T(R(4) == R(5));
    if (R(4) == R(5)) goto l6d88;
    R(3) = 0x100;
    TST(R(13), R(3));
    if (a->sr & 1u) goto l6d7e;
l6d7a:
    FMOV(13, 15);
    goto l6e06;
l6d7e:
    R(2) = 0x200;
    TST(R(13), R(2));
    if (a->sr & 1u) goto l6d88;
l6d84:
    FMOV(13, 14);
    goto l6e06;
l6d88:
    R(0) = 0x1A04;
    R(5) = u32(a, R(14));
    R(4) = u32(a, R(14) + R(0));
    R(0) = 0x8C0C6DF0u;                                /* mova: 0.15f */
    TST(R(8), R(5));
    F(4) = vf3_aim_fbits(0x3E199999u);                 /* delay slot of the bt/s */
    if (a->sr & 1u) goto l6da2;
    TST(R(8), R(4));
    R(0) = 0x8C0C6DF4u;                                /* mova: 0.5f */
    F(4) = vf3_aim_fbits(0x3F000000u);                 /* delay slot of the bf/s */
    if (!(a->sr & 1u)) goto l6daa;
    R(0) = 0x8C0C6DF8u;                                /* mova: 0.6f */
    F(4) = vf3_aim_fbits(0x3F199999u);
l6da2:
    R(0) = 97;
    R(0) = U8(R(14) + R(0));
    SET_T(R(0) == 1);
l6daa:
    FMOV(5, 12);
l6dac:
    F(3) = 0.0f;
    SET_T(GT(5, 3));
    if (GT(5, 3)) { F(3) = 0.0f; FMOV(6, 15); } else { F(3) = 0.0f; FMOV(6, 14); }
    SET_T(GT(5, 3));
    if (GT(5, 3)) FMOV(5, 14); else FMOV(5, 15);
    FSUB(5, 6);
    FMOV(0, 4);
    FMAC(6, 5);
    FMOV(13, 6);
    goto l6e06;

l6dfc:
    R(2) = 2;
    TST(R(13), R(2));
    if (a->sr & 1u) FMOV(13, 14); else FMOV(13, 15);   /* bf/s: fr15 when the bit is set */

l6e06:
    R(0) = 20;
    FMOV(4, 13);
    F(3) = vf3_aim_fbits(u32(a, R(14) + R(0)));
    R(0) = 72;
    R(4) = u32(a, R(14) + R(0));
    R(0) = 76;
    FSUB(4, 3);
    R(5) = u32(a, R(14) + R(0));
    R(3) = R(4);
    TST(R(10), R(3));
    R(0) = 0x8C0C6EF8u;                                /* mova: 0.1f */
    F(5) = vf3_aim_fbits(0x3DCCCCCCu);                 /* delay slot of the bf/s below */
    if (!(a->sr & 1u)) goto l6e32;
    R(2) = 0x00040000u;
    TST(R(2), R(5));
    if (!(a->sr & 1u)) goto l6e32;
    TST(R(8), R(4));
    R(0) = 0x8C0C6F00u;                                /* mova: 0.05f */
    F(5) = vf3_aim_fbits(0x3D4CCCCCu);                 /* delay slot of the bf/s below */
    if (!(a->sr & 1u)) goto l6e32;
    R(0) = 0x8C0C6F04u;                                /* mova: 0.02f */
    F(5) = vf3_aim_fbits(0x3CA3D70Au);
l6e32:
    SET_T(GT(5, 4));
    FMOV(6, 5);
    F(6) = vf3_aim_fbits(vf3_aim_ubits(F(6)) ^ SIGN);  /* delay slot of the bt/s */
    if (GT(5, 4)) {
        FMOV(4, 5);
    } else {
        SET_T(GT(4, 6));
        if (GT(4, 6)) FMOV(4, 6);
    }
    R(0) = 0x13A8;
    TST(R(13), R(13));
    F(5) = 0.0f;
    w32(a, R(14) + R(0), vf3_aim_ubits(F(5)));
    R(0) += 4;
    w32(a, R(14) + R(0), vf3_aim_ubits(F(4)));
    R(0) += 4;
    w32(a, R(14) + R(0), vf3_aim_ubits(F(5)));         /* delay slot of the bf/s below */
    if (R(13) != 0) goto exit_;
    R(0) = 0x13AC;
    w32(a, R(14) + R(0), vf3_aim_ubits(F(5)));

exit_:
    R(15) = f + 64;
    R(0) = 0x1FDD;
    vf3_aim_set_u8(a, R(14) + R(0), (uint8_t)R(13));
    F(12) = vf3_aim_fbits(saved_fr[3]);
    F(13) = vf3_aim_fbits(saved_fr[2]);
    F(14) = vf3_aim_fbits(saved_fr[1]);
    F(15) = vf3_aim_fbits(saved_fr[0]);
    R(14) = saved_r[0]; R(13) = saved_r[1]; R(12) = saved_r[2]; R(11) = saved_r[3];
    R(10) = saved_r[4]; R(9) = saved_r[5]; R(8) = saved_r[6];
    R(15) = sp0;
    a->pr = pr0;
}