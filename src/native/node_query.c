/* node_query.c - SH-4 0x8C053CA4, the node status/flags query, natively.
 *
 * The index is looked up in the table behind the pool slot at 0x0C053D44.
 * Two handlers named by the pool slots at 0x0C053D48 and 0x0C053D4C answer
 * with a status pointer and a flags pointer.  The answer is 1 only when the
 * status byte is non-zero and the flags word carries bit 1.  The two calls
 * are explicit callbacks; the two younger continuations carry the mirror the
 * caller's pr came through.
 *
 * See docs/re/native_node_query.md. */
#include "node_query.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_TABLE 0x0c053d44u
#define G_FIRST 0x0c053d48u
#define G_SECOND 0x0c053d4cu
#define CONT_FIRST 0x0c053cb8u
#define CONT_SECOND 0x0c053cc0u
#define FLAG_ACTIVE 2u

int vf3_native_node_query(vf3_native_aim *a,
                          vf3_native_node_handler first,
                          vf3_native_node_handler second)
{
    const uint32_t sp0 = R(15), pr0 = a->pr;
    const uint32_t base = ((pr0 & 0xff000000u) == 0x0c000000u)
        ? 0x0c000000u : 0x8c000000u;

    R(15) = sp0 - 4u;
    WR(R(15), R(14));
    R(15) -= 4u;
    WR(R(15), pr0);
    R(15) -= 4u;                     /* the first answer's slot */

    R(14) = R(4) << 2;
    R(0) = RD(G_TABLE);
    R(14) = RD(R(14) + R(0));
    (void)RD(G_FIRST);
    (void)RD(G_SECOND);

    a->pr = base | CONT_FIRST;
    if (!first || !first(a, R(14))) return 0;
    WR(R(15), R(0));                 /* the status pointer waits in the frame */

    a->pr = base | CONT_SECOND;
    if (!second || !second(a, R(14))) return 0;

    R(2) = RD(R(15));                /* status pointer */
    R(4) = R(0);                     /* flags pointer */
    R(3) = (uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, R(2));
    a->sr = (a->sr & ~1u) | ((R(3) == 0u) ? 1u : 0u);

    uint32_t answer = 0u;
    if (R(3) != 0u) {
        R(0) = RD(R(4));
        a->sr = (a->sr & ~1u) | (((R(0) & FLAG_ACTIVE) == 0u) ? 1u : 0u);
        answer = (R(0) & FLAG_ACTIVE) != 0u ? 1u : 0u;
    }
    R(0) = answer;
    R(15) += 4u;
    a->pr = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
