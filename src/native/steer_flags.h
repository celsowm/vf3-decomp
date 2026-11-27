#ifndef VF3_NATIVE_STEER_FLAGS_H
#define VF3_NATIVE_STEER_FLAGS_H
#include "motion_aim.h"

/* Native port of the per-frame steering-input builder at 0x8C0C6770
 * (generated body: fight_adapters_2.c; readable spec src/fight/steer_flags.c).
 *
 * In: r4 = the fighter record (r14), r5 = the second record.  It refreshes the
 * 28 ring angles from the boundary list, folds in the clearance flags and the
 * turn-rate words, and writes the three direction masks and the contact normal.
 *
 * The three helpers are all native leaves: 0x8C068E0E (vf3_native_terrain_height,
 * atan2 of x,-z), 0x8C069624 (vf3_native_atan_table, the angle difference) and
 * 0x8C06911C (vf3_native_terrain_probe_flip).  FR width is four (FPSCR.SZ = 0);
 * the FP arithmetic is FPSCR-rounded. */
void vf3_native_steer_flags(vf3_native_aim *a);

#endif