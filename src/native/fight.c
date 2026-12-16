/* Standalone preview match rules. Move values and arena bounds are
 * provisional tuning for this match. */
#include "fight.h"
#include "collision.h"

#include <math.h>
#include <string.h>

#define ROUND_FRAMES       (99u * 60u)
#define ROUND_END_FRAMES   180u
#define WALK_SPEED         0.0052f
#define DEPTH_SPEED        0.0037f
#define HIT_STUN_FRAMES    20
#define RECOVERY_POSE_FRAMES 12u
/* Guard follow-up timing observed in Normal Mode (docs/re/boot_sdl_intro.md).
 * 0x93 plays its ten authored frames, then the guard stance clip (0x6c6/0x6cc)
 * runs two frames and the hold clip (0x6c7/0x6cd) loops at its twenty-frame
 * cycle. Releasing the button lets the current clip finish before idle. */
#define GUARD_ENTRY_FRAMES  10u
#define GUARD_STANCE_FRAMES 2u
#define GUARD_HOLD_FRAMES   20u
/* Preview reaction 0x87b has both foot anchors above 0.175 on MT frames 20–33. */
#define LAUNCH_FIRST_AIR_FRAME 19
#define LAUNCH_LAST_AIR_FRAME  32

typedef struct {
    int active_first;
    int active_last;
    int total_frames;
    int damage;
    float reach;
    float knockback;
    float strike_height;
    float strike_radius;
    int unblockable;
} preview_move;

static const preview_move moves[] = {
    [VF3_NATIVE_ACTION_PUNCH] = { 8, 11, 23, 10, 0.135f, 0.025f, 0.63f, 0.025f, 0 },
    [VF3_NATIVE_ACTION_KICK]  = {14, 18, 33, 17, 0.190f, 0.045f, 0.42f, 0.035f, 0 },
    [VF3_NATIVE_ACTION_THROW] = { 7,  9, 38, 24, 0.095f, 0.070f, 0.45f, 0.040f, 1 }
};

static const preview_move *attack_move(vf3_native_action action)
{
    if (action < VF3_NATIVE_ACTION_PUNCH || action > VF3_NATIVE_ACTION_THROW)
        return NULL;
    return &moves[action];
}

const vf3_native_strike *vf3_native_fight_strike(const vf3_native_fighter *fighter)
{
    if (!fighter->strikes || fighter->action < VF3_NATIVE_ACTION_PUNCH ||
        fighter->action > VF3_NATIVE_ACTION_KICK)
        return NULL;
    const vf3_native_strike *strike = &fighter->strikes[fighter->action - VF3_NATIVE_ACTION_PUNCH];
    return strike->duration ? strike : NULL;
}

static vf3_native_strike attack_timing(const vf3_native_fighter *fighter, const preview_move *move)
{
    const vf3_native_strike *strike = vf3_native_fight_strike(fighter);
    return strike ? *strike : (vf3_native_strike){
        (unsigned)move->active_first, (unsigned)move->active_last + 1,
        (unsigned)move->total_frames, move->damage, false
    };
}

int vf3_native_fight_action_timing(vf3_native_action action,
                                   unsigned *impact, unsigned *duration)
{
    if (!impact || !duration)
        return -1;
    const preview_move *move = attack_move(action);
    if (move) {
        *impact = (unsigned)(move->active_first + move->active_last) / 2u;
        *duration = (unsigned)move->total_frames;
        return 0;
    }
    if (action == VF3_NATIVE_HIT) {
        *impact = 5;
        *duration = HIT_STUN_FRAMES;
        return 0;
    }
    return -1;
}

static float clampf(float value, float low, float high)
{
    if (value < low) return low;
    if (value > high) return high;
    return value;
}

static int can_act(const vf3_native_fighter *fighter)
{
    return fighter->action == VF3_NATIVE_IDLE;
}

static void start_attack(vf3_native_fighter *fighter, vf3_native_action action)
{
    if (!can_act(fighter)) return;
    fighter->action = action;
    fighter->action_frame = 0;
    fighter->action_hit = 0;
    fighter->guarding = 0;
}

static void step_player_attack(vf3_native_fight *fight, uint32_t input)
{
    const uint32_t chord = VF3_NATIVE_PUNCH | VF3_NATIVE_GUARD;
    const uint32_t buttons = input & (chord | VF3_NATIVE_KICK | VF3_NATIVE_THROW);
    const uint32_t pressed = buttons & ~fight->previous_attack_buttons;
    fight->previous_attack_buttons = buttons;

    vf3_native_action request = VF3_NATIVE_IDLE;
    if ((pressed & VF3_NATIVE_THROW) || ((buttons & chord) == chord && (pressed & chord)))
        request = VF3_NATIVE_ACTION_THROW;
    else if (pressed & VF3_NATIVE_KICK)
        request = VF3_NATIVE_ACTION_KICK;
    else if (pressed & VF3_NATIVE_PUNCH)
        request = VF3_NATIVE_ACTION_PUNCH;

    vf3_native_fighter *player = &fight->player;
    const preview_move *current = attack_move(player->action);
    if (current && (unsigned)player->action_frame >= attack_timing(player, current).end &&
        request != VF3_NATIVE_IDLE)
        fight->queued_attack = request;
    if (!can_act(player)) {
        if (!current)
            fight->queued_attack = VF3_NATIVE_IDLE;
        return;
    }
    if (request == VF3_NATIVE_IDLE)
        request = fight->queued_attack;
    fight->queued_attack = VF3_NATIVE_IDLE;
    if (request != VF3_NATIVE_IDLE)
        start_attack(player, request);
}

static void update_facing(vf3_native_fight *fight)
{
    if (fight->cpu.x == fight->player.x) return;
    const int facing = fight->cpu.x < fight->player.x ? -1 : 1;
    if (can_act(&fight->player)) fight->player.facing = facing;
    if (can_act(&fight->cpu)) fight->cpu.facing = -facing;
}

static vf3_native_pose_state move_fighter(const vf3_native_fight *fight,
    vf3_native_fighter *fighter, int direction, int depth_direction)
{
    if (!can_act(fighter) || !(direction || depth_direction))
        return VF3_NATIVE_POSE_IDLE;
    const vf3_native_pose_state horizontal = direction * fighter->facing > 0
        ? VF3_NATIVE_POSE_ADVANCE : VF3_NATIVE_POSE_RETREAT;
    const vf3_native_pose_state lateral = depth_direction > 0
        ? VF3_NATIVE_POSE_STEP_FORWARD : VF3_NATIVE_POSE_STEP_BACK;
    const vf3_native_pose_state pose = direction ? horizontal : lateral;
    float dx = WALK_SPEED, dz = DEPTH_SPEED;
    unsigned period_x = 0, period_depth = 0;
    uint32_t frame = 0;
    if (fight->step_distance) {
        frame = fighter->pose == pose && fighter->pose_frame < UINT32_MAX
            ? fighter->pose_frame + 1u : 0u;
        if (!frame) {
            fighter->stride_x = 0.0f;
            fighter->stride_depth = 0.0f;
        }
        if (direction)
            dx = fight->step_distance(fight->step_distance_context, fighter->fighter_kind,
                    horizontal, frame, &period_x) / VF3_NATIVE_RING_SCENE_WIDTH;
        if (depth_direction)
            dz = fight->step_distance(fight->step_distance_context, fighter->fighter_kind,
                    lateral, frame, &period_depth) / VF3_NATIVE_RING_SCENE_DEPTH;
    }
    const float old_x = fighter->x, old_depth = fighter->depth;
    fighter->x = clampf(fighter->x + (float)direction * dx,
                        VF3_NATIVE_RING_LEFT, VF3_NATIVE_RING_RIGHT);
    fighter->depth = clampf(fighter->depth + (float)depth_direction * dz,
                            VF3_NATIVE_RING_REAR, VF3_NATIVE_RING_FRONT);
    fighter->stride_x = period_x && frame % period_x
        ? fighter->stride_x + (fighter->x - old_x) : 0.0f;
    fighter->stride_depth = period_depth && frame % period_depth
        ? fighter->stride_depth + (fighter->depth - old_depth) : 0.0f;
    return pose;
}

static void separate_grounded_fighters(vf3_native_fight *fight)
{
    vf3_native_fighter *player = &fight->player, *cpu = &fight->cpu;
    if (player->action == VF3_NATIVE_LAUNCHED || cpu->action == VF3_NATIVE_LAUNCHED)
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

static void update_pose(vf3_native_fighter *fighter, vf3_native_pose_state locomotion, int tick)
{
    static const vf3_native_pose_state action_pose[] = {
        VF3_NATIVE_POSE_IDLE, VF3_NATIVE_POSE_PUNCH, VF3_NATIVE_POSE_KICK,
        VF3_NATIVE_POSE_THROW, VF3_NATIVE_POSE_HIT, VF3_NATIVE_POSE_KNOCKOUT,
        VF3_NATIVE_POSE_LAUNCHED
    };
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
    if (tick && fighter->action != VF3_NATIVE_IDLE && fighter->action != VF3_NATIVE_KNOCKOUT)
        fighter->pose_frame = (uint32_t)fighter->action_frame;
    if (pose < VF3_NATIVE_POSE_ADVANCE || pose > VF3_NATIVE_POSE_STEP_BACK) {
        fighter->stride_x = 0.0f;
        fighter->stride_depth = 0.0f;
    }
}

static int preview_overlap(const preview_move *move, float distance, float lane)
{
    if (distance < 0.0f || distance > move->reach)
        return 0;

    /* The preview's depth coordinate spans a narrower world range than X.
     * Construct both capsules in the attacker's local space. */
    const float body_radius = 0.035f;
    const float body_depth = 0.5f * lane;
    const vf3_native_capsule strike = {
        .first = {0.0f, move->strike_height, 0.0f},
        .second = {move->reach - move->strike_radius - body_radius,
                   move->strike_height, 0.0f},
        .radius = move->strike_radius, .enabled = 1
    };
    const vf3_native_capsule body = {
        .first = {distance, 0.18f, body_depth},
        .second = {distance, 0.78f, body_depth},
        .radius = body_radius, .enabled = 1
    };
    vf3_native_collision_result result;
    return vf3_native_capsule_collide(&strike, 1, &body, 1, &result) == 0 &&
           result.overlap_pairs != 0;
}

typedef struct {
    const preview_move *move;
    vf3_native_action attack;
    vf3_native_pose_state reaction_pose;
    int damage;
    int blocked;
    float push_x;
    float push_depth;
    float anchor_x, anchor_depth;
    bool reanchor;
} preview_contact;

static vf3_native_pose_state standing_counter_reaction(uint32_t hit_flags, int damage,
                                                        int life, float defender_clearance)
{
    if (life <= damage)
        return VF3_NATIVE_POSE_IDLE;
    /* Front standing cases of 0x0c076126..0x0c0763cc. The preview uses
     * opposite facings to assume the contact side observed in both captures.
     * Table 0, group 3, side 1 gives 0x0a3. Table 1, group 4, either front
     * side gives 0x060f. Other profiles use the preview reaction. */
    if (hit_flags == 0x80000000u && damage < 30)
        return VF3_NATIVE_POSE_COUNTER_STAGGER;
    /* 0x0c074a3a can substitute 0x01a3 after the 0x060f lookup. */
    if (hit_flags == 0x44000001u)
        return defender_clearance <= 0.75f ? VF3_NATIVE_POSE_COUNTER_LOW_FALL
                                          : VF3_NATIVE_POSE_COUNTER_FALL;
    return VF3_NATIVE_POSE_IDLE;
}

static preview_contact find_contact(const vf3_native_fighter *attacker,
                                    const vf3_native_fighter *defender,
                                    float preview_units_per_ring_unit,
                                    vf3_native_contact_test contact, void *context)
{
    const preview_move *move = attack_move(attacker->action);
    if (!move || attacker->action_hit)
        return (preview_contact){0};
    const vf3_native_strike timing = attack_timing(attacker, move);
    if ((unsigned)attacker->action_frame < timing.first ||
        (unsigned)attacker->action_frame >= timing.end)
        return (preview_contact){0};
    const int launched = defender->action == VF3_NATIVE_LAUNCHED;
    if (launched && attacker->action == VF3_NATIVE_ACTION_THROW)
        return (preview_contact){0};

    const float dx = defender->x - attacker->x;
    const float distance = dx * (float)attacker->facing;
    if (distance < 0.0f)
        return (preview_contact){0};
    const float lane = defender->depth - attacker->depth;
    vf3_native_contact_geometry geometry = {.defender_clearance = INFINITY};
    const int overlap = contact ? contact(context, attacker, defender, &geometry) : -1;
    if (overlap < 0 && launched && (defender->action_frame < LAUNCH_FIRST_AIR_FRAME ||
                                   defender->action_frame > LAUNCH_LAST_AIR_FRAME))
        return (preview_contact){0};
    if (!overlap || (overlap < 0 && !preview_overlap(move, distance * preview_units_per_ring_unit,
                                                    lane * preview_units_per_ring_unit)))
        return (preview_contact){0};

    const float world_dx = dx * VF3_NATIVE_RING_SCENE_WIDTH;
    const float world_dz = lane * VF3_NATIVE_RING_SCENE_DEPTH;
    const float length = sqrtf(world_dx * world_dx + world_dz * world_dz);
    const int blocked = !move->unblockable && defender->guarding && can_act(defender) &&
                        defender->facing == -attacker->facing;
    int damage = timing.damage;
    vf3_native_pose_state reaction = VF3_NATIVE_POSE_IDLE;
    const vf3_native_strike *strike = vf3_native_fight_strike(attacker);
    const vf3_native_strike *interrupted = vf3_native_fight_strike(defender);
    if (blocked) {
        damage = strike ? 0 : (damage + 5) / 6;
    } else if (strike && interrupted && interrupted->counter_vulnerable) {
        /* Standing-strike branch at 0x0c075a24, capped at 0x0c075d64. */
        const int bonus = interrupted->damage / 2;
        const int limit = damage / 2;
        damage += bonus < limit ? bonus : limit;
        if (defender->facing == -attacker->facing)
            reaction = standing_counter_reaction(strike->hit_flags, damage, defender->health,
                                                 geometry.defender_clearance);
    }
    return (preview_contact){
        .move = move,
        .attack = attacker->action,
        .reaction_pose = reaction,
        .damage = damage,
        .blocked = blocked,
        .push_x = move->knockback * (length > 0.0f ? world_dx / length : (float)attacker->facing),
        .push_depth = length > 0.0f ? move->knockback * VF3_NATIVE_RING_SCENE_WIDTH * lane / length : 0.0f,
        .anchor_x = 0.5f + geometry.defender_attachment_x / VF3_NATIVE_RING_SCENE_WIDTH,
        .anchor_depth = 0.5f - geometry.defender_attachment_z / VF3_NATIVE_RING_SCENE_DEPTH,
        .reanchor = overlap > 0 && reaction != VF3_NATIVE_POSE_IDLE && geometry.has_defender_attachment
    };
}

static void apply_contact(vf3_native_contact_event *event, vf3_native_fighter *attacker,
                          vf3_native_fighter *defender, preview_contact hit)
{
    if (!hit.move) return;
    attacker->action_hit = 1;
    defender->health -= hit.damage;
    if (defender->health < 0) defender->health = 0;
    if (!hit.blocked || !defender->health) {
        if (!defender->health || defender->action != VF3_NATIVE_LAUNCHED) {
            defender->reaction_pose = hit.reaction_pose;
            /* The captured standing counters queue +0x34 on the life-loss
             * tick and install the reaction on the next update. */
            defender->reaction_queued = hit.reaction_pose != VF3_NATIVE_POSE_IDLE;
            if (!defender->reaction_queued) {
                defender->action = !defender->health ? VF3_NATIVE_KNOCKOUT :
                    hit.attack == VF3_NATIVE_ACTION_KICK ? VF3_NATIVE_LAUNCHED : VF3_NATIVE_HIT;
                defender->action_frame = 0;
            }
        }
        defender->guarding = 0;
    }
    if (!hit.blocked && !hit.reanchor) {
        defender->x += hit.push_x;
        defender->depth += hit.push_depth;
    }
    if (defender->reaction_queued) {
        defender->reaction_x = hit.reanchor ? hit.anchor_x : defender->x;
        defender->reaction_depth = hit.reanchor ? hit.anchor_depth : defender->depth;
    }
    *event = (vf3_native_contact_event){ hit.attack, (uint8_t)hit.blocked };
}

static void install_queued_reaction(vf3_native_fighter *fighter)
{
    if (!fighter->reaction_queued)
        return;
    fighter->reaction_queued = false;
    /* The retail installer copies the previous attachment 10 X/Z to the root. */
    fighter->x = fighter->reaction_x;
    fighter->depth = fighter->reaction_depth;
    fighter->action = fighter->reaction_pose == VF3_NATIVE_POSE_COUNTER_STAGGER
        ? VF3_NATIVE_HIT : VF3_NATIVE_LAUNCHED;
    fighter->action_frame = 0;
    fighter->action_hit = 0;
}

static vf3_native_round_result defeat(const vf3_native_fighter *fighter)
{
    if (!fighter->health) return VF3_NATIVE_RESULT_KNOCKOUT;
    if (fighter->x < VF3_NATIVE_RING_LEFT || fighter->x > VF3_NATIVE_RING_RIGHT ||
        fighter->depth < VF3_NATIVE_RING_REAR || fighter->depth > VF3_NATIVE_RING_FRONT)
        return VF3_NATIVE_RESULT_RING_OUT;
    return VF3_NATIVE_RESULT_NONE;
}

static void end_round(vf3_native_fight *fight, vf3_native_round_result result,
                      int winner)
{
    fight->round_result = result;
    fight->phase = VF3_NATIVE_ROUND_END;
    fight->phase_frames = 0;
    fight->player.stride_x = fight->player.stride_depth = 0.0f;
    fight->cpu.stride_x = fight->cpu.stride_depth = 0.0f;
    if (winner > 0) ++fight->player.rounds;
    if (winner < 0) ++fight->cpu.rounds;
}

static void advance_action(vf3_native_fighter *fighter)
{
    if (fighter->reaction_queued)
        return;
    const preview_move *move = attack_move(fighter->action);
    if (move) {
        ++fighter->action_frame;
        if ((unsigned)fighter->action_frame >= attack_timing(fighter, move).duration) {
            fighter->action = VF3_NATIVE_IDLE;
            fighter->action_frame = 0;
            fighter->action_hit = 0;
        }
    } else if (fighter->action == VF3_NATIVE_HIT || fighter->action == VF3_NATIVE_LAUNCHED) {
        int end = fighter->action == VF3_NATIVE_LAUNCHED
            ? VF3_NATIVE_PREVIEW_LAUNCH_CYCLE : HIT_STUN_FRAMES;
        if (fighter->reaction_pose == VF3_NATIVE_POSE_COUNTER_FALL)
            end = VF3_NATIVE_COUNTER_FALL_CYCLE;
        else if (fighter->reaction_pose == VF3_NATIVE_POSE_COUNTER_LOW_FALL)
            end = VF3_NATIVE_COUNTER_LOW_FALL_CYCLE;
        else if (fighter->reaction_pose == VF3_NATIVE_POSE_COUNTER_STAGGER)
            end = VF3_NATIVE_COUNTER_STAGGER_CYCLE;
        if (++fighter->action_frame >= end) {
            fighter->action = VF3_NATIVE_IDLE;
            fighter->action_frame = 0;
            fighter->reaction_pose = VF3_NATIVE_POSE_IDLE;
        }
    }
}

static void reset_round(vf3_native_fight *fight)
{
    fight->round_result = VF3_NATIVE_RESULT_NONE;
    /* ST01 actors open one world unit to either side of the centerline. */
    fight->player.x = 0.5f - 1.0f / VF3_NATIVE_RING_SCENE_WIDTH;
    fight->player.depth = 0.5f;
    fight->player.stride_x = fight->player.stride_depth = 0.0f;
    fight->player.health = fight->health_limit;
    fight->player.facing = 1;
    fight->player.action = VF3_NATIVE_IDLE;
    fight->player.reaction_pose = VF3_NATIVE_POSE_IDLE;
    fight->player.reaction_queued = false;
    fight->player.action_frame = 0;
    fight->player.action_hit = 0;
    fight->player.guarding = 0;
    fight->player.pose = VF3_NATIVE_POSE_IDLE;
    fight->player.pose_frame = 0;
    fight->cpu.x = 0.5f + 1.0f / VF3_NATIVE_RING_SCENE_WIDTH;
    fight->cpu.depth = 0.5f;
    fight->cpu.stride_x = fight->cpu.stride_depth = 0.0f;
    fight->cpu.health = fight->health_limit;
    fight->cpu.facing = -1;
    fight->cpu.action = VF3_NATIVE_IDLE;
    fight->cpu.reaction_pose = VF3_NATIVE_POSE_IDLE;
    fight->cpu.reaction_queued = false;
    fight->cpu.action_frame = 0;
    fight->cpu.action_hit = 0;
    fight->cpu.guarding = 0;
    fight->cpu.pose = VF3_NATIVE_POSE_IDLE;
    fight->cpu.pose_frame = 0;
    fight->timer_frames = ROUND_FRAMES;
    fight->phase_frames = 0;
    fight->cpu_think_frames = 0;
    fight->cpu_move = 0;
    fight->cpu_depth = 0;
    fight->previous_attack_buttons = 0;
    fight->queued_attack = VF3_NATIVE_IDLE;
    fight->previous_direction = 0;
    fight->round_started = 1;
    update_facing(fight);
}

static void begin_match(vf3_native_fight *fight)
{
    fight->round_number = 1;
    fight->player.rounds = 0;
    fight->cpu.rounds = 0;
    reset_round(fight);
    fight->phase = VF3_NATIVE_FIGHT;
}

void vf3_native_fight_init(vf3_native_fight *fight)
{
    memset(fight, 0, sizeof *fight);
    fight->health_limit = 100;
    fight->cpu.fighter_kind = 7;
    fight->preview_units_per_ring_unit = 1.0f;
    begin_match(fight);
}

static vf3_native_pose_state step_cpu(vf3_native_fight *fight)
{
    vf3_native_fighter *cpu = &fight->cpu;
    const vf3_native_fighter *player = &fight->player;
    const float horizontal = player->x - cpu->x;
    const float distance = fabsf(horizontal) * fight->preview_units_per_ring_unit;
    const float lane = player->depth - cpu->depth;
    const float preview_lane = lane * fight->preview_units_per_ring_unit;

    cpu->guarding = 0;
    if (!can_act(cpu)) return VF3_NATIVE_POSE_IDLE;
    const preview_move *threat = attack_move(player->action);
    if (threat && !threat->unblockable && !player->action_hit &&
        player->action_frame >= 3 && (unsigned)player->action_frame < attack_timing(player, threat).end &&
        preview_overlap(threat, distance, preview_lane) && ((fight->phase_frames / 7u) % 3u) != 0u)
        cpu->guarding = 1;
    if (cpu->guarding) return VF3_NATIVE_POSE_IDLE;

    if (fight->cpu_think_frames) {
        --fight->cpu_think_frames;
        return move_fighter(fight, cpu, (int)fight->cpu_move - 1, (int)fight->cpu_depth - 1);
    }

    ++fight->phase_frames;
    fight->cpu_think_frames = 3u + (fight->phase_frames % 5u);
    fight->cpu_move = 1u;
    fight->cpu_depth = 1u;
    if (distance > 0.155f || fabsf(preview_lane) > 0.10f) {
        if (distance > 0.155f) fight->cpu_move = horizontal < 0.0f ? 0u : 2u;
        if (lane < -DEPTH_SPEED) fight->cpu_depth = 0u;
        if (lane > DEPTH_SPEED) fight->cpu_depth = 2u;
        return move_fighter(fight, cpu, (int)fight->cpu_move - 1, (int)fight->cpu_depth - 1);
    } else if (distance < 0.075f && (fight->phase_frames % 4u) == 0u) {
        fight->cpu_move = horizontal < 0.0f ? 2u : 0u;
        return move_fighter(fight, cpu, (int)fight->cpu_move - 1, 0);
    } else if ((fight->phase_frames % 3u) != 0u) {
        const vf3_native_action action = (fight->phase_frames % 11u) == 0u
            ? VF3_NATIVE_ACTION_THROW
            : (fight->phase_frames % 5u) == 0u
                ? VF3_NATIVE_ACTION_KICK : VF3_NATIVE_ACTION_PUNCH;
        if ((action != VF3_NATIVE_ACTION_THROW || player->action != VF3_NATIVE_LAUNCHED) &&
            preview_overlap(&moves[action], distance, preview_lane))
            start_attack(cpu, action);
    }
    return VF3_NATIVE_POSE_IDLE;
}

static void step_round_end(vf3_native_fight *fight, uint32_t input)
{
    ++fight->phase_frames;
    if (fight->player.rounds >= 2 || fight->cpu.rounds >= 2) {
        fight->phase = VF3_NATIVE_MATCH_END;
        fight->phase_frames = 0;
    } else if (fight->phase_frames >= ROUND_END_FRAMES || (input & VF3_NATIVE_START)) {
        if (fight->round_result != VF3_NATIVE_RESULT_DRAW) ++fight->round_number;
        reset_round(fight);
        fight->phase = VF3_NATIVE_FIGHT;
    }
}

void vf3_native_fight_step_with_contact(vf3_native_fight *fight, uint32_t input,
                                      vf3_native_contact_test contact,
                                      void *context)
{
    fight->player_contact = (vf3_native_contact_event){0};
    fight->cpu_contact = (vf3_native_contact_event){0};
    fight->round_started = 0;
    const int start_pressed = (input & VF3_NATIVE_START) && !fight->start_down;
    const int rematch_pressed = (input & VF3_NATIVE_REMATCH) && !fight->rematch_down;
    fight->start_down = !!(input & VF3_NATIVE_START);
    fight->rematch_down = !!(input & VF3_NATIVE_REMATCH);

    if (rematch_pressed) {
        begin_match(fight);
        return;
    }

    if (fight->phase == VF3_NATIVE_TITLE) {
        if (start_pressed) begin_match(fight);
        return;
    }
    install_queued_reaction(&fight->player);
    install_queued_reaction(&fight->cpu);
    if (fight->phase == VF3_NATIVE_MATCH_END) {
        if (start_pressed) begin_match(fight);
        else {
            update_pose(&fight->player, VF3_NATIVE_POSE_IDLE, 1);
            update_pose(&fight->cpu, VF3_NATIVE_POSE_IDLE, 1);
        }
        return;
    }
    if (fight->phase == VF3_NATIVE_ROUND_END) {
        update_pose(&fight->player, VF3_NATIVE_POSE_IDLE, 1);
        update_pose(&fight->cpu, VF3_NATIVE_POSE_IDLE, 1);
        step_round_end(fight, start_pressed ? VF3_NATIVE_START : 0u);
        return;
    }

    if (fight->timer_frames) --fight->timer_frames;
    const uint32_t directions = VF3_NATIVE_MOVE_RIGHT | VF3_NATIVE_MOVE_LEFT |
                                VF3_NATIVE_MOVE_FWD | VF3_NATIVE_MOVE_BACK;
    /* The sampled pad direction becomes active on the following fight update.
     * The preview without an asset bank retains its immediate movement. */
    const uint32_t movement = fight->step_distance ? fight->previous_direction : input;
    fight->previous_direction = input & directions;
    const int horizontal = !!(movement & VF3_NATIVE_MOVE_RIGHT) - !!(movement & VF3_NATIVE_MOVE_LEFT);
    const int depth = !!(movement & VF3_NATIVE_MOVE_FWD) - !!(movement & VF3_NATIVE_MOVE_BACK);
    /* The horizontal controls are relative to the opponent: pressing toward
     * the opponent keeps advancing after the fighters cross and exchange
     * facing. `horizontal` is the screen-space input; convert it to stage X
     * before applying the shared world-space movement helper. */
    fight->player.guarding = !!(input & VF3_NATIVE_GUARD) && can_act(&fight->player);

    step_player_attack(fight, input);

    const vf3_native_pose_state player_step = fight->player.guarding ? VF3_NATIVE_POSE_IDLE
        : move_fighter(fight, &fight->player, horizontal * fight->player.facing, depth);
    const vf3_native_pose_state cpu_step = step_cpu(fight);
    separate_grounded_fighters(fight);
    update_facing(fight);
    update_pose(&fight->player, player_step, 1);
    update_pose(&fight->cpu, cpu_step, 1);
    const preview_contact player_hit = find_contact(&fight->player, &fight->cpu,
        fight->preview_units_per_ring_unit, contact, context);
    const preview_contact cpu_hit = find_contact(&fight->cpu, &fight->player,
        fight->preview_units_per_ring_unit, contact, context);
    apply_contact(&fight->player_contact, &fight->player, &fight->cpu, player_hit);
    apply_contact(&fight->cpu_contact, &fight->cpu, &fight->player, cpu_hit);
    if (cpu_hit.move && (!cpu_hit.blocked || !fight->player.health))
        fight->queued_attack = VF3_NATIVE_IDLE;
    advance_action(&fight->player);
    advance_action(&fight->cpu);
    update_pose(&fight->player, player_step, 0);
    update_pose(&fight->cpu, cpu_step, 0);

    const vf3_native_round_result player_defeat = defeat(&fight->player);
    const vf3_native_round_result cpu_defeat = defeat(&fight->cpu);
    if (player_defeat && cpu_defeat) end_round(fight, VF3_NATIVE_RESULT_DRAW, 0);
    else if (player_defeat) end_round(fight, player_defeat, -1);
    else if (cpu_defeat) end_round(fight, cpu_defeat, 1);
    else if (!fight->timer_frames) {
        const int health_lead = fight->player.health - fight->cpu.health;
        end_round(fight, health_lead ? VF3_NATIVE_RESULT_TIMEOUT : VF3_NATIVE_RESULT_DRAW,
                  health_lead);
    }
}

void vf3_native_fight_step(vf3_native_fight *fight, uint32_t input)
{
    vf3_native_fight_step_with_contact(fight, input, NULL, NULL);
}
