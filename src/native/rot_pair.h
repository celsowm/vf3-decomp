#ifndef VF3_NATIVE_ROT_PAIR_H
#define VF3_NATIVE_ROT_PAIR_H
#include "motion_aim.h"

/* Native port of the 2D rotation helper at 0x8C09553C (generated bodies:
 * the away_batch* carriers; there is no readable port of this entry).
 *
 * Contract: r4 = angle (the low 16 bits are sign-extended), r5 = pointer to
 * float A, r6 = pointer to float B, r16 = return address.  It rotates the pair
 * by the sine and cosine of the angle and writes  A' = cos*A + sin*B  to *r5
 * and  B' = cos*B - sin*A  to *r6.  Returns through r16 with r15 restored. */
void vf3_native_rot_pair(vf3_native_aim *a);

#endif
