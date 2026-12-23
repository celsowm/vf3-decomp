#ifndef VF3_NATIVE_MOTION_ADVANCE_H
#define VF3_NATIVE_MOTION_ADVANCE_H

/* A fighter's motion from one update to the next: the frame counter
 * (0x8C0A99A6), what happens past the last frame (0x8C0AE0EC) and the fields
 * changed around an install (0x8C0AD178). */
#include "motion_phase.h"

/* Advance the frame by the rate.  Call it only while flags0 has 0x01000000,
 * which the guest sets at the end of a fighter's first update. */
void vf3_motion_advance(vf3_motion_state *m);

typedef enum {
    VF3_MOTION_PLAY,   /* still inside the motion: run its phase and script */
    VF3_MOTION_REPEAT, /* back at frame 1: rewind the script, then run it */
    VF3_MOTION_CHANGE, /* install *motion, then run its phase and script */
    VF3_MOTION_HOLD    /* past the end with nothing next: run neither */
} vf3_motion_action;

/* choice is the global word at *(0x0C29BCC4 + 20), slot the fighter's byte +4;
 * both only matter for a motion that picks its successor. */
vf3_motion_action vf3_motion_next(vf3_motion_state *m, unsigned slot,
                                  uint32_t choice, uint16_t opponent_motion,
                                  uint16_t *motion);

/* A change of motion is vf3_motion_begin, then vf3_motion_install for the id in
 * m->motion, then vf3_motion_begun.  A motion id may carry the flags 0x8000,
 * 0x4000 and 0x2000 above the 13-bit id.  begin returns nonzero when the guest
 * also moves the fighter to its animation root (+0x430/+0x438), which is left
 * to the caller, as is the height step (+0x1A68) it always adds.  Id 0 has no
 * record: skip the other two calls. */
int vf3_motion_begin(vf3_motion_state *m, uint16_t motion);
void vf3_motion_begun(vf3_motion_state *m, uint16_t motion, int moved);

#endif
