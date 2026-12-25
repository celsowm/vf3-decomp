/* Ground movement, facing and fighter spacing. */
#include "fight_internal.h"

#include "collision.h"

#include <math.h>

#define WALK_SPEED 0.0052f

static float clampf(float value, float low, float high)
{
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

void vf3_fight_update_facing(vf3_native_fight *fight)
{
    if (fight->cpu.x == fight->player.x) return;
    const int facing = fight->cpu.x < fight->player.x ? -1 : 1;
    if (vf3_fight_can_act(&fight->player)) fight->player.facing = facing;
    if (vf3_fight_can_act(&fight->cpu)) fight->cpu.facing = -facing;
}

vf3_native_pose_state vf3_fight_move_fighter(const vf3_native_fight *fight,
    vf3_native_fighter *fighter, int direction, int depth_direction)
{
    if (!vf3_fight_can_act(fighter) || !(direction || depth_direction))
        return VF3_NATIVE_POSE_IDLE;
    const vf3_native_pose_state horizontal = direction * fighter->facing > 0
        ? VF3_NATIVE_POSE_ADVANCE : VF3_NATIVE_POSE_RETREAT;
    const vf3_native_pose_state lateral = depth_direction > 0
        ? VF3_NATIVE_POSE_STEP_FORWARD : VF3_NATIVE_POSE_STEP_BACK;
    const vf3_native_pose_state pose = direction ? horizontal : lateral;
    float dx = WALK_SPEED, dz = VF3_FIGHT_DEPTH_STEP;
    unsigned period_x = 0, period_depth = 0;
    uint32_t frame = 0;
    if (fight->step_distance) {
        frame = fighter->pose == pose && fighter->pose_frame < UINT32_MAX
            ? fighter->pose_frame + 1u : 0u;
        if (!frame)
            fighter->stride_x = 0.0f;
        if (direction)
            dx = fight->step_distance(fight->step_distance_context, fighter,
                    horizontal, frame, &period_x) / VF3_NATIVE_RING_SCENE_WIDTH;
        fighter->depth_step_frame = depth_direction && depth_direction == fighter->depth_step_direction &&
                fighter->depth_step_frame < UINT32_MAX ? fighter->depth_step_frame + 1u : 0u;
        fighter->depth_step_direction = depth_direction;
        if (!fighter->depth_step_frame)
            fighter->stride_depth = 0.0f;
        if (depth_direction)
            dz = fight->step_distance(fight->step_distance_context, fighter,
                    lateral, fighter->depth_step_frame, &period_depth) / VF3_NATIVE_RING_SCENE_DEPTH;
    }
    const float old_x = fighter->x, old_depth = fighter->depth;
    fighter->x = clampf(fighter->x + (float)direction * dx,
                        VF3_NATIVE_RING_LEFT, VF3_NATIVE_RING_RIGHT);
    fighter->depth = clampf(fighter->depth + (float)depth_direction * dz,
                            VF3_NATIVE_RING_REAR, VF3_NATIVE_RING_FRONT);
    fighter->stride_x = period_x && frame % period_x
        ? fighter->stride_x + (fighter->x - old_x) : 0.0f;
    fighter->stride_depth = period_depth && fighter->depth_step_frame % period_depth
        ? fighter->stride_depth + (fighter->depth - old_depth) : 0.0f;
    return pose;
}

void vf3_fight_end_dash(vf3_native_fighter *fighter)
{
    if (!fighter->dashing) return;
    if (fighter->active_preview_motion == fighter->dashing->motion)
        fighter->active_preview_motion = NULL;
    fighter->dashing = NULL;
    fighter->dash_tick = 0;
}

bool vf3_fight_step_dash(const vf3_native_fight *fight, vf3_native_fighter *fighter,
    int horizontal, vf3_native_pose_state *pose)
{
    const bool tapped = horizontal && horizontal != fighter->held_direction;
    fighter->held_direction = horizontal;
    if (fighter->tap_age <= VF3_NATIVE_DASH_TAP_TICKS) ++fighter->tap_age;

    if (fighter->dashing && (!vf3_fight_can_act(fighter) || fighter->guarding ||
                             fighter->dash_tick >= fighter->dashing->ticks))
        vf3_fight_end_dash(fighter);
    if (tapped) {
        const bool twice = horizontal == fighter->tap_direction &&
                           fighter->tap_age <= VF3_NATIVE_DASH_TAP_TICKS;
        fighter->tap_direction = horizontal;
        fighter->tap_age = 0;
        if (twice && !fighter->dashing && fighter->dashes && !fighter->guarding &&
            vf3_fight_can_act(fighter)) {
            const vf3_native_fighter *other = fighter == &fight->player ? &fight->cpu : &fight->player;
            const float dx = (other->x - fighter->x) * VF3_NATIVE_RING_SCENE_WIDTH;
            const float dz = (other->depth - fighter->depth) * VF3_NATIVE_RING_SCENE_DEPTH;
            const float length = hypotf(dx, dz);
            fighter->dashing = &fighter->dashes[horizontal > 0 ? VF3_NATIVE_DASH_FORWARD
                                                              : VF3_NATIVE_DASH_BACK];
            fighter->dash_x = length > 0.0f ? dx / length : (float)fighter->facing;
            fighter->dash_depth = length > 0.0f ? dz / length : 0.0f;
            fighter->dash_tick = 0;
            fighter->tap_direction = 0;
            if (!fighter->dashing->motion || !fighter->dashing->ticks)
                fighter->dashing = NULL;
        }
    }
    if (!fighter->dashing) return false;

    const unsigned tick = fighter->dash_tick++;
    const float travel = fighter->dashing->travel[tick] -
                         (tick ? fighter->dashing->travel[tick - 1u] : 0.0f);
    fighter->x = clampf(fighter->x + fighter->dash_x * travel / VF3_NATIVE_RING_SCENE_WIDTH,
                        VF3_NATIVE_RING_LEFT, VF3_NATIVE_RING_RIGHT);
    fighter->depth = clampf(fighter->depth +
                                fighter->dash_depth * travel / VF3_NATIVE_RING_SCENE_DEPTH,
                            VF3_NATIVE_RING_REAR, VF3_NATIVE_RING_FRONT);
    fighter->stride_x = fighter->stride_depth = 0.0f;
    fighter->depth_step_direction = 0;
    fighter->active_preview_motion = fighter->dashing->motion;
    fighter->clip_start = 0;
    *pose = fighter->dashing == &fighter->dashes[VF3_NATIVE_DASH_FORWARD]
        ? VF3_NATIVE_POSE_ADVANCE : VF3_NATIVE_POSE_RETREAT;
    return true;
}

/* Retail adds the clip's root channel to the fighter, so a strike closes
 * distance (docs/re/cpu_ai_recon.md).  Preview limits: only along the facing
 * axis, and held inside the ring as walking is. */
void vf3_fight_travel_attack(const vf3_native_fight *fight, vf3_native_fighter *fighter)
{
    const bool reacting = fighter->reaction_travels &&
        (fighter->action == VF3_NATIVE_HIT || fighter->action == VF3_NATIVE_LAUNCHED);
    if (reacting) {
        fighter->x = clampf(fighter->x + fighter->slide_x,
                            VF3_NATIVE_RING_LEFT, VF3_NATIVE_RING_RIGHT);
        fighter->depth = clampf(fighter->depth + fighter->slide_depth,
                                VF3_NATIVE_RING_REAR, VF3_NATIVE_RING_FRONT);
        fighter->slide_x *= 2.0f / 3.0f;
        fighter->slide_depth *= 2.0f / 3.0f;
    }
    if (!fight->attack_travel || (!reacting && fighter->action != VF3_NATIVE_ACTION_PUNCH &&
                                  fighter->action != VF3_NATIVE_ACTION_KICK))
        return;
    const float forward = fight->attack_travel(fight->attack_travel_context, fighter);
    fighter->x = clampf(fighter->x + (float)fighter->facing * forward / VF3_NATIVE_RING_SCENE_WIDTH,
                        VF3_NATIVE_RING_LEFT, VF3_NATIVE_RING_RIGHT);
}

void vf3_fight_separate_grounded_fighters(vf3_native_fight *fight)
{
    vf3_native_fighter *player = &fight->player, *cpu = &fight->cpu;
    if (player->action == VF3_NATIVE_LAUNCHED || cpu->action == VF3_NATIVE_LAUNCHED ||
        player->throw_path || cpu->throw_path)
        return;
    const float dx = (cpu->x - player->x) * VF3_NATIVE_RING_SCENE_WIDTH;
    const float dz = (cpu->depth - player->depth) * VF3_NATIVE_RING_SCENE_DEPTH;
    const float diameter = vf3_native_capsule_radius(player->fighter_kind, 0) +
                           vf3_native_capsule_radius(cpu->fighter_kind, 0);
    const float dy = fight->ground_height
        ? fight->ground_height(fight->ground_height_context, cpu) -
          fight->ground_height(fight->ground_height_context, player)
        : 0.0f;
    /* The minimum spacing in the X/Z plane shrinks when the actors stand
     * at different floor heights. Corrections still lie in the ground plane. */
    const float minimum_squared = diameter * diameter - dy * dy;
    if (minimum_squared <= dx * dx + dz * dz)
        return;
    const float distance = sqrtf(dx * dx + dz * dz);
    const float correction = sqrtf(minimum_squared) - distance;
    const float push_x = (distance > 0.0f ? dx / distance : (float)player->facing) *
                         correction / VF3_NATIVE_RING_SCENE_WIDTH;
    const float push_z = (distance > 0.0f ? dz / distance : 0.0f) *
                         correction / VF3_NATIVE_RING_SCENE_DEPTH;
    /* Clamp the pair's center to fit the separation inside the arena. */
    const float half_x = 0.5f * fabsf((cpu->x - player->x) + push_x);
    const float half_z = 0.5f * fabsf((cpu->depth - player->depth) + push_z);
    const float center_x = clampf(0.5f * (cpu->x + player->x),
                                 VF3_NATIVE_RING_LEFT + half_x, VF3_NATIVE_RING_RIGHT - half_x);
    const float center_z = clampf(0.5f * (cpu->depth + player->depth),
                                 VF3_NATIVE_RING_REAR + half_z, VF3_NATIVE_RING_FRONT - half_z);
    const float offset_x = 0.5f * ((cpu->x - player->x) + push_x);
    const float offset_z = 0.5f * ((cpu->depth - player->depth) + push_z);
    player->x = center_x - offset_x;
    cpu->x = center_x + offset_x;
    player->depth = center_z - offset_z;
    cpu->depth = center_z + offset_z;
}
