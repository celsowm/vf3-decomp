/* wall_flags.h - native port of the ring-boundary contact classifier (0x8C0CAB30).
 *
 * See wall_flags.c and docs/re/native_wall_flags.md. */
#ifndef VF3_NATIVE_WALL_FLAGS_H
#define VF3_NATIVE_WALL_FLAGS_H
#include "motion_aim.h"

/* Run 0x8C0CAB30.  In: r4 = fighter record.  The helpers ring_probe /
 * range_flag / wall_band / count_leading / div_s32 are native leaves; the
 * depth scan's NEAR_FN (0x8C06E8A2) is not modelled (the entry fails closed on
 * the type-1 path that reaches it). */
int vf3_native_wall_flags(vf3_native_aim *a);

#endif