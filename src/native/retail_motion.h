#ifndef VF3_NATIVE_RETAIL_MOTION_H
#define VF3_NATIVE_RETAIL_MOTION_H

/* The retail motion a port fighter is running: its id, frame and flag words,
 * kept the way the guest keeps them (motion_install.h, motion_advance.h,
 * motion_phase.h, motion_script.h).  The CPU AI reads these.
 *
 * Which motion starts when is still the port's choice.  Hits, movement and the
 * other writers of these words are not modelled. */

#include "motion_advance.h"
#include "mt.h"

#include <stddef.h>

typedef struct {
    vf3_motion_state state;
    const uint8_t *mothead;
    size_t mothead_size;
    const MtFile *motions;       /* for the length of each motion */
    size_t script, script_start; /* offsets in mothead; zero when none */
    unsigned slot;               /* 0 or 1 */
    unsigned unported;           /* script passes cut short by a missing command */
    uint16_t clip;               /* what the port last asked for */
    int pose;
    uint32_t pose_frame;
} vf3_retail_motion;

void vf3_retail_motion_init(vf3_retail_motion *r, const uint8_t *mothead,
                            size_t mothead_size, const MtFile *motions,
                            unsigned slot);

/* Start a motion and run its first frame.  Returns 0 when the motion has no
 * record or animation; the state is then left without a script. */
int vf3_retail_motion_start(vf3_retail_motion *r, uint16_t motion);

/* One fighter update: the next frame, the end of the motion, the script. */
void vf3_retail_motion_tick(vf3_retail_motion *r, uint16_t opponent_motion);

/* Keep step with the port: restart when it shows another clip or starts one
 * again, advance when its own frame advances, and hold while it holds. */
void vf3_retail_motion_follow(vf3_retail_motion *r, int pose, uint32_t pose_frame,
                              uint16_t clip, uint16_t opponent_motion);

#endif
