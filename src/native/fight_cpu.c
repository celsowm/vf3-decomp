/* Opponent decisions for single-player fights. */
#include "fight_internal.h"

#include <math.h>

vf3_native_pose_state vf3_fight_step_cpu(vf3_native_fight *fight)
{
    vf3_native_fighter *cpu = &fight->cpu;
    const vf3_native_fighter *player = &fight->player;
    const float horizontal = player->x - cpu->x;
    const float distance = fabsf(horizontal) * fight->preview_units_per_ring_unit;
    const float lane = player->depth - cpu->depth;
    const float preview_lane = lane * fight->preview_units_per_ring_unit;

    cpu->guarding = 0;
    if (!vf3_fight_can_act(cpu)) return VF3_NATIVE_POSE_IDLE;
    if (vf3_fight_attack_blockable(player->action) && !player->action_hit &&
        player->action_frame >= 3 && (unsigned)player->action_frame < vf3_fight_last_active_end(player) &&
        vf3_fight_attack_reaches(player->action, distance, preview_lane) && ((fight->phase_frames / 7u) % 3u) != 0u)
        cpu->guarding = 1;
    if (cpu->guarding) return VF3_NATIVE_POSE_IDLE;

    if (fight->cpu_think_frames) {
        --fight->cpu_think_frames;
        return vf3_fight_move_fighter(fight, cpu, (int)fight->cpu_move - 1, (int)fight->cpu_depth - 1);
    }

    ++fight->phase_frames;
    fight->cpu_think_frames = 3u + (fight->phase_frames % 5u);
    fight->cpu_move = 1u;
    fight->cpu_depth = 1u;
    if (distance > 0.155f || fabsf(preview_lane) > 0.10f) {
        if (distance > 0.155f) fight->cpu_move = horizontal < 0.0f ? 0u : 2u;
        if (lane < -VF3_FIGHT_DEPTH_STEP) fight->cpu_depth = 0u;
        if (lane > VF3_FIGHT_DEPTH_STEP) fight->cpu_depth = 2u;
        return vf3_fight_move_fighter(fight, cpu, (int)fight->cpu_move - 1, (int)fight->cpu_depth - 1);
    } else if (distance < 0.075f && (fight->phase_frames % 4u) == 0u) {
        fight->cpu_move = horizontal < 0.0f ? 2u : 0u;
        return vf3_fight_move_fighter(fight, cpu, (int)fight->cpu_move - 1, 0);
    } else if ((fight->phase_frames % 3u) != 0u) {
        const vf3_native_action action = (fight->phase_frames % 11u) == 0u
            ? VF3_NATIVE_ACTION_THROW
            : (fight->phase_frames % 5u) == 0u
                ? VF3_NATIVE_ACTION_KICK : VF3_NATIVE_ACTION_PUNCH;
        if ((action != VF3_NATIVE_ACTION_THROW || player->action != VF3_NATIVE_LAUNCHED) &&
            vf3_fight_attack_reaches(action, distance, preview_lane))
            vf3_fight_start_attack(cpu, (vf3_native_attack_request){.action = action});
    }
    return VF3_NATIVE_POSE_IDLE;
}
