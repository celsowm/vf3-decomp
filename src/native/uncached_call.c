/* uncached_call.c - SH-4 0x8C011984, the uncached-mirror call, natively.
 *
 * The guest adds a base (r3) and an offset (r0), forces the result into the
 * 0xAC mirror with the mask word at 0x0C011A78 and calls it.  The answer is
 * one when the callee leaves a non-zero r0, zero otherwise; T ends up set
 * when the answer is zero.  The `mov #1,r0` is the rts's delay slot, not the
 * plain bt's.
 *
 * The mirror the run came through cannot be recovered from the masked entry:
 * it travels in the two alias words the caller sets before the hand-off.
 * The continuation is written with that code base, and the callee is told
 * the mirror it was jumped to through the same words.
 *
 * See docs/re/native_uncached_call.md. */
#include "uncached_call.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define ENTRY 0x0c011984u
#define MIRROR_MASK_ADDR 0x0c011a78u
#define CONT 0x011992u

uint32_t vf3_native_call_alias = 0x0c000000u;
uint32_t vf3_native_call_alias_pc = 0u;

int vf3_native_uncached_call(vf3_native_aim *a,
                             vf3_native_uncached_handler handler)
{
    const uint32_t sp0 = R(15), pr0 = a->pr;
    const uint32_t base =
        (vf3_native_call_alias_pc == (ENTRY & 0x1fffffffu))
            ? vf3_native_call_alias
            : (((pr0 & 0xff000000u) == 0x0c000000u) ? 0x0c000000u : 0x8c000000u);

    R(15) = sp0 - 4u;
    WR(R(15), pr0);

    R(3) += R(0);
    R(2) = RD(MIRROR_MASK_ADDR);
    R(0) = R(3) | R(2);
    const uint32_t target = R(0);

    /* the continuation carries the run's mirror */
    a->pr = (base & 0xff000000u) | 0x0c000000u | CONT;
    vf3_native_call_alias_pc = target & 0x1fffffffu;
    vf3_native_call_alias = target & 0xff000000u;

    if (!handler || !handler(a, target)) return 0;

    const uint32_t zero = (R(0) == 0u);
    a->sr = (a->sr & ~1u) | (zero ? 1u : 0u);
    R(0) = zero ? 0u : 1u;

    /* pop pr into the PC slot; the return address the caller sees is the one
     * that was pushed on entry */
    /* the guest pops the saved word into pr and takes the PC from it */
    a->pr = RD(R(15));
    R(15) += 4u;
    return 1;
}
