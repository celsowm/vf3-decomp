/* trampoline_3ecb0.c - SH-4 0x8C03ECB0, the pool-driven call trampoline,
 * natively.
 *
 * It stores its argument in a one-word frame below the pushed pr, calls a
 * pool-supplied prime with FR4/FR5 zeroed, calls a fixed second routine, then
 * tail-transfers through another pool-supplied routine with the argument and
 * the caller's pr.  All three calls are explicit callbacks.
 *
 * See docs/re/native_trampoline_3ecb0.md. */
#include "trampoline_3ecb0.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_PRIME 0x0c03ee50u
#define G_TAIL 0x0c03ee54u
#define CONT_PRIME 0x0c03ecbeu
#define CONT_SECOND 0x0c03ecc2u

int vf3_native_trampoline_3ecb0(vf3_native_aim *a,
                                vf3_native_trampoline_cb prime,
                                vf3_native_trampoline_cb second,
                                vf3_native_trampoline_cb tail)
{
    const uint32_t sp = R(15), pr0 = a->pr, f = sp - 8u;

    WR(sp - 4u, pr0);
    R(15) = f;
    WR(f, R(4));

    R(3) = RD(G_PRIME);
    a->fr[5] = 0.0f;
    a->fr[4] = 0.0f;                        /* the jsr delay slot */
    a->pr = CONT_PRIME;
    if (!prime || !prime(a)) return 0;

    a->pr = CONT_SECOND;
    if (!second || !second(a)) return 0;

    R(3) = RD(G_TAIL);
    R(4) = RD(R(15)); R(15) += 4u;
    a->pr = RD(R(15)); R(15) += 4u;
    if (!tail || !tail(a)) return 0;
    return 1;
}
