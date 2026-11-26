#ifndef VF3_NATIVE_STATE_RESOLVE_H
#define VF3_NATIVE_STATE_RESOLVE_H
#include "motion_aim.h"

/* Native port of the fight-state resolver at 0x8C08E68C (generated body:
 * fight_adapters_1.c; the readable spec is src/fight/state_resolve.c, oracle
 * proven 192/192 and 256/256).
 *
 * In: r4 = the output struct, r15 = the entry stack pointer.  The two records
 * are picked from the tables the literal pool names (0x0C08E764 / 0x0C08E768),
 * a handful of words are copied into the output struct and one 3-float vector
 * per record is resolved out of three sources.  The correction helper is
 * 0x8C09553C (the native vf3_native_rot_pair), called through the pool word at
 * 0x0C08E858 / 0x0C08E90C.
 *
 * The literal pool is read from RAM at run time (it is ROM in the image), so a
 * replay has to supply it - the native test loads the 1ST_READ image.  FR width
 * is four (FPSCR.SZ = 0); the FP arithmetic goes through the same FPSCR-rounded
 * wrappers as the other native FP leaves.  Returns 0 when a helper call fails,
 * 1 otherwise, and leaves the guest's return address in pr. */
void vf3_native_state_resolve(vf3_native_aim *a);

#endif