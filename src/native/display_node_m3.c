/* Display-list node handler for selector -3 (0x8C0499E0).
 * The four strip routines remain separate guest calls. */
#include "display_node_m3.h"
#include "aim_math.h"
#include <math.h>

#define R(n) (a->r[(n)])
#define SET_T(v) (a->sr = (a->sr & ~1u) | ((v) ? 1u : 0u))

static void push(vf3_native_aim *a, uint32_t value)
{
    R(15) -= 4;
    vf3_aim_set_u32(a, R(15), value);
}

static uint32_t pop(vf3_native_aim *a)
{
    uint32_t value = vf3_aim_u32(a, R(15));
    R(15) += 4;
    return value;
}

/* A product of two binary32 values is exact in binary64. SH-4 RM=1 rounds
 * toward zero, so adjust a nearest-rounded host result if it overshot. */
static float mul(vf3_native_aim *a, float x, float y)
{
    double exact = (double)x * (double)y;
    float result = (float)exact;
    if ((a->fpscr & 3u) == 1u && fabs((double)result) > fabs(exact)) {
        uint32_t bits = vf3_aim_ubits(result);
        bits = (bits & 0x80000000u) | ((bits & 0x7FFFFFFFu) - 1u);
        result = vf3_aim_fbits(bits);
    }
    return vf3_aim_flush(a, result);
}

int vf3_native_display_node_m3(vf3_native_aim *a)
{
    if (!a || !a->call || (a->fpscr & 0x00100000u)) return 0;
    const uint32_t sp = R(15);
    R(0) = 0x0C049AC0u;
    R(1) = sp;
    a->fr[0] = vf3_aim_fbits(vf3_aim_u32(a, R(0)));
    for (int i = 15; i >= 12; --i) push(a, vf3_aim_ubits(a->fr[i]));
    a->fr[12] = vf3_aim_fbits(vf3_aim_u32(a, sp));
    for (int i = 13; i <= 15; ++i)
        a->fr[i] = vf3_aim_fbits(vf3_aim_u32(a, sp + 24u + 4u * (unsigned)(i - 13)));
    for (int i = 11; i >= 8; --i) {
        push(a, vf3_aim_ubits(a->fr[i]));
        a->fr[i + 4] = mul(a, a->fr[i + 4], a->fr[0]);
    }
    push(a, a->pr);
    R(0) = vf3_aim_u32(a, sp + 36u);
    push(a, R(0));
    R(0) = vf3_aim_u32(a, R(4)); R(4) += 4;
    R(9) = vf3_aim_u32(a, R(15));

    for (;;) {
        int positive = (int32_t)R(0) > 0;
        R(9) = vf3_aim_u32(a, R(15));
        SET_T((int32_t)R(0) >= 0);
        if (!positive) break;

        R(1) = R(0);
        uint32_t first = vf3_aim_u32(a, R(9)); R(9) += 4;
        first = (first & ~2u) | ((R(0) & 64u) >> 5);
        a->fpul = first;
        uint32_t second = vf3_aim_u32(a, R(9)); R(9) += 4;
        second = (second & ~(3u << 27)) | ((R(1) & 3u) << 27);
        R(2) = second;
        R(3) = ~(3u << 27);
        a->fr[0] = vf3_aim_fbits(first);
        a->fr[1] = vf3_aim_fbits(second);
        a->fpul = second;
        uint32_t third = vf3_aim_u32(a, R(9)); R(9) += 4;
        uint32_t fourth = vf3_aim_u32(a, R(9)); R(9) += 4;
        a->fr[2] = vf3_aim_fbits(third); a->fr[3] = vf3_aim_fbits(fourth);
        vf3_aim_store32(a, R(6), first);
        vf3_aim_store32(a, R(6) + 4, second);
        vf3_aim_store32(a, R(6) + 8, third);
        vf3_aim_store32(a, R(6) + 12, fourth);
        R(5) += 32; vf3_aim_pref(a, R(6)); R(6) += 32;

        unsigned beyond = R(12) & 1u;
        SET_T(R(12) >> 31); R(12) &= ~1u;
        R(0) = R(1);
        uint32_t target, ret;
        if (!beyond) {
            SET_T(!(R(0) & 8u));
            if (R(0) & 8u) { target = 0x8C049B80u; ret = 0x8C049A90u; }
            else { target = 0x8C049AE0u; ret = 0x8C049A98u; }
        } else {
            R(1) = 0; R(12) += !(R(0) & 64u);
            SET_T(!(R(0) & 8u));
            if (R(0) & 16u) { target = 0x8C049C20u; ret = 0x8C049AACu; }
            else if (R(0) & 8u) { target = 0x8C04A000u; ret = 0x8C049AB6u; }
            else return 0; /* guest spins on this descriptor */
        }
        a->pr = ret;
        if (!a->call(a, target, ret)) return 0;
        R(0) = vf3_aim_u32(a, R(4)); R(4) += 4;
    }
    R(8) = R(0);
    R(0) = R(11);
    vf3_aim_set_u32(a, R(10) + R(0), R(5));
    R(15) += 4;
    a->pr = pop(a);
    for (int i = 8; i <= 15; ++i) a->fr[i] = vf3_aim_fbits(pop(a));
    return 1;
}
