/* vtable_trampoline.c - SH-4 0x8C035CBA, forward to vtable slot +0x44,
 * natively.
 *
 * It pushes r14, reads the object behind the pool word at 0x0C035D60 and
 * either returns (null object) or tail-transfers to the operation in slot
 * +0x44, popping r14 in both arms.  The operation is an explicit callback.
 *
 * See docs/re/native_vtable_trampoline.md. */
#include "vtable_trampoline.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))

#define G_OBJECT 0x0c035d60u
#define SLOT 0x44u

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_vtable_trampoline(vf3_native_aim *a,
                                 vf3_native_vtable_op op)
{
    const uint32_t sp = R(15), pr0 = a->pr;
    uint32_t obj, target;

    vf3_aim_set_u32(a, sp - 4u, R(14));
    R(15) = sp - 4u;
    R(3) = RD(G_OBJECT);
    R(14) = RD(R(3));
    obj = R(14);
    set_t(a, obj == 0u);
    if (obj == 0u) {
        R(14) = vf3_aim_u32(a, R(15)); R(15) += 4u;
        return 1;
    }

    R(0) = SLOT;
    target = RD(obj + SLOT);
    R(1) = target;
    R(14) = vf3_aim_u32(a, R(15)); R(15) += 4u;
    a->pr = pr0;
    if (!op || !op(a)) return 0;
    return 1;
}
