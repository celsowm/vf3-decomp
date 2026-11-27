/* record_sweep.h - native port of the motion-segment record sweep (0x8C0927E6).
 *
 * See record_sweep.c and docs/re/native_record_sweep.md. */
#ifndef VF3_NATIVE_RECORD_SWEEP_H
#define VF3_NATIVE_RECORD_SWEEP_H
#include "motion_aim.h"

/* Run 0x8C0927E6.  In: r4 = owner record, r5 = second record, r6 = first
 * segment, r7 = stored at f+12; the segment budget is the caller's stack arg at
 * sp+8.  The nine per-segment helpers (0x8C093xxx) are not modelled - the
 * fixture keeps every segment's flags without bits 1/2, so the walk takes the
 * store-flags path and none is reached. */
int vf3_native_record_sweep(vf3_native_aim *a);

#endif