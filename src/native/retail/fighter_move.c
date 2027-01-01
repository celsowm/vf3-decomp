/* Where the body goes: gravity, friction, the turn to the opponent, walls. */
#include "fighter_core.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

/* The body leaves the ground: from now on its root is where the hips are. */
void leave_ground(vf3_retail *g, uint32_t f, uint32_t *flags)
{
    uint32_t state = u32(g, f);
    if (!(state & S_AIRBORNE)) {
        w32(g, f + F_Y, u32(g, f + F_HIPS_Y));
        if (!(u8(g, f + F_JUMP_FLAGS) & 1u)) {
            w32(g, f + F_X, u32(g, f + F_HIPS));
            w32(g, f + F_Z, u32(g, f + F_HIPS_Z));
        }
    }
    w32(g, f, state | S_AIRBORNE | S_RISING);
    *flags |= M_JUMP;
}

void touch_ground(vf3_retail *g, uint32_t f, uint32_t *flags)
{
    if (!(u32(g, f) & S_AIRBORNE)) return;
    if (!(u8(g, f + F_JUMP_FLAGS) & 1u)) {
        float x = f32(g, f + 0x1D04u), z = f32(g, f + 0x1D0Cu);
        turn_pair(u16(g, f + F_ANGLE), &x, &z);
        wf(g, f + F_X, f32(g, f + F_X) - x);
        wf(g, f + F_Z, f32(g, f + F_Z) - z);
    }
    wf(g, f + 0x1D08u, f32(g, f + F_HIPS_Y) - f32(g, f + F_Y));
    clear32(g, f, S_AIRBORNE);
    *flags &= ~M_JUMP;
}
