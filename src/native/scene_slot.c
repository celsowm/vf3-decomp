/* scene_slot.c - SH-4 0x8C0A7750, the slot call sequencer, natively.
 *
 * It keeps its argument in a one-word frame below the pushed pr and makes
 * four calls: the pass setup (0x8C03C4F0), a second setup from the pool at
 * 0x0C0A7844, the slot hook (0x8C0A7662) with the frame word, and a tail
 * transfer through the pool at 0x0C0A7840 with r4 = 1.  The router serves
 * away_batch14_adapter, whose continuations carry the mirror of the run.
 * See docs/re/native_scene_slot.md. */
#include "scene_slot.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_SETUP 0x0c0a7824u
#define G_SECOND 0x0c0a7844u
#define G_TAIL 0x0c0a7840u
#define CONT_SETUP 0x0c0a775cu
#define CONT_SECOND 0x0c0a7762u
#define CONT_HOOK 0x0c0a7766u

int vf3_native_scene_slot(vf3_native_aim *a,
                          vf3_native_scene_slot_cb setup,
                          vf3_native_scene_slot_cb second,
                          vf3_native_scene_slot_cb hook,
                          vf3_native_scene_slot_cb tail)
{
    const uint32_t sp = R(15), pr0 = a->pr;
    const uint32_t f = sp - 8u;

    WR(sp - 4u, pr0);
    R(15) = f;
    WR(f, R(4));

    R(3) = RD(G_SETUP);
    a->pr = CONT_SETUP;
    R(4) = 0u;                             /* the jsr delay slot */
    if (!setup || !setup(a)) return 0;

    R(2) = RD(G_SECOND);
    a->pr = CONT_SECOND;
    if (!second || !second(a)) return 0;

    a->pr = CONT_HOOK;
    R(4) = RD(f);                          /* the jsr delay slot */
    if (!hook || !hook(a)) return 0;

    R(2) = RD(G_TAIL);
    R(15) += 4u;
    R(4) = 1u;
    a->pr = RD(R(15)); R(15) += 4u;
    if (!tail || !tail(a)) return 0;
    return 1;
}
