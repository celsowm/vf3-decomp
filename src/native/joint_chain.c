/* joint_chain.c - native 0x8C091C20, pose a five-link joint chain.
 *
 * The XMTRX is a->xm; push/pop save it (vf3_aim_push/pop), the round-end reload
 * restores the pushed value, and 0x8C03C610 negates XMTRX[8..11].  The
 * part-drawing trampoline runs with stub callbacks (the fixture's slot node is
 * null, so it leaves early). */
#include "joint_chain.h"
#include "matrix_io.h"
#include "trampoline_a7662.h"
#include "aim_math.h"
#include <stdint.h>
#include <string.h>

#define R(n) (a->r[(n)])
#define F(n) (a->fr[(n)])
#define SIGN 0x80000000u

#define SET_T(c) (a->sr = (a->sr & ~1u) | ((c) ? 1u : 0u))

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }
static void w32(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u32(a, p, v); }
static uint32_t u16(vf3_native_aim *a, uint32_t p) { return vf3_aim_h16(a, p); }
static void w16(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u16(a, p, (uint16_t)v); }
static uint32_t s16(vf3_native_aim *a, uint32_t p) { return (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, p); }

enum { SAVED = 76, ANGLES = 104, PARTS = 0x00A4, ROUNDS = 5, ENTRY_BYTES = 10 };

#define LOCAL(off) (f + (uint32_t)(off))

static int stub_cb(vf3_native_aim *a) { (void)a; return 1; }
#define CALL(fn, ret) do { a->pr = (ret); fn(a); R(15) = f; } while (0)
#define TRAM(ret) do { a->pr = (ret); vf3_native_trampoline_a7662(a, stub_cb, stub_cb, stub_cb, stub_cb, stub_cb, stub_cb); R(15) = f; } while (0)

int vf3_native_joint_chain(vf3_native_aim *a)
{
    const uint32_t rm = (a->fpscr >> 20) & 3u;
    if (rm >= 2u || (a->fpscr & 0x00180000u)) return 0;
    const uint32_t sp0 = R(15), pr0 = a->pr, f = sp0 - SAVED;
    const uint32_t saved_r[7] = { R(14), R(13), R(12), R(11), R(10), R(9), R(8) };
    const uint32_t saved_f[3] = { vf3_aim_ubits(F(15)), vf3_aim_ubits(F(14)), vf3_aim_ubits(F(13)) };

    for (int i = 0; i < 7; ++i) w32(a, sp0 - 4u * (uint32_t)(i + 1), saved_r[i]);
    for (int i = 0; i < 3; ++i) w32(a, sp0 - 32u - 4u * (uint32_t)i, saved_f[i]);
    w32(a, sp0 - 44, pr0);
    R(15) = f;
    R(13) = R(5) + ANGLES;
    R(11) = R(7);
    w32(a, LOCAL(20), R(6));

    R(0) = PARTS;
    R(12) = u32(a, R(0) + R(5));
    R(0) += 4;
    R(4) = u32(a, R(0) + R(5));
    R(3) = s16(a, R(12));
    R(9) = R(4) + 60;
    w16(a, LOCAL(0), (uint16_t)R(3));
    R(10) = R(4);
    R(4) = u32(a, LOCAL(20));
    CALL(vf3_native_matrix_load, 0x8C091C58u);
    R(4) = 0;
    a->pr = 0x8C091C5Eu; vf3_aim_push(a, R(4)); R(15) = f;
    SET_T(R(11) == 0);
    if (R(11) == 0) {
        F(8) = vf3_aim_fbits(vf3_aim_ubits(F(8)) ^ SIGN);
        F(9) = vf3_aim_fbits(vf3_aim_ubits(F(9)) ^ SIGN);
        F(10) = vf3_aim_fbits(vf3_aim_ubits(F(10)) ^ SIGN);
        F(11) = vf3_aim_fbits(vf3_aim_ubits(F(11)) ^ SIGN);
    }
    R(4) = 1;
    CALL(vf3_aim_pop, 0x8C091C6Eu);
    R(4) = u16(a, LOCAL(0));
    R(8) = 0x0C0A7662u;
    TRAM(0x8C091C76u);
    R(14) = R(12) + 2;
    R(4) = 0;
    a->pr = 0x8C091C80u; vf3_aim_push(a, R(4)); R(15) = f;
    R(2) = 0;
    w32(a, LOCAL(0), R(2));
    R(3) = 0x0C19D2E4u;
    F(15) = 0;
    w32(a, LOCAL(20), R(3));

    for (;;) {
        R(0) = s16(a, R(13));
        SET_T(R(11) == 0);
        w16(a, LOCAL(8), (uint16_t)R(0));
        R(0) = s16(a, R(13) + 2);  w16(a, LOCAL(28), (uint16_t)R(0));
        R(0) = s16(a, R(13) + 4);  w16(a, LOCAL(12), (uint16_t)R(0));
        R(0) = s16(a, R(13) + 6);  w16(a, LOCAL(4), (uint16_t)R(0));
        R(0) = s16(a, R(13) + 8);  w16(a, LOCAL(16), (uint16_t)R(0));
        F(4) = vf3_aim_fbits(u32(a, R(10))); R(10) += 4;
        F(13) = vf3_aim_fbits(u32(a, R(9))); R(9) += 4;
        F(5) = vf3_aim_fbits(u32(a, R(10))); R(10) += 4;
        F(6) = vf3_aim_fbits(u32(a, R(10))); R(10) += 4;
        F(14) = vf3_aim_fbits(u32(a, R(9))); R(9) += 4;
        if (R(11) == 0) {
            static const int slots[4] = { 8, 12, 4, 16 };
            for (int i = 0; i < 4; ++i) {
                R(0) = s16(a, LOCAL(slots[i]));
                R(0) = (uint32_t)(0 - R(0));
                w16(a, LOCAL(slots[i]), (uint16_t)R(0));
            }
            F(6) = vf3_aim_fbits(vf3_aim_ubits(F(6)) ^ SIGN);
        }
        R(3) = u32(a, LOCAL(0));
        SET_T(R(3) == 0);
        F(6) = vf3_aim_fbits(vf3_aim_ubits(F(6)) ^ SIGN);
        if (R(3) != 0) CALL(vf3_aim_translate_by, 0x8C091CD4u);

        R(0) = s16(a, R(14)); R(14) += 2;
        w16(a, LOCAL(24), (uint16_t)R(0));
        R(0) = s16(a, LOCAL(28)); R(4) = R(0);
        a->pr = 0x8C091CE0u; vf3_aim_rotate_z_angle(a, (uint16_t)R(4)); R(15) = f;
        R(0) = s16(a, LOCAL(8)); R(4) = R(0);
        a->pr = 0x8C091CE8u; vf3_aim_rotate_x_angle(a, (uint16_t)R(4)); R(15) = f;
        R(0) = s16(a, LOCAL(12)); R(4) = R(0);
        a->pr = 0x8C091CF0u; vf3_aim_rotate_y_angle(a, (uint16_t)R(4)); R(15) = f;
        R(0) = s16(a, LOCAL(24)); R(4) = R(0) & 0xFFFFu;
        TRAM(0x8C091CF8u);

        R(0) = s16(a, R(14)); R(14) += 2;
        w16(a, LOCAL(8), (uint16_t)R(0));
        F(5) = F(15); F(6) = F(15); F(4) = F(13);
        CALL(vf3_aim_translate_by, 0x8C091D06u);
        R(0) = s16(a, LOCAL(4)); R(4) = R(0);
        a->pr = 0x8C091D0Eu; vf3_aim_rotate_y_angle(a, (uint16_t)R(4)); R(15) = f;
        R(0) = s16(a, LOCAL(8)); R(4) = R(0) & 0xFFFFu;
        TRAM(0x8C091D16u);

        R(0) = s16(a, R(14)); R(14) += 2;
        w16(a, LOCAL(4), (uint16_t)R(0));
        F(5) = F(15); F(6) = F(15); F(4) = F(14);
        CALL(vf3_aim_translate_by, 0x8C091D24u);
        R(0) = s16(a, LOCAL(16)); R(4) = R(0);
        a->pr = 0x8C091D2Cu; vf3_aim_rotate_y_angle(a, (uint16_t)R(4)); R(15) = f;
        R(0) = s16(a, LOCAL(4)); R(4) = R(0) & 0xFFFFu;
        TRAM(0x8C091D34u);

        if (a->sp > 0) memcpy(a->xm, a->stk[a->sp - 1], sizeof a->xm);
        R(4) = u32(a, LOCAL(20));
        R(3) = u32(a, LOCAL(0));
        R(2) = ROUNDS;
        R(4) = u32(a, R(4) + 8);
        R(13) += ENTRY_BYTES;
        R(3) += 1;
        R(4) -= 64;
        SET_T((int32_t)R(3) >= (int32_t)R(2));
        R(4) += 64;
        w32(a, LOCAL(0), R(3));
        if (a->sr & 1u) break;
    }

    R(3) = 0x0C03C4A0u;
    a->pr = pr0;
    R(4) = 1;
    for (int i = 0; i < 7; ++i) R(14 - i) = saved_r[i];
    for (int i = 0; i < 3; ++i) F(15 - i) = vf3_aim_fbits(saved_f[i]);
    R(15) = sp0;
    a->pr = pr0;
    return 1;
}