/* fighter_refresh.c - native 0x8C0B1550, per-frame refresh of a fighter's slots.
 *
 * Transcribed from the readable spec (src/fight/fighter_refresh.c) into the
 * native shape.  The gate 0x8C0C6742 is inlined (it reads the active word at
 * 0x0C29B864 + 0x1CC).  The main body - the mode promotion, the 18 attach slots
 * (0x8C091C20 and the 0x8C0B1xxx resolvers) and the 15 effect slots - is not
 * modelled: the active-word non-zero path fails closed.  The fixture keeps the
 * active word zero, so the routine leaves after the prologue.
 *
 * The prologue/epilogue save and restore r8..r14 and pr. */
#include "fighter_refresh.h"
#include "aim_math.h"
#include <stdint.h>

#define R(n) (a->r[(n)])

#define SET_T(c) (a->sr = (a->sr & ~1u) | ((c) ? 1u : 0u))
#define TST(x, y) SET_T((((x) & (y))) == 0u)

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }
static void w32(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u32(a, p, v); }

int vf3_native_fighter_refresh(vf3_native_aim *a)
{
    const uint32_t rm = (a->fpscr >> 20) & 3u;
    if (rm >= 2u || (a->fpscr & 0x00180000u)) return 0;
    const uint32_t sp0 = R(15), pr0 = a->pr, f = sp0 - 88;
    const uint32_t saved[7] = { R(14), R(13), R(12), R(11), R(10), R(9), R(8) };
    for (int i = 0; i < 7; ++i) w32(a, sp0 - 4u * (uint32_t)(i + 1), saved[i]);
    w32(a, sp0 - 32, pr0);
    R(14) = R(5);
    R(15) = f;
    w32(a, f + 4, R(4));
    R(3) = 0x0C2A0974u;
    R(13) = 0x0C29B864u;
    w32(a, f + 12, R(3));
    R(3) = 0x0C0C6742u;
    R(2) = 0x0C29BCC4u;
    w32(a, f, R(2));

    /* ---- inline the gate 0x8C0C6742: r0 = [0x0C29B864 + 0x1CC] ---- */
    R(0) = u32(a, 0x0C29B864u + 0x1CCu);
    TST(R(0), R(0));
    if (R(0) == 0u) goto done;
    /* active: the main body is not modelled */
    a->pr = pr0;
    R(15) = sp0;
    return 0;

done:
    R(15) = sp0;
    R(14) = saved[0]; R(13) = saved[1]; R(12) = saved[2]; R(11) = saved[3];
    R(10) = saved[4]; R(9) = saved[5]; R(8) = saved[6];
    a->pr = pr0;
    return 1;
}