#include "retail_motion.h"

#include "motion_header.h"
#include "motion_install.h"
#include "motion_script.h"

#include <string.h>

void vf3_retail_motion_init(vf3_retail_motion *r, const uint8_t *mothead,
                            size_t mothead_size, const MtFile *motions,
                            unsigned slot)
{
    memset(r, 0, sizeof *r);
    r->mothead = mothead;
    r->mothead_size = mothead_size;
    r->motions = motions;
    r->slot = slot;
    r->state.rate = 0x100u;
}

/* The globals at 0x0C29B864 and 0x0C29B868 are taken as zero. */
static void run_pass(vf3_retail_motion *r)
{
    uint32_t flags = r->state.flags72;

    vf3_motion_phase(&r->state, &flags);
    if (r->script) {
        size_t stop = 0;
        const vf3_script_result result = vf3_motion_script_run(&r->state,
            r->mothead + r->script, r->mothead_size - r->script, &flags, &stop);
        r->script += stop;
        if (result == VF3_SCRIPT_UNPORTED)
            ++r->unported;
    }
    (void)vf3_motion_script_end(&r->state, flags, 0, 0);
}

static int change(vf3_retail_motion *r, uint16_t motion)
{
    const int moved = vf3_motion_begin(&r->state, motion);
    const unsigned id = r->state.motion;
    vf3_motion_header header;
    MtMotionView view;

    r->script = r->script_start = 0;
    if (!id)
        return 0;
    if (!vf3_motion_header_read(r->mothead, r->mothead_size, (uint16_t)id, 0, &header) ||
        mt_motion_view(r->motions, id, &view) != 0)
        return 0;
    const size_t record = header.script - 12u;
    const size_t first = vf3_motion_install(&r->state, r->mothead + record,
        r->mothead_size - record, id, view.initial_cycle, 0);
    if (first)
        r->script = r->script_start = record + first;
    vf3_motion_begun(&r->state, motion, moved);
    return first != 0;
}

int vf3_retail_motion_start(vf3_retail_motion *r, uint16_t motion)
{
    const int installed = change(r, motion);

    if (r->state.motion)
        run_pass(r);
    r->state.flags0 |= UINT32_C(0x01000000); /* first update done */
    return installed;
}

void vf3_retail_motion_tick(vf3_retail_motion *r, uint16_t opponent_motion)
{
    uint16_t next = 0;

    if (!r->state.motion)
        return;
    if (r->state.flags0 & UINT32_C(0x01000000))
        vf3_motion_advance(&r->state);
    /* The global word that varies the choice of successor is taken as zero. */
    switch (vf3_motion_next(&r->state, r->slot, 0, opponent_motion, &next)) {
    case VF3_MOTION_HOLD:
        return;
    case VF3_MOTION_REPEAT:
        r->script = r->script_start;
        break;
    case VF3_MOTION_CHANGE:
        (void)change(r, next);
        break;
    case VF3_MOTION_PLAY:
        break;
    }
    run_pass(r);
}

void vf3_retail_motion_follow(vf3_retail_motion *r, int pose, uint32_t pose_frame,
                              uint16_t clip, uint16_t opponent_motion)
{
    if (clip != r->clip || pose != r->pose || pose_frame < r->pose_frame) {
        r->clip = clip;
        r->pose = pose;
        (void)vf3_retail_motion_start(r, clip);
    } else if (pose_frame != r->pose_frame) {
        vf3_retail_motion_tick(r, opponent_motion);
    }
    r->pose_frame = pose_frame;
}
