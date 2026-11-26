#ifndef VF3_NATIVE_STATE_ROTATE_H
#define VF3_NATIVE_STATE_ROTATE_H
#include "motion_aim.h"

/* Native port of the fighter-vector rotator at 0x8C06DEC6.  Authority: the
 * generated body (fight_adapters_0 carrier), not the readable draft in
 * src/fight/state_rotate.c, which disagrees with it (docs/re/native_state_rotate.md).
 *
 * Contract: r14 is the struct pointer read from the global at 0x0C06DFCC.  The
 * turned vector (struct +0x100) is rotated by the angle at +30 through the native
 * rotation helper (vf3_native_rot_pair) on a two-float frame of (0.0, -1.0); the
 * results are written to the struct at +984/+988 (sum with the vector) and at
 * +968..+980 (the normalised pair), the layout chosen by the sign test.
 * Saved: r14 (sp0-4), fr15 (sp0-8), fr14 (sp0-12), r16 (sp0-16). */
void vf3_native_state_rotate(vf3_native_aim *a);

#endif
