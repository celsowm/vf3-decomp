/* record_select.c - native 0x8C08B5AC, the record-select wrapper.
 *
 * Transcribed from the readable spec (src/fight/misc_wrappers.c,
 * `vf3_record_select_entry`).  The checker 0x8C08B40C is inlined (it reads the
 * global block 0x0C29B864 and the image constants at 0x0C08B4FA / 0x0C08B504).
 * The string scan 0x8C08B4DE and the action 0x8C08B430 (matrix + function
 * pointer at 0x0C08B514) are not modelled: the path that reaches them fails
 * closed (returns with the caller's pr).  The fixture keeps the checker
 * returning 1, or the record's byte at +16 equal to 0xFF, so neither is
 * reached.
 *
 * The prologue/epilogue save and restore r14 and pr. */
#include "record_select.h"
#include "aim_math.h"
#include <stdint.h>

#define R(n) (a->r[(n)])

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }
static void w32(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u32(a, p, v); }
static uint32_t u8(vf3_native_aim *a, uint32_t p) { return vf3_aim_u8(a, p); }
static uint32_t s8(vf3_native_aim *a, uint32_t p) { return (uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, p); }
static uint32_t s16(vf3_native_aim *a, uint32_t p) { return (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, p); }

#define SET_T(c) (a->sr = (a->sr & ~1u) | ((c) ? 1u : 0u))

int vf3_native_record_select(vf3_native_aim *a)
{
    const uint32_t sp0 = R(15), pr0 = a->pr, f = sp0 - 8, saved_r14 = R(14);
    w32(a, sp0 - 4, saved_r14);
    w32(a, sp0 - 8, pr0);
    R(15) = f;
    R(14) = R(4);

    /* ---- inline the checker 0x8C08B40C ---- */
    uint32_t r5 = u32(a, 0x0C08B500u);                  /* the global block */
    uint32_t r3 = 0x20;
    uint32_t r0 = s8(a, r5 + 9);
    uint32_t r4 = u32(a, r5);
    r5 = r0 & 0xFFu;
    SET_T(r5 > r3);                                     /* unsigned */
    if (a->sr & 1u) {                                   /* r5 > 0x20 */
        uint32_t r1 = s16(a, 0x0C08B4FAu);
        SET_T((r1 & r4) == 0u);
        if (!(a->sr & 1u)) { R(0) = 0u; R(4) = r4; goto after_checker; }
    }
    {
        uint32_t r2 = u32(a, 0x0C08B504u);
        SET_T((r4 & r2) == 0u);
        if (a->sr & 1u) { R(0) = 1u; R(4) = r4; goto after_checker; }
    }
    R(0) = 0u; R(4) = r4;                               /* checker -> 0 */

after_checker:
    SET_T(R(0) == 0u);                                  /* the generated's cmp/eq r0,r0 */
    if (R(0) != 0u) goto epilogue;                      /* checker 1: done */

    /* checker returned 0: the record's byte at +16 decides */
    R(0) = 16;
    R(3) = 0xFF;
    R(4) = s8(a, R(14) + R(0));
    SET_T(R(3) == R(4));
    if (R(3) != R(4)) {
        /* the string scan + action (0x8C08B4DE / 0x8C08B430) are not modelled */
        a->pr = pr0;
        R(14) = saved_r14;
        R(15) = sp0;
        return 0;
    }

epilogue:
    a->pr = pr0;
    R(14) = saved_r14;
    R(15) = sp0;
    return 1;
}