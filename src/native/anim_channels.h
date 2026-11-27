/* anim_channels.h - native port of the 63-channel animation sampler (0x8C09D670).
 *
 * See anim_channels.c and docs/re/native_anim_channels.md. */
#ifndef VF3_NATIVE_ANIM_CHANNELS_H
#define VF3_NATIVE_ANIM_CHANNELS_H
#include "motion_aim.h"

/* Run 0x8C09D670.  In: r4 = animation object, r5 -> the output-float cursor
 * cell, r6 = time (1/256 units).  The only reachable helper is FINISH
 * 0x8C09D408 (vf3_native_negate_run); the wide 16-bit-key copy (0x8C09D838) is
 * a tail-call taken only when the frame length exceeds 255 and is not modelled
 * (the captured fights never reach it). */
void vf3_native_anim_channels(vf3_native_aim *a);

#endif