/* loader_dispatch_5238.c - SH-4 0x8C035238, loader virtual dispatch, natively.
 *
 * It pushes pr, follows the loader object through the pool at 0x0C03548C to
 * its vtable slot +64 and calls it, then reads slot +40 and either returns or
 * tail-transfers to 0x8C034852.  Both calls are explicit callbacks.
 *
 * See docs/re/native_loader_dispatch_5238.md. */
#include "loader_dispatch_5238.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_OBJECT 0x0c03548cu
#define CONT_VIRT 0x0c035248u

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_loader_dispatch_5238(vf3_native_aim *a,
                                    vf3_native_loader_dispatch_cb virt,
                                    vf3_native_loader_dispatch_cb tail)
{
    const uint32_t sp = R(15), pr0 = a->pr;

    WR(sp - 4u, pr0);
    R(15) = sp - 4u;
    R(2) = RD(G_OBJECT);
    R(3) = RD(R(2));
    R(1) = RD(R(3) + 20u);
    R(0) = RD(R(1) + 64u);
    a->pr = CONT_VIRT;
    if (!virt || !virt(a)) return 0;

    R(2) = RD(G_OBJECT);
    R(3) = RD(R(2));
    R(1) = RD(R(3) + 40u);
    set_t(a, R(1) == 0u);
    a->pr = RD(R(15)); R(15) += 4u;
    if (R(1) == 0u) return 1;

    if (!tail || !tail(a)) return 0;
    return 1;
}
