/* handler_list.c - SH-4 0x8C0B1B2E, the handler list walk, natively.
 *
 * r4 = argument, r5 = handler-list index (clamped to 17).  The table base is
 * read from the pool at 0x0C0B1B78; the indexed sub-table holds up to 17
 * handler pointers, each called with the saved argument until a null one is
 * met.  Three saved registers and pr are pushed and popped, and the null-test
 * leaves the T bit set on exit.  See docs/re/native_handler_list.md. */
#include "handler_list.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_TABLE 0x0c0b1b78u
#define CONT 0x0c0b1b5cu
#define HANDLER_MAX 17u

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_handler_list(vf3_native_aim *a,
                            vf3_native_handler_list_cb handler)
{
    const uint32_t sp = R(15), pr0 = a->pr, f = sp - 20u;
    uint32_t index = R(5);

    WR(sp - 4u, R(14)); WR(sp - 8u, R(13));
    WR(sp - 12u, R(12)); WR(sp - 16u, pr0);
    R(15) = f;
    WR(f, R(4));

    R(4) = HANDLER_MAX;
    set_t(a, index > HANDLER_MAX);
    R(6) = 0u;                             /* the branch's delay slot */
    if (index > HANDLER_MAX) index = HANDLER_MAX;
    R(5) = index;

    R(0) = RD(G_TABLE);
    R(12) = index << 2;
    R(13) = R(6);
    R(12) = RD(R(12) + R(0));

    for (;;) {
        R(0) = R(13) << 2;
        R(14) = RD(R(12) + R(0));
        set_t(a, R(14) == 0u);
        if (R(14) == 0u) break;
        a->pr = CONT;
        R(4) = RD(f);                      /* the jsr delay slot */
        if (!handler || !handler(a)) return 0;
        R(13) += 1u;
    }

    R(15) += 4u;
    a->pr = RD(R(15)); R(15) += 4u;
    R(12) = RD(R(15)); R(15) += 4u;
    R(13) = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
