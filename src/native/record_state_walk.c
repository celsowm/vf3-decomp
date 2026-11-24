/* record_state_walk.c - SH-4 0x8C03550C, the record state walk, natively.
 *
 * Each round asks the node callback (unless the vtable kind is 2) and the
 * state getter, then interprets the state: 0 -> -32, 1 -> 0, 2..4 -> next
 * round, 5/6 -> the node's halfword at +0x4E, anything else -> -25.  Every
 * round also checks the cursor step against the signed limit; a step past it
 * ends the walk with -21.  Both calls are explicit callbacks; r14/r13/r12/
 * r11/r10 and pr are pushed and popped as the guest does.
 *
 * See docs/re/native_record_state_walk.md. */
#include "record_state_walk.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_LIMIT 0x0c0355e4u
#define G_CURSOR 0x0c0355e8u
#define G_CALLBACK 0x0c0355ecu
#define CONT_CALLBACK 0x0c035530u
#define CONT_STATE 0x0c035534u
#define NODE_CURSOR 24u
#define VTABLE_KIND 36u
#define NODE_VALUE 0x4eu
#define KIND_NO_CALLBACK 2u
#define RESULT_NO_NODE 0xffffffe0u
#define RESULT_BAD_STATE 0xffffffe7u
#define RESULT_STEP_OVER 0xffffffebu

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_record_state_walk(vf3_native_aim *a,
                                 vf3_native_walk_cb node_cb,
                                 vf3_native_walk_cb getter)
{
    const uint32_t sp = R(15);
    uint32_t state;

    WR(sp - 4u, R(14));
    R(14) = R(4);
    WR(sp - 8u, R(13)); WR(sp - 12u, R(12));
    WR(sp - 16u, R(11)); WR(sp - 20u, R(10));
    WR(sp - 24u, a->pr);
    R(15) = sp - 24u;

    R(3) = RD(G_CURSOR);
    R(13) = RD(R(3));
    R(12) = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, G_LIMIT);
    R(10) = RD(G_CALLBACK);
    R(11) = RD(R(14) + NODE_CURSOR);

    for (;;) {
        R(0) = RD(RD(R(14)) + VTABLE_KIND);
        set_t(a, R(0) == KIND_NO_CALLBACK);
        if (R(0) != KIND_NO_CALLBACK) {
            a->pr = CONT_CALLBACK;
            if (!node_cb || !node_cb(a)) return 0;
        }

        R(4) = R(14);
        a->pr = CONT_STATE;
        if (!getter || !getter(a)) return 0;
        state = R(0);
        R(4) = state;
        set_t(a, state == 0u);
        if (state == 0u) { R(0) = RESULT_NO_NODE; set_t(a, 1); break; }
        set_t(a, state == 1u);
        if (state == 1u) { R(0) = 0u; set_t(a, 1); break; }
        set_t(a, state >= 2u && state <= 4u);
        if (state >= 2u && state <= 4u) goto step;
        set_t(a, state >= 5u && state <= 6u);
        if (state >= 5u && state <= 6u) {
            R(0) = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, R(14) + NODE_VALUE);
            set_t(a, 1);
            break;
        }
        R(0) = RESULT_BAD_STATE;
        set_t(a, 0);
        break;

    step:
        R(3) = RD(R(14) + NODE_CURSOR);
        set_t(a, R(11) == R(3));
        if (R(11) != R(3)) {
            R(1) = RD(G_CURSOR);
            R(13) = RD(R(1));
        }
        R(3) = RD(G_CURSOR);
        R(4) = RD(R(3));
        R(4) -= R(13);
        set_t(a, R(4) > R(12));
        if (R(4) <= R(12)) continue;
        R(0) = RESULT_STEP_OVER;
        break;
    }

    a->pr = RD(R(15)); R(15) += 4u;
    R(10) = RD(R(15)); R(15) += 4u;
    R(11) = RD(R(15)); R(15) += 4u;
    R(12) = RD(R(15)); R(15) += 4u;
    R(13) = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
