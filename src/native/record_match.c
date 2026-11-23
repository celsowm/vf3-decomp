/* record_match.c - SH-4 0x8C03772A, the record predicate, natively.
 *
 * Two helpers named by the literal-pool slots at 0x8C03779C and 0x8C0377A0
 * answer a record pointer and a status.  The status must be non-negative,
 * the record's first word 14, and the twelve-byte header on the stack must
 * carry 1, the global halfword at 0x8C03778E, 1 and two zero flag bytes.
 * The two calls are explicit callbacks.  See docs/re/native_record_match.md. */
#include "record_match.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_FIRST 0x0c03779cu
#define G_SECOND 0x0c0377a0u
#define G_EXPECTED 0x0c03778eu
#define CONT_FIRST 0x0c037736u
#define CONT_SECOND 0x0c037742u
#define RECORD_KIND 14u
#define HDR_FIRST 4u
#define HDR_SECOND 6u
#define HDR_THIRD 8u
#define HDR_FLAG_A 10u
#define HDR_FLAG_B 11u

static int set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
    return value;
}

int vf3_native_record_match(vf3_native_aim *a,
                            vf3_native_record_first first,
                            vf3_native_record_second second)
{
    const uint32_t sp = R(15), pr0 = a->pr;
    WR(sp - 4u, R(14));
    WR(sp - 8u, pr0);
    R(15) = sp - 20u;

    const uint32_t first_target = RD(G_FIRST);
    const uint32_t second_target = RD(G_SECOND);
    R(3) = first_target;
    WR(R(15), R(4));                 /* the first call's delay slot */
    a->pr = CONT_FIRST;
    if (!first || !first(a)) return 0;
    R(14) = R(0);
    R(5) = R(0);

    R(2) = second_target;
    R(4) = R(15) + 4u;
    a->pr = CONT_SECOND;
    if (!second || !second(a, R(4))) return 0;
    R(4) = R(0);

    uint32_t answer = 0u;
    if (!set_t(a, (int32_t)R(4) >= 0)) goto done;
    R(0) = RD(R(14));
    if (!set_t(a, R(0) == RECORD_KIND)) goto done;
    R(0) = vf3_aim_h16(a, R(15) + HDR_FIRST);
    if (!set_t(a, R(0) == 1u)) goto done;
    R(0) = vf3_aim_h16(a, R(15) + HDR_SECOND);
    R(3) = vf3_aim_h16(a, G_EXPECTED);
    if (!set_t(a, R(0) == R(3))) goto done;
    R(0) = vf3_aim_h16(a, R(15) + HDR_THIRD);
    if (!set_t(a, R(0) == 1u)) goto done;
    R(0) = (uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, R(15) + HDR_FLAG_A);
    if (!set_t(a, R(0) == 0u)) goto done;
    R(0) = (uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, R(15) + HDR_FLAG_B);
    if (set_t(a, R(0) == 0u)) answer = 1u;
done:
    R(0) = answer;
    R(15) += 12u;
    a->pr = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
