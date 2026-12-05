/* display_list.h - native port of the model display-list walker (0x8C048260).
 *
 * See display_list.c and docs/re/native_display_list.md. */
#ifndef VF3_NATIVE_DISPLAY_LIST_H
#define VF3_NATIVE_DISPLAY_LIST_H

#include "motion_aim.h"

/* Run 0x8C048260 on the `vf3_native_aim` context: r4 = the display list,
 * r5 = the light block.  Strip transformers (and the -2/-3 node handlers) are
 * reached through a->call; a target the hook does not map makes the walk fail
 * closed (returns 0).  Returns 1 when the walk ends normally, 0 when it stops
 * early (rejected FPSCR, an unmapped call, or a guest call that failed). */
int vf3_native_display_list(vf3_native_aim *a);
/* Transform a four-component vector using the walker's FTRV semantics. */
void vf3_native_display_transform(vf3_native_aim *a, const float input[4], float output[4]);

#endif /* VF3_NATIVE_DISPLAY_LIST_H */
