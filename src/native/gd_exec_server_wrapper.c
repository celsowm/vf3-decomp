/* gd_exec_server_wrapper.c - SH-4 0x8C0434C8, the exec-server wrapper,
 * natively.
 *
 * It pushes pr, calls the exec-server stub named by the pool at 0x0C0434F4,
 * pops pr and forces r0 = 1 in the return's delay slot.  The stub is an
 * explicit callback.
 *
 * See docs/re/native_gd_exec_server_wrapper.md. */
#include "gd_exec_server_wrapper.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))

#define G_STUB 0x0c0434f4u
#define CONT_STUB 0x0c0434d0u

int vf3_native_gd_exec_server_wrapper(vf3_native_aim *a,
                                      vf3_native_gd_exec_cb exec)
{
    const uint32_t sp = R(15), pr0 = a->pr;

    vf3_aim_set_u32(a, sp - 4u, pr0);
    R(15) = sp - 4u;
    R(3) = RD(G_STUB);
    a->pr = CONT_STUB;
    if (!exec || !exec(a)) return 0;

    a->pr = vf3_aim_u32(a, R(15)); R(15) += 4u;
    R(0) = 1u;
    return 1;
}
