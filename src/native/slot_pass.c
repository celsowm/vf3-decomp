/* slot_pass.c - SH-4 0x8C0A756C, the scene pass for one slot, natively.
 *
 * r4 = slot index.  Indices at or above the signed halfword limit at
 * 0x0C0A75B2 are ignored, as are empty (0 or -1) slots.  Otherwise the pass
 * runs: the pool at 0x0C0A75EC / 0x0C0A75F4 sets up the pass and the scene,
 * the pool at 0x0C0A75F8 runs the record pass when its bit 0 is set, and the
 * routine tail-transfers through 0x0C0A75FC with r4 = 1.  All four calls are
 * explicit callbacks; r14 and pr are pushed and popped as the guest does.
 *
 * See docs/re/native_slot_pass.md. */
#include "slot_pass.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_LIMIT 0x0c0a75b2u
#define G_SLOTS 0x0c0a75e8u
#define G_SETUP 0x0c0a75ecu
#define G_SCENE 0x0c0a75f0u
#define G_SCENE_CALL 0x0c0a75f4u
#define G_RECORD_CALL 0x0c0a75f8u
#define G_TAIL 0x0c0a75fcu
#define CONT_SETUP 0x0c0a758eu
#define CONT_SCENE 0x0c0a7596u
#define CONT_RECORD 0x0c0a75a2u
#define EMPTY 0xffffffffu

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_slot_pass(vf3_native_aim *a,
                         vf3_native_slot_pass_cb setup,
                         vf3_native_slot_pass_cb scene,
                         vf3_native_slot_pass_cb record,
                         vf3_native_slot_pass_cb tail)
{
    const uint32_t sp = R(15), pr0 = a->pr;
    const int32_t index = (int32_t)R(4);

    WR(sp - 4u, R(14));
    WR(sp - 8u, pr0);
    R(15) = sp - 8u;
    R(3) = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, G_LIMIT);

    set_t(a, index >= (int32_t)R(3));
    if (index >= (int32_t)R(3)) goto leave;

    R(0) = RD(G_SLOTS);
    R(14) = (uint32_t)index << 2;
    R(14) = RD(R(14) + R(0));
    set_t(a, R(14) == 0u);
    if (R(14) == 0u) goto leave;

    R(0) = R(14);
    set_t(a, R(0) == EMPTY);
    if (R(0) == EMPTY) goto leave;

    const uint32_t rec = R(14);
    R(3) = RD(G_SETUP);
    a->pr = CONT_SETUP;
    R(4) = 0u;                             /* the jsr delay slot */
    if (!setup || !setup(a)) return 0;

    R(2) = RD(G_SCENE_CALL);
    R(4) = RD(G_SCENE);
    a->pr = CONT_SCENE;
    if (!scene || !scene(a)) return 0;

    R(14) = rec;
    R(0) = RD(rec + 4u);
    set_t(a, (R(0) & 1u) == 0u);
    if ((R(0) & 1u) == 0u) goto cont_record;
    R(2) = RD(G_RECORD_CALL);
    a->pr = CONT_RECORD;
    R(4) = rec;                            /* the jsr delay slot */
    if (!record || !record(a)) return 0;

cont_record:
    a->pr = RD(R(15)); R(15) += 4u;
    R(2) = RD(G_TAIL);
    R(4) = 1u;
    R(14) = RD(R(15)); R(15) += 4u;
    a->pr = pr0;
    if (!tail || !tail(a)) return 0;
    return 1;

leave:
    a->pr = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
