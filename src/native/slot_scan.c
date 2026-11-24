/* slot_scan.c - SH-4 0x8C0CC4DC, the object slot scan, natively.
 *
 * r4 = object.  The slot count is its word at +52, the slots start at the
 * offset held (as a signed halfword) by the pool at 0x0C0CC540, and each slot
 * is 32 bytes.  A zero count returns at once; otherwise two setup calls run
 * and each active slot (halfword at +26, bit 0) is handed to two handlers
 * before the closing tail transfer.  All five calls are explicit callbacks.
 *
 * See docs/re/native_slot_scan.md. */
#include "slot_scan.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_OFFSET 0x0c0cc540u
#define G_SETUP1 0x0c0cc54cu
#define G_SETUP2 0x0c0cc550u
#define G_SLOT_HANDLER 0x0c0cc554u
#define G_ARG_HANDLER 0x0c0cc558u
#define G_TAIL 0x0c0cc55cu
#define CONT_SETUP1 0x0c0cc4fau
#define CONT_SETUP2 0x0c0cc500u
#define CONT_SLOT 0x0c0cc512u
#define CONT_ARG 0x0c0cc518u
#define SLOT_SIZE 32u
#define ACTIVE 26u
#define ARG 28u

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_slot_scan(vf3_native_aim *a,
                         vf3_native_slot_scan_cb setup1,
                         vf3_native_slot_scan_cb setup2,
                         vf3_native_slot_scan_cb slot_handler,
                         vf3_native_slot_scan_cb arg_handler,
                         vf3_native_slot_scan_cb tail)
{
    const uint32_t sp = R(15), pr0 = a->pr;
    uint32_t count;

    WR(sp - 4u, R(14)); WR(sp - 8u, R(13));
    WR(sp - 12u, R(12)); WR(sp - 16u, R(11));
    WR(sp - 20u, R(10)); WR(sp - 24u, pr0);
    R(15) = sp - 24u;

    R(5) = R(4);
    count = RD(R(5) + 52u);
    R(14) = (uint32_t)((int32_t)R(4) +
                       (int32_t)(int16_t)vf3_aim_h16(a, G_OFFSET));
    set_t(a, count == 0u);
    if (count == 0u) goto leave;

    R(2) = RD(G_SETUP1);
    a->pr = CONT_SETUP1;
    R(4) = 0u;
    if (!setup1 || !setup1(a)) return 0;
    R(3) = RD(G_SETUP2);
    a->pr = CONT_SETUP2;
    if (!setup2 || !setup2(a)) return 0;

    R(11) = RD(G_ARG_HANDLER);
    R(10) = RD(G_SLOT_HANDLER);
    R(12) = 1u;
    for (;;) {
        R(0) = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, R(14) + ACTIVE);
        set_t(a, (R(0) & R(12)) == 0u);
        if ((R(0) & R(12)) != 0u) {
            a->pr = CONT_SLOT;
            R(4) = R(14);
            if (!slot_handler || !slot_handler(a)) return 0;
            R(0) = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, R(14) + ARG);
            a->pr = CONT_ARG;
            R(4) = R(0);
            if (!arg_handler || !arg_handler(a)) return 0;
        }
        count -= 1u;
        R(14) += SLOT_SIZE;
        set_t(a, count == 0u);
        if (count == 0u) break;
    }

    a->pr = RD(R(15)); R(15) += 4u;
    R(2) = RD(G_TAIL);
    R(4) = 1u;
    R(10) = RD(R(15)); R(15) += 4u;
    R(11) = RD(R(15)); R(15) += 4u;
    R(12) = RD(R(15)); R(15) += 4u;
    R(13) = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    a->pr = pr0;
    if (!tail || !tail(a)) return 0;
    return 1;

leave:
    a->pr = RD(R(15)); R(15) += 4u;
    R(10) = RD(R(15)); R(15) += 4u;
    R(11) = RD(R(15)); R(15) += 4u;
    R(12) = RD(R(15)); R(15) += 4u;
    R(13) = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
