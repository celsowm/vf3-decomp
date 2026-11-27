/* submit_object.c - native 0x8C055646, cull one object and run its submit chain.
 *
 * The generated body's epilogue is a SEPARATE tail-called function (0x8C0557E0);
 * the matrix_family records the state at that entry, before it runs.  The native
 * therefore stops at the epilogue entry (pc = 0x8C0557E0) rather than running
 * it.  Uses a->gbr, a->bank[], a->call (the GBR[+20]/[+16]/[+12] dispatches). */
#include "submit_object.h"
#include "matrix_io.h"
#include "matrix_concat_pair.h"
#include "aim_math.h"
#include <fenv.h>
#include <math.h>
#include <stdint.h>

#define R(n) (a->r[(n)])
#define F(n) (a->fr[(n)])
#define SIGN 0x80000000u
#define SET_T(c) (a->sr = (a->sr & ~1u) | ((c) ? 1u : 0u))

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }
static void w32(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u32(a, p, v); }
static float f32(vf3_native_aim *a, uint32_t p) { return vf3_aim_fbits(u32(a, p)); }

static float fop(vf3_native_aim *a, float x, float y, char op)
{
    int old = fegetround();
    fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float z;
    if (op == '+') z = x + y;
    else if (op == '-') z = x - y;
    else z = x * y;
    fesetround(old);
    return vf3_aim_fbits(vf3_aim_ubits(z));
}
static float fmac(vf3_native_aim *a, float x, float y, float z)
{
    int old = fegetround();
    fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float r = fmaf(x, y, z);
    fesetround(old);
    return vf3_aim_fbits(vf3_aim_ubits(r));
}

enum { SAVED = 52, SQ_STATE = 0x0C16CA08, FIGHT_GBR = 0x0C16B880, EPILOGUE = 0x8C0557E0,
       NEAR_LIMIT = 0x0C16B8A0, SCALE_CELL = 0x0C16B8AC, CELL_A = 0x0C0EA534, CELL_B = 0x0C0EA538,
       VOLUMES = 0x0C19D558, LOW26 = 0x03FFFFFF, QUEUE_TAG = 0xE0000000 };

static uint32_t guest(uint32_t a) { return (a & 0x0FFFFFFFu) | 0x8C000000u; }

static int transform_centre(vf3_native_aim *a, uint32_t obj)
{
    F(0) = f32(a, obj + 16); F(1) = f32(a, obj + 20); F(2) = f32(a, obj + 24);
    F(3) = vf3_aim_fbits(0x3F800000u);
    R(4) = obj + 28;
    float x = F(0), y = F(1), z = F(2), w = F(3);
    float r0 = fmac(a, a->xm[12], w, fmac(a, a->xm[8], z, fmac(a, a->xm[4], y, fop(a, a->xm[0], x, '*'))));
    float r1 = fmac(a, a->xm[13], w, fmac(a, a->xm[9], z, fmac(a, a->xm[5], y, fop(a, a->xm[1], x, '*'))));
    float r2 = fmac(a, a->xm[14], w, fmac(a, a->xm[10], z, fmac(a, a->xm[6], y, fop(a, a->xm[2], x, '*'))));
    float r3 = fmac(a, a->xm[15], w, fmac(a, a->xm[11], z, fmac(a, a->xm[7], y, fop(a, a->xm[3], x, '*'))));
    F(0) = r0; F(1) = r1; F(2) = r2; F(3) = r3;
    R(0) = u32(a, a->gbr + 40);
    a->fpul = R(0);
    F(6) = vf3_aim_fbits(R(0));
    return 1;
}

static float fipr(vf3_native_aim *a, float f0, float f1, float f2, float f3)
{
    return fmac(a, f0, F(4), fmac(a, f1, F(5), fmac(a, f2, F(6), fop(a, f3, F(7), '*'))));
}

#define GCALL(target, ret) do { if (!a->call(a, (target), (ret))) return 0; R(15) = f; } while (0)

int vf3_native_submit_object(vf3_native_aim *a)
{
    if (!a->gbr) return 0;
    const uint32_t rm = (a->fpscr >> 20) & 3u;
    if (rm >= 2u || (a->fpscr & 0x00180000u)) return 0;
    const uint32_t sp0 = R(15), pr0 = a->pr, f0 = sp0 - SAVED, old_gbr = a->gbr, obj = R(4);
    const uint32_t saved_r[7] = { R(14), R(13), R(12), R(11), R(10), R(9), R(8) };
    const uint32_t saved_f[4] = { vf3_aim_ubits(F(15)), vf3_aim_ubits(F(14)), vf3_aim_ubits(F(13)), vf3_aim_ubits(F(12)) };
    uint32_t f = f0;

    for (int i = 0; i < 7; ++i) w32(a, sp0 - 4u * (uint32_t)(i + 1), saved_r[i]);
    w32(a, sp0 - 32, pr0);
    w32(a, sp0 - 36, old_gbr);
    for (int i = 0; i < 4; ++i) w32(a, sp0 - 36 - 4u * (uint32_t)(i + 1), saved_f[i]);
    R(15) = f;

    const uint32_t queue = u32(a, SQ_STATE);
    R(1) = queue;
    R(12) = (u32(a, queue + 0) & LOW26) | QUEUE_TAG;
    R(11) = (u32(a, queue + 16) & LOW26) | QUEUE_TAG;
    R(0) = (u32(a, queue + 8) & LOW26) | QUEUE_TAG;
    a->gbr = FIGHT_GBR;
    a->pr = EPILOGUE;
    w32(a, FIGHT_GBR + 80, R(0));
    w32(a, FIGHT_GBR + 88, R(11));
    w32(a, FIGHT_GBR + 72, R(12));
    R(13) = obj;

    R(3) = NEAR_LIMIT;
    if (!transform_centre(a, obj)) goto fail;
    F(4) = f32(a, R(4));
    F(5) = f32(a, NEAR_LIMIT);
    F(2) = vf3_aim_fbits(vf3_aim_ubits(F(2)) ^ SIGN);
    F(4) = fop(a, F(4), F(6), '*');
    F(7) = F(2); F(8) = F(2);
    F(7) = fop(a, F(7), F(4), '+');
    F(9) = 0.0f;
    F(8) = fop(a, F(8), F(4), '-');
    if (F(7) > F(9)) goto epilogue_entry;
    if (F(5) > F(8)) goto epilogue_entry;

    w32(a, f0 - 4, a->pr & 0x0FFFFFFFu);
    f = f0 - 4;
    R(15) = f;
    R(4) = 0;
    a->pr = 0x8C0556E0u; vf3_aim_push(a, R(4)); R(15) = f;
    R(0) = u32(a, a->gbr + 20);
    GCALL(guest(R(0)), 0x8C0556E6u);

    R(0) = u32(a, obj);
    if ((R(0) & 32u) == 0) {
        R(0) = u32(a, 0x0C0EA54Cu);
        uint32_t target = R(0) ? 0x0C057BE0u : 0x0C057060u;
        R(4) = u32(a, obj + 4);
        R(6) = u32(a, obj + 8);
        GCALL(guest(target), 0x8C05570Cu);
    }

    if (!transform_centre(a, obj)) goto fail;
    R(0) = VOLUMES;
    R(3) = 2;
    F(15) = f32(a, R(4));
    R(4) += 4;
    F(15) = fop(a, F(15), F(6), '*');
    for (;;) {
        a->fpscr ^= 0x100000u;
        for (uint32_t i = 0; i < 8; ++i) F(4 + i) = f32(a, R(0) + 4 * i);
        R(0) += 32;
        float f7 = fipr(a, F(0), F(1), F(2), F(3));
        float f11 = fipr(a, F(4), F(5), F(6), F(7));
        F(7) = f7; F(11) = f11;
        a->fpscr ^= 0x100000u;
        if (!(F(7) > F(15))) goto tail;
        if (!(F(11) > F(15))) goto tail;
        --R(3);
        if (R(3) == 0) break;
    }

    R(0) = 0x8C0557B8u + 8u;
    R(3) = 0x0C03DD00u;
    F(4) = f32(a, CELL_A);
    F(5) = f32(a, CELL_B);
    R(1) = CELL_B;
    a->pr = 0x8C055754u; vf3_native_matrix_concat_pair(a); R(15) = f;

    R(1) = SCALE_CELL;
    R(3) = u32(a, a->gbr + 68);
    R(0) = u32(a, a->gbr + 16);
    R(4) = u32(a, obj + 4);
    R(6) = u32(a, obj + 8);
    R(7) = obj;
    if ((int32_t)R(3) > 0) {
        R(5) = u32(a, R(1));
        GCALL(guest(R(0)), 0x8C05576Au);
    }

    {
        const uint32_t list = u32(a, obj + 12);
        F(3) = vf3_aim_fbits(0x3B800000u);
        R(10) = u32(a, 0x0C16B8A4u);
        R(3) = SCALE_CELL;
        R(1) = 0xF0000000u;
        R(14) = u32(a, a->gbr + 12);
        R(4) = list;
        R(2) = 0;
        a->bank[3] = 0;
        R(13) = u32(a, R(3));
        a->bank[4] = 0xF0000000u;
        for (;;) {
            uint32_t word = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, R(4));
            SET_T(!(word & 0x8000u));
            R(0) = (word & 0xFFu) << 2;
            if (word & 0x8000u) break;
            R(3) = u32(a, R(0) + R(14));
            GCALL(guest(R(3)), 0x8C055798u);
        }
    }

tail:
    R(3) = 0x0C03C4A0u;
    a->pr = u32(a, f);
    f += 4;
    R(15) = f;
    R(4) = 1;
    a->pr = EPILOGUE;
    vf3_aim_pop(a);
    R(15) = f0;

epilogue_entry:
    /* the generated epilogue is a separate function; stop at its entry */
    a->pr = 0x0C0557E0u;
    R(15) = f0;
    return 1;

fail:
    a->gbr = old_gbr;
    return 0;
}