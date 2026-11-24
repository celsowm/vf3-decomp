/* trampoline_a7662.c - SH-4 0x8C0A7662, the slot handler trampoline, natively.
 *
 * r4 = slot index, bounded by a signed halfword from the pool.  The indexed
 * slot table entry is checked for null/-1, then two setup calls run, an
 * optional node call (bit 0 of the node's second word), an optional kind call
 * and an optional masked call run, and the routine tail-transfers to the
 * closing pass.  All six calls are explicit callbacks; r14 and pr are saved.
 *
 * See docs/re/native_trampoline_a7662.md. */
#include "trampoline_a7662.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_LIMIT 0x0c0a76beu
#define G_TABLE 0x0c0a76c0u
#define G_CALL1 0x0c0a76c4u
#define G_ARG2 0x0c0a76c8u
#define G_CALL2 0x0c0a76ccu
#define G_CALL4 0x0c0a76d4u
#define G_TAIL 0x0c0a76dcu
#define G_CALL3 0x0c0a76e0u
#define G_MASK 0x0c0a76e4u
#define G_CALL5 0x0c0a76e8u
#define CONT_CALL1 0x0c0a7684u
#define CONT_CALL2 0x0c0a768cu
#define CONT_CALL3 0x0c0a7698u
#define CONT_CALL4 0x0c0a76a2u
#define CONT_CALL5 0x0c0a76aeu

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_trampoline_a7662(vf3_native_aim *a,
                                vf3_native_trampoline_cb6 setup1,
                                vf3_native_trampoline_cb6 setup2,
                                vf3_native_trampoline_cb6 node_call,
                                vf3_native_trampoline_cb6 kind_call,
                                vf3_native_trampoline_cb6 masked_call,
                                vf3_native_trampoline_cb6 tail)
{
    const uint32_t sp = R(15);
    uint32_t node;

    WR(sp - 4u, R(14));
    R(3) = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, G_LIMIT);
    WR(sp - 8u, a->pr);
    R(15) = sp - 8u;
    set_t(a, (int32_t)R(4) >= (int32_t)R(3));
    if ((int32_t)R(4) >= (int32_t)R(3)) goto leave;

    R(0) = RD(G_TABLE);
    R(14) = R(4) << 2;
    R(14) = RD(R(14) + R(0));
    set_t(a, R(14) == 0u);
    if (R(14) == 0u) goto leave;
    R(0) = R(14);
    set_t(a, R(0) == 0xffffffffu);
    if (R(0) == 0xffffffffu) goto leave;
    node = R(14);

    a->pr = CONT_CALL1;
    R(4) = 0u;
    if (!setup1 || !setup1(a)) return 0;
    R(2) = RD(G_CALL2);
    R(4) = RD(G_ARG2);
    a->pr = CONT_CALL2;
    if (!setup2 || !setup2(a)) return 0;

    R(0) = RD(node + 4u);
    set_t(a, (R(0) & 1u) == 0u);
    if ((R(0) & 1u) != 0u) {
        R(2) = RD(G_CALL3);
        a->pr = CONT_CALL3;
        R(4) = node;
        if (!node_call || !node_call(a)) return 0;
        goto close;
    }

    R(2) = RD(G_CALL4);
    a->pr = CONT_CALL4;
    if (!kind_call || !kind_call(a)) return 0;
    R(3) = RD(G_MASK);
    set_t(a, (R(3) & node) == 0u);
    if ((R(3) & node) != 0u) {
        R(3) = RD(G_CALL5);
        a->pr = CONT_CALL5;
        R(4) = node;
        if (!masked_call || !masked_call(a)) return 0;
    }

close:
    a->pr = RD(R(15)); R(15) += 4u;
    R(3) = RD(G_TAIL);
    R(4) = 1u;
    R(14) = RD(R(15)); R(15) += 4u;
    if (!tail || !tail(a)) return 0;
    return 1;

leave:
    a->pr = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
