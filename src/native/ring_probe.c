/* ring_probe.c - native 0x8C0CA6C6, the per-frame summary of the 13 ring points around a fighter.
 *
 * Transcribed from the generated body (eighth_adapters), which is the authority; the readable
 * port src/fight/ring_probe.c agrees with it on every path the test exercises.
 *
 * The record (r4) carries a float triple at +0x430/+0x438 that is run through the mirrored-z
 * terrain lookup 0x8C06911C; the triple it returns lands at f+4..f+12, and the answer word goes to
 * +0x1890.  The global byte 0x0C29B880 (low nibble) picks the mode:
 *   15         : one code per point of the 13-index list at 0x0C0EA1B0, written at +0x185C[index]:
 *                0x4000 when x*x + z*z > 64.0, else 0x4004 (x and z from the record's list at +0x138C).
 *   4 or 1     : the 7-index list at 0x0C0EA1DA, summed and scaled by 0.125 (0x3E000000).
 *   otherwise  : the 13-index list at 0x0C0EA1B0, summed and scaled by 1/14 (0x3D924924).
 * Each summed point also stores the lookup's code at +0x185C[index].
 * The triple goes to +0x224C/+0x2250/+0x2254.  The frame is f = sp - 64, the cursor at f+0.
 *
 * Scratch registers r0-r7 are not part of the contract (caller-saved); r8-r15, pr, fr12-fr15,
 * SR.T and the RAM the routine writes are. */
#include "ring_probe.h"
#include "terrain_probe.h"
#include "aim_math.h"
#include <fenv.h>
#include <math.h>
#include <stdint.h>

#define R(n) (a->r[n])
#define F(n) (a->fr[n])

#define RET_FIRST 0x0C0CA6F2u   /* return address of the first lookup */
#define RET_LOOP  0x0C0CA76Eu   /* return address of the loop's lookups */

static float rd(vf3_native_aim *a, uint32_t p) { return vf3_aim_fbits(vf3_aim_u32(a, p)); }
static void wr(vf3_native_aim *a, uint32_t p, float f) { vf3_aim_set_u32(a, p, vf3_aim_ubits(f)); }
static void set_t(vf3_native_aim *a, int c) { a->sr = (a->sr & ~1u) | (c ? 1u : 0u); }

/* FPSCR-rounded binary op, with the denormal flush of the DN bit (as terrain_probe's add). */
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

/* Fused multiply-add, rounded once: x*y + z. */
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

/* One lookup through 0x8C06911C with out = f+4; the answer word comes back in r0. */
static void lookup(vf3_native_aim *a, uint32_t f, float x, float z, uint32_t ret)
{
    F(4) = x;
    F(5) = z;
    R(4) = f + 4u;
    R(11) = 0x0C06911Cu;                    /* the call target, which the callee saves in its frame */
    R(15) = f;
    a->pr = ret;
    vf3_native_terrain_probe_flip(a);
    R(15) = f;
}

/* Mode 15: one code per listed point, from the squared length against 64.0. */
static void probe_codes(vf3_native_aim *a, uint32_t base)
{
    uint32_t cursor = 0x0C0EA1B0u;
    for (int count = 13; count != 0; --count) {
        const uint32_t idx = (uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, cursor);
        cursor += 1u;
        const uint32_t off = idx * 12u;
        const float x = rd(a, base + off);
        const float z = rd(a, base + 8u + off);
        const float sq = fmac(a, z, z, fop(a, x, x, '*'));
        set_t(a, sq > 64.0f);
        const uint32_t code = a->sr & 1u ? 0x4000u : 0x4004u;
        vf3_aim_set_u32(a, R(9) + idx * 4u, code);
    }
}

/* Modes other than 15: the summed walk over one of the two lists. */
static void sum_points(vf3_native_aim *a, uint32_t f, uint32_t base, uint32_t list, int count,
                       float scale)
{
    vf3_aim_set_u32(a, f, list);            /* the list cursor lives at f+0 */
    F(12) = scale;
    while (count != 0) {
        const uint32_t cursor = vf3_aim_u32(a, f);
        vf3_aim_set_u32(a, f, cursor + 1u);
        const uint32_t idx = (uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, cursor);
        const uint32_t off = idx * 12u;
        const float x = rd(a, base + off);
        const float z = rd(a, base + 8u + off);
        R(12) = idx;                        /* the callee saves r12 and r13 in its frame */
        R(13) = (uint32_t)count;
        lookup(a, f, x, z, RET_LOOP);
        const uint32_t word = R(0);
        count -= 1;
        F(15) = fop(a, F(15), rd(a, f + 4u), '+');
        F(13) = fop(a, F(13), rd(a, f + 8u), '+');
        F(14) = fop(a, F(14), rd(a, f + 12u), '-');
        vf3_aim_set_u32(a, R(9) + idx * 4u, word);
    }
    F(13) = fop(a, F(13), F(12), '*');
    F(15) = fop(a, F(15), F(12), '*');
    F(14) = fop(a, F(14), F(12), '*');
}

void vf3_native_ring_probe(vf3_native_aim *a)
{
    const uint32_t sp0 = R(15), pr0 = a->pr, f = sp0 - 64u;
    const uint32_t saved[7] = { R(14), R(13), R(12), R(11), R(10), R(9), R(8) };
    const float saved_fr[4] = { F(15), F(14), F(13), F(12) };

    for (int i = 0; i < 7; ++i) vf3_aim_set_u32(a, sp0 - 4u * (uint32_t)(i + 1), saved[i]);
    for (int i = 0; i < 4; ++i) vf3_aim_set_u32(a, sp0 - 32u - 4u * (uint32_t)i, vf3_aim_ubits(saved_fr[i]));
    vf3_aim_set_u32(a, sp0 - 48u, pr0);

    R(14) = R(4);
    const float ry = rd(a, R(14) + 0x438u);
    const float rx = rd(a, R(14) + 0x430u);
    lookup(a, f, rx, ry, RET_FIRST);
    vf3_aim_set_u32(a, R(14) + 0x1890u, R(0));

    F(15) = rd(a, f + 4u);
    F(13) = rd(a, f + 8u);
    F(14) = vf3_aim_fbits(vf3_aim_ubits(rd(a, f + 12u)) ^ 0x80000000u);

    const uint32_t mode = 15u & vf3_aim_u8(a, 0x0C29B880u);
    set_t(a, mode == 15u);
    const uint32_t base = vf3_aim_u32(a, R(14) + 0x138Cu);
    R(9) = R(14) + 0x185Cu;
    if (a->sr & 1u) {
        probe_codes(a, base);
    } else {
        set_t(a, mode == 4u);
        int narrow = (a->sr & 1u) != 0;
        if (!narrow) {
            set_t(a, mode == 1u);
            narrow = (a->sr & 1u) != 0;
        }
        if (narrow) sum_points(a, f, base, 0x0C0EA1DAu, 7, vf3_aim_fbits(0x3E000000u));
        else sum_points(a, f, base, 0x0C0EA1B0u, 13, vf3_aim_fbits(0x3D924924u));
    }

    /* the triple goes to the record; SR.T is 1 after the loop's exit test on every path */
    vf3_aim_set_u32(a, R(14) + 0x224Cu, vf3_aim_ubits(F(15)));
    vf3_aim_set_u32(a, R(14) + 0x2250u, vf3_aim_ubits(F(13)));
    vf3_aim_set_u32(a, R(14) + 0x2254u, vf3_aim_ubits(F(14)));

    F(12) = saved_fr[3];
    F(13) = saved_fr[2];
    F(14) = saved_fr[1];
    F(15) = saved_fr[0];
    for (int i = 0; i < 7; ++i) R(14 - i) = saved[i];
    R(15) = sp0;
    a->pr = pr0;
    set_t(a, 1);
}
