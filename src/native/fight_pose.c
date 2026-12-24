/* Pose transitions for combat, guarding and locomotion. */
#include "fight_internal.h"

#include <stdint.h>

#define RECOVERY_POSE_FRAMES 12u
/* Guard follow-up timing observed in Normal Mode (docs/re/boot_sdl_intro.md).
 * 0x93 plays its ten authored frames, then the guard stance clip (0x6c6/0x6cc)
 * runs two frames and the hold clip (0x6c7/0x6cd) loops at its twenty-frame
 * cycle. Releasing the button lets the current clip finish before idle. */
#define GUARD_ENTRY_FRAMES  10u
#define GUARD_STANCE_FRAMES 2u
#define GUARD_HOLD_FRAMES   20u

static int is_guard_pose(vf3_native_pose_state pose)
{
    return pose == VF3_NATIVE_POSE_GUARD ||
           pose == VF3_NATIVE_POSE_GUARD_ENTRY ||
           pose == VF3_NATIVE_POSE_GUARD_HOLD;
}

static vf3_native_pose_state guard_followup_pose(const vf3_native_fighter *fighter,
                                                 int guarding)
{
    const uint32_t frame = fighter->pose_frame;
    if (guarding) {
        switch (fighter->pose) {
        case VF3_NATIVE_POSE_GUARD:
            return frame + 1u >= GUARD_ENTRY_FRAMES ? VF3_NATIVE_POSE_GUARD_ENTRY
                                                    : VF3_NATIVE_POSE_GUARD;
        case VF3_NATIVE_POSE_GUARD_ENTRY:
            return frame + 1u >= GUARD_STANCE_FRAMES ? VF3_NATIVE_POSE_GUARD_HOLD
                                                     : VF3_NATIVE_POSE_GUARD_ENTRY;
        case VF3_NATIVE_POSE_GUARD_HOLD:
            return VF3_NATIVE_POSE_GUARD_HOLD;
        default:
            return VF3_NATIVE_POSE_GUARD;
        }
    }
    /* Released: let the active guard clip run to the end of its span. */
    switch (fighter->pose) {
    case VF3_NATIVE_POSE_GUARD:
        return frame + 1u >= GUARD_ENTRY_FRAMES ? VF3_NATIVE_POSE_IDLE
                                                : VF3_NATIVE_POSE_GUARD;
    case VF3_NATIVE_POSE_GUARD_ENTRY:
        return frame + 1u >= GUARD_STANCE_FRAMES ? VF3_NATIVE_POSE_IDLE
                                                 : VF3_NATIVE_POSE_GUARD_ENTRY;
    case VF3_NATIVE_POSE_GUARD_HOLD:
        return (frame % GUARD_HOLD_FRAMES) + 1u >= GUARD_HOLD_FRAMES ? VF3_NATIVE_POSE_IDLE
                                                                     : VF3_NATIVE_POSE_GUARD_HOLD;
    default:
        return VF3_NATIVE_POSE_IDLE;
    }
}

void vf3_fight_update_pose(vf3_native_fighter *fighter, vf3_native_pose_state locomotion, int tick)
{
    static const vf3_native_pose_state action_pose[] = {
        VF3_NATIVE_POSE_IDLE, VF3_NATIVE_POSE_PUNCH, VF3_NATIVE_POSE_KICK,
        VF3_NATIVE_POSE_THROW, VF3_NATIVE_POSE_HIT, VF3_NATIVE_POSE_KNOCKOUT,
        VF3_NATIVE_POSE_LAUNCHED
    };
    if (fighter->dashing && fighter->action != VF3_NATIVE_IDLE)
        vf3_fight_end_dash(fighter);
    vf3_native_pose_state pose = action_pose[fighter->action];
    if ((fighter->action == VF3_NATIVE_HIT || fighter->action == VF3_NATIVE_LAUNCHED) &&
        fighter->reaction_pose != VF3_NATIVE_POSE_IDLE)
        pose = fighter->reaction_pose;
    if (pose == VF3_NATIVE_POSE_IDLE) {
        /* Advance the guard follow-up on the main tick only; the second
         * update_pose call (tick 0) syncs reaction poses and must not consume
         * an extra guard clip frame. */
        if (fighter->guarding) {
            pose = tick || !is_guard_pose(fighter->pose)
                ? guard_followup_pose(fighter, 1) : fighter->pose;
        } else if (is_guard_pose(fighter->pose) && locomotion == VF3_NATIVE_POSE_IDLE) {
            pose = tick ? guard_followup_pose(fighter, 0) : fighter->pose;
        }
        if (pose == VF3_NATIVE_POSE_IDLE) {
            if (locomotion != VF3_NATIVE_POSE_IDLE) pose = locomotion;
            else if (fighter->pose == VF3_NATIVE_POSE_HIT ||
                     fighter->pose == VF3_NATIVE_POSE_LAUNCHED ||
                     fighter->pose == VF3_NATIVE_POSE_COUNTER_STAGGER ||
                     fighter->pose == VF3_NATIVE_POSE_COUNTER_FALL ||
                     fighter->pose == VF3_NATIVE_POSE_COUNTER_LOW_FALL ||
                     (fighter->pose == VF3_NATIVE_POSE_RECOVERY &&
                      (!tick || fighter->pose_frame < RECOVERY_POSE_FRAMES - 1u)))
                pose = VF3_NATIVE_POSE_RECOVERY;
        }
    }
    if (fighter->pose != pose) {
        fighter->pose = pose;
        fighter->pose_frame = 0;
    } else if (tick && fighter->pose_frame < UINT32_MAX) {
        ++fighter->pose_frame;
    }
    if (fighter->dashing)
        fighter->pose_frame = fighter->dash_tick - 1u;
    if (tick && fighter->action != VF3_NATIVE_IDLE && fighter->action != VF3_NATIVE_KNOCKOUT)
        fighter->pose_frame = (uint32_t)fighter->action_frame;
    if ((pose == VF3_NATIVE_POSE_STEP_FORWARD || pose == VF3_NATIVE_POSE_STEP_BACK) &&
        fighter->depth_step_direction)
        fighter->pose_frame = fighter->depth_step_frame;
    if (pose < VF3_NATIVE_POSE_ADVANCE || pose > VF3_NATIVE_POSE_STEP_BACK) {
        fighter->stride_x = 0.0f;
        fighter->stride_depth = 0.0f;
        fighter->depth_step_frame = 0;
        fighter->depth_step_direction = 0;
    }
}
