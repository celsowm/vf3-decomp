/* motion_state_exec.c - SH-4 0x8C0357BC, the motion state executor, natively.
 *
 * It validates the state record at r4, derives a bounded interval, calls the
 * record's selected handler (an explicit callback) and commits the result
 * back to the record and its pointed-to object.  The guest's callee-saved
 * registers and pr are pushed and popped.
 *
 * See docs/re/native_motion_state_exec.md. */
#include "motion_state_exec.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))
#define W16(addr, val) vf3_aim_set_u16(a, (addr), (uint16_t)(val))

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_motion_state_exec(vf3_native_aim *a,
                                 vf3_native_motion_handler handler)
{
    const uint32_t sp = R(15), pr0 = a->pr;
    uint32_t pointed_object;

    WR(sp - 4u, R(14));
    R(14) = R(4);
    WR(sp - 8u, R(13)); WR(sp - 12u, R(12));
    WR(sp - 16u, R(11)); WR(sp - 20u, R(10));
    WR(sp - 24u, pr0);
    R(15) = sp - 24u;
    R(13) = R(5);

    set_t(a, R(14) == 0u);
    if (R(14) == 0u) { R(0) = 0xfffffff6u; goto done; }
    R(0) = 0x48u;
    R(2) = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, R(14) + R(0));
    set_t(a, R(2) == 0u);
    if (R(2) == 0u) { R(0) = 0xfffffff6u; goto done; }

    pointed_object = RD(R(14));
    R(2) = pointed_object;
    R(3) = RD(R(2) + 40u);
    set_t(a, R(3) == 0u);
    if (R(3) != 0u) { R(0) = 0u; goto done; }

    R(3) = 0x1fu;
    set_t(a, (R(3) & R(6)) == 0u);
    if ((R(3) & R(6)) != 0u) { R(0) = 0xfffffff2u; goto done; }

    R(10) = RD(R(14) + 20u);
    R(11) = 1u;
    R(4) = RD(R(14) + 8u);
    R(3) = RD(R(14) + 16u);
    R(10) += R(4);
    R(4) += R(3);
    set_t(a, (int32_t)R(10) >= (int32_t)R(4));
    R(12) = 0u;
    if ((int32_t)R(10) >= (int32_t)R(4)) {
        WR(R(14) + 24u, R(12));
        goto status_one;
    }

    R(3) = R(13) + R(10);
    set_t(a, (int32_t)R(3) > (int32_t)R(4));
    if ((int32_t)R(3) > (int32_t)R(4)) R(13) = R(4) - R(10);
    set_t(a, R(13) == 0u);
    if (R(13) == 0u) {
        WR(R(14) + 24u, R(12));
        W16(R(14) + 0x4cu, R(11));
        R(0) = R(13);
        goto done;
    }

    WR(pointed_object + 36u, R(11));
    R(0) = 0x4au;
    R(7) = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, R(14) + R(0));
    R(5) = R(13);
    R(3) = RD(pointed_object + 20u);
    R(1) = RD(R(3) + 4u);
    R(4) = R(10);
    a->pr = 0x0c035834u;
    if (!handler || !handler(a)) return 0;
    R(4) = R(0);
    set_t(a, R(4) == 0u);

    if (R(4) == 0u) {
        pointed_object = RD(R(14));
        R(2) = pointed_object;
        WR(pointed_object + 36u, R(12));
        goto status_one;
    }

    pointed_object = RD(R(14));
    R(2) = pointed_object;
    WR(pointed_object + 40u, R(14));
    R(3) = 2u;
    WR(R(14) + 60u, R(4));
    WR(R(14) + 28u, R(13));
    R(0) = 0x4cu;
    W16(R(14) + R(0), R(3));
    R(0) = 0x46u;
    W16(R(14) + 0x46u, R(11));
    R(0) = 0x44u;
    W16(R(14) + R(0), R(11));
    WR(R(14) + 24u, R(12));
    R(3) = RD(R(14));
    pointed_object = R(3);
    WR(pointed_object + 36u, R(12));
    R(0) = R(13);
    goto done;

status_one:
    R(0) = 0x4cu;
    W16(R(14) + 0x4cu, R(11));
    R(0) = R(12);

done:
    a->pr = RD(R(15)); R(15) += 4u;
    R(10) = RD(R(15)); R(15) += 4u;
    R(11) = RD(R(15)); R(15) += 4u;
    R(12) = RD(R(15)); R(15) += 4u;
    R(13) = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
