/* loader_check_dispatch.c - SH-4 0x8C034A20, loader state check, natively.
 *
 * It increments the counter behind one pool word, reads the object behind
 * another and its field at +36, and either returns (field == 1) or tail-
 * transfers to 0x8C035238.  The tail is an explicit callback.
 *
 * See docs/re/native_loader_check_dispatch.md. */
#include "loader_check_dispatch.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_COUNTER 0x0c034a5cu
#define G_OBJECT 0x0c034a48u

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_loader_check_dispatch(vf3_native_aim *a,
                                     vf3_native_loader_dispatch_cb dispatch)
{
    R(3) = RD(G_COUNTER);
    R(2) = RD(R(3));
    R(2) += 1u;
    WR(R(3), R(2));

    R(3) = RD(G_OBJECT);
    R(0) = RD(R(3));
    R(0) = RD(R(0) + 36u);
    set_t(a, R(0) == 1u);
    if (R(0) == 1u) return 1;

    if (!dispatch || !dispatch(a)) return 0;
    return 1;
}
