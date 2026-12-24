#ifndef VF3_NATIVE_FIGHT_PUSH_H
#define VF3_NATIVE_FIGHT_PUSH_H

/* The retail body push-apart (body_push.h) applied to the port's fighters. */

#include "body_push.h"
#include "fight.h"
#include "motion_phase.h"

#include <stddef.h>

typedef struct {
    vf3_body body[2];
    vf3_push_contact contact; /* the direction is kept while the bodies touch */
    int primed;               /* body[].now holds the previous frame */
} vf3_fight_push;

/* One frame: points are each fighter's 28 pose points and center the hips,
 * both in scene units, state the retail motion flags.  Moves the two
 * fighters apart.  Returns nonzero if image is too short. */
int vf3_fight_push_step(vf3_fight_push *push, const void *image, size_t image_size,
                        vf3_native_fight *fight,
                        const float points[2][VF3_BODY_POINTS][3],
                        const float center[2][3],
                        const vf3_motion_state *const state[2]);

#endif
