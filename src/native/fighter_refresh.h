/* fighter_refresh.h - native port of the per-frame fighter slot refresh (0x8C0B1550).
 *
 * See fighter_refresh.c and docs/re/native_fighter_refresh.md. */
#ifndef VF3_NATIVE_FIGHTER_REFRESH_H
#define VF3_NATIVE_FIGHTER_REFRESH_H
#include "motion_aim.h"

/* Run 0x8C0B1550.  In: r4 = flag word pointer, r5 = fighter record.  The gate
 * 0x8C0C6742 is inlined (the active word at 0x0C29B864 + 0x1CC); when it is
 * zero the routine leaves immediately.  The main body (modes, the 18 attach
 * slots, the 15 effect slots, the non-native 0x8C091C20 / 0x8C0B1xxx helpers)
 * is not modelled - the active-word non-zero path fails closed. */
int vf3_native_fighter_refresh(vf3_native_aim *a);

#endif