/* frame_call.c - SH-4 0x8C0C1208, the frame callback, natively.
 *
 * It builds a private frame below the saved r14/pr, picks one of two
 * argument pointers by testing the frame address against 3, then calls the
 * stack-argument routine (0x8C043064) and the text cursor (0x8C0C1754)
 * through explicit callbacks.  Both offsets and the two callee addresses
 * are read from the literal pool.  See docs/re/native_frame_call.md. */
#include "frame_call.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_FRAME 0x0c0c12d8u
#define G_ARG 0x0c0c12dau
#define G_BACK 0x0c0c12dcu
#define G_STACK_ARG 0x0c0c12e8u
#define G_TEXT_OBJ 0x0c0c12e4u
#define CONT_STACK_ARG 0x0c0c123au
#define CONT_CURSOR 0x0c0c1244u

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

static int16_t hs(vf3_native_aim *a, uint32_t slot)
{
    return (int16_t)vf3_aim_h16(a, slot);
}

int vf3_native_frame_call(vf3_native_aim *a,
                          vf3_native_frame_call_cb stack_arg,
                          vf3_native_frame_call_cb cursor)
{
    const uint32_t sp = R(15), pr0 = a->pr;
    const int16_t frame_delta = hs(a, G_FRAME);
    const int16_t arg_delta = hs(a, G_ARG);
    uint32_t f;

    WR(sp - 4u, R(14));
    WR(sp - 8u, pr0);
    R(6) = 3u;
    f = (uint32_t)((int32_t)sp - 8 + frame_delta);
    R(15) = f;
    WR(f, R(4));
    R(14) = f;

    R(0) = (uint32_t)((int32_t)f + arg_delta + 4);
    set_t(a, (R(6) & R(0)) == 0u);
    R(14) += 4u;                            /* the branch's delay slot */
    if ((R(6) & R(0)) == 0u)
        R(6) = (uint32_t)((int32_t)f + arg_delta + 4);
    else
        R(6) = (uint32_t)((int32_t)f + arg_delta + 8);

    R(0) = (uint32_t)(int32_t)arg_delta;
    R(3) = RD(G_STACK_ARG);
    R(5) = RD(f + R(0));
    a->pr = CONT_STACK_ARG;
    R(4) = R(14);                            /* the jsr delay slot */
    if (!stack_arg || !stack_arg(a)) return 0;

    R(4) = RD(G_TEXT_OBJ);
    R(6) = R(14);
    R(7) = 1u;
    a->pr = CONT_CURSOR;
    R(5) = RD(f);                            /* the jsr delay slot */
    if (!cursor || !cursor(a)) return 0;

    R(1) = (uint32_t)(int32_t)hs(a, G_BACK);
    R(15) += R(1);
    a->pr = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
