/* call_stack_arg.c - SH-4 0x8C043064, the fifth-argument call, natively.
 *
 * It reserves a four-word frame, stores a/b/c, then passes a and b in r6/r7
 * with c as a fifth stack word to the routine named by the pool at
 * 0x0C043088.  The callee is an explicit callback; pr is pushed and popped.
 * See docs/re/native_call_stack_arg.md. */
#include "call_stack_arg.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_CALLEE 0x0c043088u
#define CONT 0x0c04307eu

int vf3_native_call_stack_arg(vf3_native_aim *a,
                              vf3_native_call_stack_arg_cb callee)
{
    const uint32_t sp = R(15);
    const uint32_t aa = R(4), bb = R(5), cc = R(6);

    WR(sp - 4u, a->pr);
    R(3) = RD(G_CALLEE);
    R(15) = sp - 16u;
    WR(R(15), aa);
    WR(R(15) + 4u, bb);
    WR(R(15) + 8u, cc);
    R(5) = 0u;
    R(15) = sp - 20u;
    WR(R(15), cc);

    R(7) = RD(sp - 12u);
    R(6) = RD(sp - 16u);
    a->pr = CONT;
    R(4) = 1u;
    if (!callee || !callee(a)) return 0;

    R(15) += 16u;
    a->pr = RD(R(15)); R(15) += 4u;
    return 1;
}
