/* record_sweep.c - native 0x8C0927E6, walk a list of motion-segment records.
 *
 * Transcribed from the readable spec (src/fight/record_sweep.c) into the native
 * shape.  The nine per-segment helpers (0x8C0930DE ... 0x8C092C3E) and the pose
 * builder (0x8C09341E) are not modelled: the paths that reach them (segment
 * flags with bit 1 or bit 2 set) fail closed.  The fixture keeps every
 * segment's flags without bits 1/2, so the walk takes the store-flags path
 * (R9 = 88) and none is reached.
 *
 * The FP arithmetic is FPSCR-rounded; the prologue/epilogue save and restore
 * r9..r14 and pr. */
#include "record_sweep.h"
#include "aim_math.h"
#include <stdint.h>

#define R(n) (a->r[(n)])

#define SET_T(c) (a->sr = (a->sr & ~1u) | ((c) ? 1u : 0u))
#define TST(x, y) SET_T((((x) & (y))) == 0u)

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }
static void w32(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u32(a, p, v); }
static uint32_t u16(vf3_native_aim *a, uint32_t p) { return vf3_aim_h16(a, p); }
static void w16(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u16(a, p, (uint16_t)v); }
static uint32_t s8(vf3_native_aim *a, uint32_t p) { return (uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, p); }

enum { FLAGS_OFF = 52, KIND_OFF = 55, BUDGET_ARG = 104, TABLE = 0x0C0FBB98u };

int vf3_native_record_sweep(vf3_native_aim *a)
{
    const uint32_t sp0 = R(15), pr0 = a->pr, f = sp0 - 96;
    const uint32_t saved[6] = { R(14), R(13), R(12), R(11), R(10), R(9) };
    for (int i = 0; i < 6; ++i) w32(a, sp0 - 4u * (uint32_t)(i + 1), saved[i]);
    w32(a, sp0 - 28, (pr0 & 0x0FFFFFFFu) | 0x8C000000u);
    R(14) = R(6);
    R(13) = R(4);
    R(11) = R(5);
    R(10) = 0;
    R(15) = f;
    w32(a, f + 12, R(7));

next_segment:
    R(0) = FLAGS_OFF;
    R(3) = u16(a, R(14) + R(0));
    R(2) = 1;
    w32(a, f, R(3));
    TST(R(2), R(3));
    if (a->sr & 1u) goto done;                          /* bit 0 set */
    R(0) = KIND_OFF;
    R(2) = TABLE;
    R(12) = s8(a, R(14) + R(0));                        /* the kind byte */
    R(0) = u32(a, f);
    R(3) = R(12) << 2;
    R(12) <<= 1;
    R(12) += R(3);
    TST(R(0), 2);
    R(12) <<= 2;
    R(12) += R(2);                                      /* R12 = TABLE + kind*24 */
    if (a->sr & 1u) { R(9) = 56; goto unmodelled; }     /* bit 1 set: run_helpers */

    R(0) = BUDGET_ARG;
    R(3) = u32(a, f + R(0));
    TST(R(3), R(3));
    if (R(3) == 0) goto done;                           /* budget exhausted */
    R(0) = BUDGET_ARG;
    R(2) = u32(a, f + R(0));
    R(0) = BUDGET_ARG;
    R(2) -= 1;
    w32(a, f + R(0), R(2));
    R(0) = u32(a, f);
    TST(R(0), 4);
    R(9) = 88;
    if (!(a->sr & 1u)) goto store_flags;                /* bit 2 clear */
    /* bit 2 set: the helper + copy/make_pose path is not modelled */
unmodelled:
    a->pr = pr0;
    R(15) = sp0;
    return 0;

store_flags:
    R(3) = u32(a, f);
    R(0) = FLAGS_OFF;
    w16(a, R(14) + R(0), (uint16_t)R(3));
    R(14) += R(9);
    goto next_segment;

done:
    R(15) = sp0;
    R(14) = saved[0]; R(13) = saved[1]; R(12) = saved[2];
    R(11) = saved[3]; R(10) = saved[4]; R(9) = saved[5];
    a->pr = pr0;
    return 1;
}