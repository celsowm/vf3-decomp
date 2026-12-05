/* Display-list node handler for selector -2 (0x8C049080).
 * Strip helpers are separate guest calls supplied by the caller. */
#include "display_node_m2.h"
#include "aim_math.h"
#include <math.h>

#define R(n) (a->r[(n)])
#define SET_T(v) (a->sr = (a->sr & ~1u) | ((v) ? 1u : 0u))

static void push(vf3_native_aim *a, uint32_t x) { R(15) -= 4; vf3_aim_set_u32(a, R(15), x); }
static uint32_t pop(vf3_native_aim *a) { uint32_t x = vf3_aim_u32(a, R(15)); R(15) += 4; return x; }
static float rounded(vf3_native_aim *a, double exact)
{
    float result = (float)exact;
    if ((a->fpscr & 3u) == 1u && fabs((double)result) > fabs(exact)) {
        uint32_t bits = vf3_aim_ubits(result);
        result = vf3_aim_fbits((bits & 0x80000000u) | ((bits & 0x7fffffffu) - 1u));
    }
    return vf3_aim_flush(a, result);
}
static uint32_t trunc32(float f)
{
    double x = f;
    if (isnan(x) || x < -2147483648.0) return 0x80000000u;
    if (x >= 2147483648.0) return 0x7fffffffu;
    return (uint32_t)(int32_t)x;
}

int vf3_native_display_node_m2(vf3_native_aim *a)
{
    if (!a || !a->call || (a->fpscr & 0x00100000u)) return 0;
    const uint32_t sp = R(15);
    R(0) = 0x437F0000u; a->fpul = R(0); a->fr[7] = vf3_aim_fbits(R(0));
    for (int i = 0; i < 4; ++i) a->fr[i] = rounded(a, (double)a->fr[i] * a->fr[7]);
    R(4) -= 20;
    for (int i = 4; i <= 6; ++i) {
        a->fr[i] = vf3_aim_fbits(vf3_aim_u32(a, R(4))); R(4) += 4;
    }
    R(4) += 8;
    R(0) = trunc32(a->fr[0]); R(1) = trunc32(a->fr[1]);
    R(2) = trunc32(a->fr[2]); R(8) = trunc32(a->fr[3]); a->fpul = R(8);
    a->fr[0] = rounded(a, 1.0 / (double)a->fr[6]);
    R(0) <<= 8; R(1) |= R(0); R(1) <<= 16; R(2) <<= 8;
    R(8) |= R(2); R(8) |= R(1);
    push(a, vf3_aim_ubits(a->fr[15]));
    push(a, vf3_aim_ubits(a->fr[10]));
    push(a, vf3_aim_ubits(a->fr[9]));
    a->fr[12] = rounded(a, (double)a->fr[12] * a->fr[6]);
    push(a, vf3_aim_ubits(a->fr[8]));
    a->fr[13] = rounded(a, (double)a->fr[13] * a->fr[6]);
    push(a, R(13));
    R(0) = 0x0C049110u;
    a->fr[14] = rounded(a, (double)a->fr[14] * a->fr[6]);
    push(a, a->pr);
    vf3_aim_set_u32(a, R(0), vf3_aim_ubits(a->fr[0]));
    a->fr[5] = rounded(a, (double)a->fr[5] * a->fr[7]);
    a->fr[4] = rounded(a, (double)a->fr[4] * a->fr[7]);
    R(0) = trunc32(a->fr[5]); a->fpul = trunc32(a->fr[4]);
    R(0) <<= 24; R(13) = a->fpul | R(0);
    R(0) = vf3_aim_u32(a, R(4)); R(4) += 4;
    for (;;) {
        int positive = (int32_t)R(0) > 0;
        R(9) = vf3_aim_u32(a, sp + 36u);
        SET_T((int32_t)R(0) >= 0);
        if (!positive) break;
        R(1) = R(0);
        uint32_t first = vf3_aim_u32(a, R(9)); R(9) += 4;
        a->fpul = first;
        uint32_t second = vf3_aim_u32(a, R(9)); R(9) += 4;
        second = (second & ~(3u << 27)) | ((R(1) & 3u) << 27);
        R(2) = second; R(3) = ~(3u << 27);
        a->fr[0] = vf3_aim_fbits(first); a->fr[1] = vf3_aim_fbits(second); a->fpul = second;
        uint32_t third = vf3_aim_u32(a, R(9)); R(9) += 4;
        uint32_t fourth = vf3_aim_u32(a, R(9)); R(9) += 4;
        a->fr[2] = vf3_aim_fbits(third); a->fr[3] = vf3_aim_fbits(fourth);
        vf3_aim_store32(a, R(6), first); vf3_aim_store32(a, R(6) + 4, second);
        vf3_aim_store32(a, R(6) + 8, third); vf3_aim_store32(a, R(6) + 12, fourth);
        R(5) += 32; vf3_aim_pref(a, R(6)); R(6) += 32;
        unsigned beyond = R(12) & 1u;
        SET_T(R(12) >> 31); R(12) &= ~1u; R(0) = R(1);
        uint32_t target, ret;
        if (!beyond) {
            SET_T(!(R(0) & 8u));
            if (R(0) & 8u) { target = 0x8C049300u; ret = 0x8C04915Au; }
            else { target = 0x8C0491A0u; ret = 0x8C049162u; }
        } else {
            R(1) = 0; R(12) += !(R(0) & 64u); SET_T(!(R(0) & 8u));
            if (R(0) & 16u) { target = 0x8C049460u; ret = 0x8C049178u; }
            else if (R(0) & 8u) { target = 0x8C049840u; ret = 0x8C049182u; }
            else return 0;
        }
        a->pr = ret;
        if (!a->call(a, target, ret)) return 0;
        R(0) = vf3_aim_u32(a, R(4)); R(4) += 4;
    }
    R(8) = R(0); R(0) = R(11);
    vf3_aim_set_u32(a, R(10) + R(0), R(5));
    R(0) = 0x0C049110u;
    a->pr = pop(a);
    a->fr[0] = vf3_aim_fbits(vf3_aim_u32(a, R(0)));
    R(13) = pop(a);
    a->fr[12] = rounded(a, (double)a->fr[12] * a->fr[0]);
    a->fr[8] = vf3_aim_fbits(pop(a));
    a->fr[13] = rounded(a, (double)a->fr[13] * a->fr[0]);
    a->fr[9] = vf3_aim_fbits(pop(a));
    a->fr[14] = rounded(a, (double)a->fr[14] * a->fr[0]);
    a->fr[10] = vf3_aim_fbits(pop(a));
    a->fr[15] = vf3_aim_fbits(pop(a));
    return 1;
}
