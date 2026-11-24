/* gate_dispatch.c - SH-4 0x8C08B5DA, the gated slot-byte dispatch, natively.
 *
 * It bails out when the word behind the pointer at 0x0C08B640 shares a bit
 * with the signed halfword at 0x0C08B62C, or when the first check answers
 * non-zero.  It then reads the record pointer behind 0x0C08B638 and its byte
 * at +16; when that equals the signed halfword at 0x0C08B62A it bails out too.
 * Otherwise the second check runs and the routine tail-transfers to 0x8C08B430
 * with r4 = record, r5 = 16, r6 = the saved argument, r7 = the second answer,
 * restoring r14 and pr first.  All three calls are explicit callbacks.
 *
 * See docs/re/native_gate_dispatch.md. */
#include "gate_dispatch.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_GATE_PTR 0x0c08b640u
#define G_MASK 0x0c08b62cu
#define G_REC_PTR 0x0c08b638u
#define G_MARKER 0x0c08b62au
#define CONT_FIRST 0x0c08b5f2u
#define CONT_SECOND 0x0c08b608u

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_gate_dispatch(vf3_native_aim *a,
                             vf3_native_gate_check first,
                             vf3_native_gate_check second,
                             vf3_native_gate_tail tail)
{
    const uint32_t sp = R(15), pr0 = a->pr, arg = R(4);
    uint32_t record;

    WR(sp - 4u, R(14));
    WR(sp - 8u, pr0);
    R(15) = sp - 12u;
    WR(R(15), arg);

    R(2) = RD(G_GATE_PTR);
    R(1) = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, G_MASK);
    R(3) = RD(R(2));
    R(0) = RD(R(3));
    set_t(a, (R(0) & R(1)) == 0);
    if ((R(0) & R(1)) != 0u) goto leave;

    a->pr = CONT_FIRST;
    if (!first || !first(a)) return 0;
    set_t(a, R(0) == 0u);
    if (R(0) != 0u) goto leave;

    R(2) = RD(G_REC_PTR);
    R(0) = 16u;
    R(3) = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, G_MARKER);
    R(14) = RD(R(2));
    R(4) = (uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, R(14) + R(0));
    set_t(a, R(4) == R(3));
    if (R(3) == R(4)) goto leave;

    R(4) = (uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, R(14) + R(0));
    a->pr = CONT_SECOND;
    if (!second || !second(a)) return 0;

    record = R(14);
    R(6) = RD(R(15)); R(15) += 4u;
    a->pr = RD(R(15)); R(15) += 4u;
    R(4) = record;
    R(7) = R(0);
    R(5) = 16u;
    R(14) = RD(R(15)); R(15) += 4u;

    a->pr = pr0;
    if (!tail || !tail(a, record)) return 0;
    return 1;

leave:
    R(15) += 4u;
    a->pr = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
