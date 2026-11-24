/* fight_tick_driver.c - SH-4 0x8C055BE0, the per-object submit driver,
 * natively.
 *
 * It clears the header mode flag, runs the fixed helper sequence (matrix
 * select, GBR prepare, a two-float step, the GBR helper, matrix pop), then
 * raises the GBR flag around the submit walk, copies two GBR words and clears
 * the flag.  All seven calls are explicit callbacks; the GBR is a->gbr.
 *
 * See docs/re/native_fight_tick_driver.md. */
#include "fight_tick_driver.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_MODE 0x0c055c60u
#define G_SELECT 0x0c055d24u
#define G_FLOAT_STEP 0x0c055d2cu
#define G_CELL_A 0x0c055d34u
#define G_CELL_B 0x0c055d38u
#define G_POP 0x0c055d28u
#define G_SUBMIT 0x0c055c64u

int vf3_native_fight_tick_driver(vf3_native_aim *a,
                                 vf3_native_tick_cb select,
                                 vf3_native_tick_cb prepare,
                                 vf3_native_tick_cb float_step,
                                 vf3_native_tick_cb gbr_helper,
                                 vf3_native_tick_cb pop,
                                 vf3_native_tick_cb submit)
{
    const uint32_t sp = R(15), pr0 = a->pr, gbr = a->gbr, f = sp - 48u;
    const uint32_t obj = R(4);

    WR(RD(G_MODE), 0u);
    for (unsigned i = 0; i < 4; ++i)
        WR(sp - 4u * (i + 1u), vf3_aim_ubits(a->fr[15 - i]));
    for (unsigned i = 0; i < 7; ++i)
        WR(sp - 16u - 4u * (i + 1u), R(14 - (int)i));
    WR(sp - 48u, pr0);
    R(15) = f;
    R(14) = obj;

    a->pr = 0x0c055c06u;
    R(4) = 0u;
    if (!select || !select(a)) return 0;

    R(0) = RD(gbr + 20u);
    a->pr = 0x0c055c0cu;
    if (!prepare || !prepare(a)) return 0;

    R(3) = RD(G_FLOAT_STEP);
    a->fr[4] = vf3_aim_fbits(RD(RD(G_CELL_A)));
    a->fr[5] = vf3_aim_fbits(RD(RD(G_CELL_B)));
    a->pr = 0x0c055c1au;
    if (!float_step || !float_step(a)) return 0;

    R(4) = RD(obj + 4u);
    R(5) = RD(gbr + 44u);
    R(7) = obj;
    R(6) = RD(obj + 8u);
    a->pr = 0x0c055c28u;
    if (!gbr_helper || !gbr_helper(a)) return 0;

    R(3) = RD(G_POP);
    R(4) = 1u;
    a->pr = 0x0c055c2eu;
    if (!pop || !pop(a)) return 0;

    R(4) = obj;
    R(0) = 1u;
    R(1) = RD(G_SUBMIT);
    WR(gbr + 68u, 1u);
    a->pr = 0x0c055c38u;
    if (!submit || !submit(a)) return 0;

    WR(gbr + 44u, RD(gbr + 48u));
    WR(gbr + 56u, RD(gbr + 60u));
    R(0) = 0u;
    WR(gbr + 68u, 0u);

    for (unsigned i = 0; i < 7; ++i) R(14 - (int)i) = RD(sp - 16u - 4u * (i + 1u));
    for (unsigned i = 0; i < 4; ++i) a->fr[15 - i] = vf3_aim_fbits(RD(sp - 4u * (i + 1u)));
    R(15) = sp;
    a->pr = pr0;
    return 1;
}
