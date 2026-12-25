/* Attack timing, contact resolution and fighter reactions. */
#include "fight_internal.h"

#include "collision.h"

#include <math.h>
#include <stddef.h>

#define HIT_STUN_FRAMES 20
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
    if (!vf3_fight_is_attack(action))
        return NULL;
    return &moves[action];
}

const vf3_native_strike *vf3_native_fight_strike(const vf3_native_fighter *fighter)
{
    if (fighter->action < VF3_NATIVE_ACTION_PUNCH || fighter->action > VF3_NATIVE_ACTION_KICK)
        return NULL;
    if (fighter->active_preview_strike)
        return fighter->active_preview_strike;
    if (!fighter->strikes)
        return NULL;
    const vf3_native_strike *strike = &fighter->strikes[fighter->action - VF3_NATIVE_ACTION_PUNCH];
    return strike->duration ? strike : NULL;
}

static vf3_native_strike attack_timing(const vf3_native_fighter *fighter, const preview_move *move)
{
    if (fighter->active_preview_strike)
        return *fighter->active_preview_strike;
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

void vf3_fight_start_attack(vf3_native_fighter *fighter, vf3_native_attack_request request)
{
    /* Retail picks catch or miss here, from bit 23 of +0x50, when the command
     * is read (docs/re/cpu_ai_recon.md).  Named commands keep their own test. */
    fighter->throw_catch = VF3_NATIVE_THROW_UNKNOWN;
    if (request.action == VF3_NATIVE_ACTION_THROW && !request.command) {
        const vf3_native_preview_command *caught = fighter->standing_catch;
        fighter->throw_catch = fighter->throw_range;
        if (fighter->throw_catch == VF3_NATIVE_THROW_IN_RANGE && caught)
            request = (vf3_native_attack_request){caught->action, caught->strike,
                                                  caught->motion, caught};
    }
    fighter->action = request.action;
    fighter->active_preview_strike = request.strike;
    fighter->active_preview_motion = request.motion;
    fighter->active_preview_command = request.command;
    fighter->started_move_id = request.command ? request.command->id : 0;
    fighter->last_contact_window = 0;
    fighter->action_frame = 0;
    fighter->action_hit = 0;
    fighter->guarding = 0;
}

unsigned vf3_fight_last_active_end(const vf3_native_fighter *fighter)
{
    const vf3_native_preview_command *command = fighter->active_preview_command;
    if (command && command->extra_hit_count)
        return command->extra_hits[command->extra_hit_count - 1].end;
    return attack_timing(fighter, attack_move(fighter->action)).end;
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
    bool counter;
    bool escaped;
    unsigned move_id, window;
    const vf3_native_preview_command *command;
    float push_x;
    float slide_x, slide_depth;
    float push_depth;
    float anchor_x, anchor_depth;
    bool reanchor;
} preview_contact;

static unsigned contact_window(const vf3_native_fighter *attacker, vf3_native_strike *timing)
{
    const vf3_native_preview_command *command = attacker->active_preview_command;
    const unsigned frame = (unsigned)attacker->action_frame;
    if (frame >= timing->first && frame < timing->end)
        return attacker->action_hit ? 0 : 1;
    if (command) {
        for (unsigned i = 0; i < command->extra_hit_count; ++i) {
            const vf3_native_hit_window *hit = &command->extra_hits[i];
            if (frame >= hit->first && frame < hit->end && attacker->last_contact_window < i + 2u) {
                timing->damage = hit->damage;
                return i + 2u;
            }
        }
    }
    return 0;
}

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
    if (!move)
        return (preview_contact){0};
    vf3_native_strike timing = attack_timing(attacker, move);
    const unsigned window = contact_window(attacker, &timing);
    if (!window)
        return (preview_contact){0};
    if (defender->preview_throw)
        return (preview_contact){0};
    const int launched = defender->action == VF3_NATIVE_LAUNCHED;
    if (launched && attacker->action == VF3_NATIVE_ACTION_THROW)
        return (preview_contact){0};
    const int decided = attacker->action == VF3_NATIVE_ACTION_THROW
        ? attacker->throw_catch : VF3_NATIVE_THROW_UNKNOWN;
    if (decided == VF3_NATIVE_THROW_OUT_OF_RANGE)
        return (preview_contact){0};
    const int caught = decided == VF3_NATIVE_THROW_IN_RANGE;

    const float dx = defender->x - attacker->x;
    const float distance = dx * (float)attacker->facing;
    if (distance < 0.0f && !caught)
        return (preview_contact){0};
    const float lane = defender->depth - attacker->depth;
    vf3_native_contact_geometry geometry = {.defender_clearance = INFINITY};
    const int overlap = caught ? 1
        : contact ? contact(context, attacker, defender, &geometry) : -1;
    if (overlap < 0 && launched && (defender->action_frame < LAUNCH_FIRST_AIR_FRAME ||
                                   defender->action_frame > LAUNCH_LAST_AIR_FRAME))
        return (preview_contact){0};
    if (!overlap || (overlap < 0 && !preview_overlap(move, distance * preview_units_per_ring_unit,
                                                    lane * preview_units_per_ring_unit)))
        return (preview_contact){0};

    const vf3_native_preview_command *command = attacker->active_preview_command;
    const unsigned move_id = command ? command->id : 0;
    if (command && command->escape_window && vf3_fight_can_act(defender) && defender->escape_age &&
        defender->escape_age <= command->escape_window)
        return (preview_contact){.move = move, .attack = attacker->action, .escaped = true,
                                 .move_id = move_id, .window = window};

    const float world_dx = dx * VF3_NATIVE_RING_SCENE_WIDTH;
    const float world_dz = lane * VF3_NATIVE_RING_SCENE_DEPTH;
    const float length = sqrtf(world_dx * world_dx + world_dz * world_dz);
    const int blocked = !move->unblockable && defender->guarding && vf3_fight_can_act(defender) &&
                        defender->facing == -attacker->facing;
    int damage = timing.damage;
    vf3_native_pose_state reaction = VF3_NATIVE_POSE_IDLE;
    const vf3_native_strike *strike = vf3_native_fight_strike(attacker);
    const vf3_native_strike *interrupted = vf3_native_fight_strike(defender);
    const bool counter = !blocked && strike && interrupted && interrupted->counter_vulnerable;
    if (blocked) {
        damage = strike ? 0 : (damage + 5) / 6;
    } else if (counter) {
        /* Standing-strike branch at 0x0c075a24, capped at 0x0c075d64. */
        const int bonus = interrupted->damage / 2;
        const int limit = damage / 2;
        damage += bonus < limit ? bonus : limit;
        if (!attacker->active_preview_strike && defender->facing == -attacker->facing)
            reaction = standing_counter_reaction(strike->hit_flags, damage, defender->health,
                                                 geometry.defender_clearance);
    }
    const bool recorded = command && command->hit_reaction;
    return (preview_contact){
        .move = move,
        .attack = attacker->action,
        .reaction_pose = reaction,
        .damage = damage,
        .blocked = blocked,
        .counter = counter,
        .move_id = move_id,
        .window = window,
        .command = command,
        .push_x = caught || recorded ? 0.0f
            : move->knockback * (length > 0.0f ? world_dx / length : (float)attacker->facing),
        .push_depth = caught || recorded || length <= 0.0f ? 0.0f
            : move->knockback * VF3_NATIVE_RING_SCENE_WIDTH * lane / length,
        .slide_x = !recorded || length <= 0.0f ? 0.0f
            : command->hit_push * world_dx / length / VF3_NATIVE_RING_SCENE_WIDTH,
        .slide_depth = !recorded || length <= 0.0f ? 0.0f
            : command->hit_push * world_dz / length / VF3_NATIVE_RING_SCENE_DEPTH,
        .anchor_x = 0.5f + geometry.defender_attachment_x / VF3_NATIVE_RING_SCENE_WIDTH,
        .anchor_depth = 0.5f - geometry.defender_attachment_z / VF3_NATIVE_RING_SCENE_DEPTH,
        .reanchor = overlap > 0 && reaction != VF3_NATIVE_POSE_IDLE && geometry.has_defender_attachment
    };
}

static void start_throw_path(vf3_native_fighter *fighter, const vf3_native_throw_path *path,
                             const vf3_native_fighter *thrower)
{
    fighter->throw_path = path;
    fighter->throw_origin_x = thrower->x;
    fighter->throw_origin_depth = thrower->depth;
    fighter->throw_direction = thrower->facing;
    fighter->throw_ease = 0.0f;
}

static float within(float value, float low, float high)
{
    return value < low ? low : value > high ? high : value;
}

/* Place the fighter where the catch has it on its current action tick. */
static void follow_throw_path(vf3_native_fighter *fighter)
{
    const vf3_native_throw_path *path = fighter->throw_path;
    if (!path || !path->ticks)
        return;
    const unsigned tick = (unsigned)fighter->action_frame < path->ticks
        ? (unsigned)fighter->action_frame : path->ticks - 1u;
    const float direction = (float)fighter->throw_direction;
    /* Retail halves the thrower's remaining slide on each tick. */
    const float slide = fighter->throw_ease *
        (1.0f - (tick < 16u ? 1.0f / (float)(1u << tick) : 0.0f));
    fighter->x = within(fighter->throw_origin_x +
            direction * (path->points[tick][0] + slide) / VF3_NATIVE_RING_SCENE_WIDTH,
        VF3_NATIVE_RING_LEFT, VF3_NATIVE_RING_RIGHT);
    fighter->depth = within(fighter->throw_origin_depth +
            direction * path->points[tick][1] / VF3_NATIVE_RING_SCENE_DEPTH,
        VF3_NATIVE_RING_REAR, VF3_NATIVE_RING_FRONT);
}

static void follow_throw_clips(vf3_native_fighter *fighter,
    const struct vf3_native_move_motion *const clips[VF3_NATIVE_THROW_STAGES],
    const unsigned starts[VF3_NATIVE_THROW_STAGES])
{
    for (unsigned i = 0; fighter->throw_path && i < VF3_NATIVE_THROW_STAGES; ++i)
        if (clips[i] && (unsigned)fighter->action_frame == starts[i]) {
            fighter->active_preview_motion = clips[i];
            fighter->clip_start = starts[i];
        }
}

static void apply_contact(vf3_native_contact_event *event, vf3_native_fighter *attacker,
                          vf3_native_fighter *defender, preview_contact hit)
{
    if (!hit.move) return;
    const int previous_health = defender->health;
    attacker->action_hit = 1;
    attacker->last_contact_window = hit.window;
    if (hit.escaped) {
        defender->escape_age = 0;
        *event = (vf3_native_contact_event){.attack = hit.attack, .escaped = true,
                                           .move_id = hit.move_id, .window = hit.window};
        return;
    }
    defender->health -= hit.damage;
    if (defender->health < 0) defender->health = 0;
    if (!hit.blocked || !defender->health) {
        if (!defender->health || defender->action != VF3_NATIVE_LAUNCHED) {
            defender->reaction_pose = hit.reaction_pose;
            /* The captured standing counters queue +0x34 on the life-loss
             * tick and install the reaction on the next update. */
            defender->reaction_queued = hit.reaction_pose != VF3_NATIVE_POSE_IDLE;
            if (!defender->reaction_queued) {
                defender->active_preview_strike = NULL;
                defender->active_preview_motion = NULL;
                defender->active_preview_command = NULL;
                defender->preview_reaction_ticks = 0;
                defender->reaction_travels = false;
                defender->action = !defender->health ? VF3_NATIVE_KNOCKOUT :
                    hit.attack == VF3_NATIVE_ACTION_KICK ? VF3_NATIVE_LAUNCHED : VF3_NATIVE_HIT;
                if (defender->health && hit.command && hit.command->throw_reaction) {
                    defender->active_preview_motion = hit.command->throw_reaction;
                    defender->preview_reaction_ticks = hit.command->throw_reaction_ticks;
                    if (hit.command->throw_damage_count)
                        defender->preview_throw = hit.command;
                    if (hit.command->throw_path && attacker->throw_catch == VF3_NATIVE_THROW_IN_RANGE) {
                        const float base = (defender->x - attacker->x) * VF3_NATIVE_RING_SCENE_WIDTH *
                            (float)attacker->facing - hit.command->throw_victim_path->reach;
                        start_throw_path(attacker, hit.command->throw_path, attacker);
                        start_throw_path(defender, hit.command->throw_victim_path, attacker);
                        attacker->throw_ease = base;
                        defender->throw_origin_x += (float)attacker->facing * base /
                                                    VF3_NATIVE_RING_SCENE_WIDTH;
                        defender->facing = attacker->facing;
                    }
                }
                if (defender->health && hit.command && hit.command->hit_reaction) {
                    defender->active_preview_motion = hit.command->hit_reaction;
                    defender->preview_reaction_ticks = hit.command->hit_reaction_ticks;
                    defender->reaction_travels = true;
                    defender->slide_x = hit.slide_x;
                    defender->slide_depth = hit.slide_depth;
                }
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
    *event = (vf3_native_contact_event){
        .attack = hit.attack, .blocked = (uint8_t)hit.blocked, .counter = hit.counter,
        .damage = previous_health - defender->health, .move_id = hit.move_id, .window = hit.window
    };
}

static void apply_throw_damage(vf3_native_fighter *fighter)
{
    const vf3_native_preview_command *command = fighter->preview_throw;
    if (!command)
        return;
    for (unsigned i = 0; i < command->throw_damage_count; ++i) {
        const vf3_native_throw_damage *event = &command->throw_damage[i];
        if (event->delay != (unsigned)fighter->action_frame)
            continue;
        const int damage = event->damage < fighter->health ? event->damage : fighter->health;
        fighter->health -= damage;
        fighter->preview_throw_damage_taken = damage;
        if (!fighter->health) {
            fighter->action = VF3_NATIVE_KNOCKOUT;
            fighter->action_frame = 0;
            fighter->active_preview_motion = NULL;
            fighter->preview_reaction_ticks = 0;
            fighter->preview_throw = NULL;
            fighter->throw_path = NULL;
            fighter->clip_start = 0;
        }
        return;
    }
}

void vf3_fight_install_queued_reaction(vf3_native_fighter *fighter)
{
    if (!fighter->reaction_queued)
        return;
    fighter->reaction_queued = false;
    fighter->active_preview_strike = NULL;
    fighter->active_preview_motion = NULL;
    fighter->active_preview_command = NULL;
    fighter->preview_reaction_ticks = 0;
    fighter->preview_throw = NULL;
    fighter->reaction_travels = false;
    /* The retail installer copies the previous attachment 10 X/Z to the root. */
    fighter->x = fighter->reaction_x;
    fighter->depth = fighter->reaction_depth;
    fighter->action = fighter->reaction_pose == VF3_NATIVE_POSE_COUNTER_STAGGER
        ? VF3_NATIVE_HIT : VF3_NATIVE_LAUNCHED;
    fighter->action_frame = 0;
    fighter->action_hit = 0;
}

void vf3_fight_advance_action(vf3_native_fighter *fighter)
{
    if (fighter->reaction_queued)
        return;
    const preview_move *move = attack_move(fighter->action);
    if (move) {
        ++fighter->action_frame;
        follow_throw_path(fighter);
        if (fighter->active_preview_command)
            follow_throw_clips(fighter, fighter->active_preview_command->thrower_follow,
                               fighter->active_preview_command->thrower_follow_start);
        if ((unsigned)fighter->action_frame >= attack_timing(fighter, move).duration) {
            fighter->throw_path = NULL;
            fighter->clip_start = 0;
            fighter->action = VF3_NATIVE_IDLE;
            fighter->active_preview_strike = NULL;
            fighter->active_preview_motion = NULL;
            fighter->active_preview_command = NULL;
            fighter->action_frame = 0;
            fighter->action_hit = 0;
        }
    } else if (fighter->action == VF3_NATIVE_HIT || fighter->action == VF3_NATIVE_LAUNCHED) {
        int end = fighter->action == VF3_NATIVE_LAUNCHED
            ? VF3_NATIVE_PREVIEW_LAUNCH_CYCLE : HIT_STUN_FRAMES;
        if (fighter->preview_reaction_ticks)
            end = (int)fighter->preview_reaction_ticks;
        else if (fighter->reaction_pose == VF3_NATIVE_POSE_COUNTER_FALL)
            end = VF3_NATIVE_COUNTER_FALL_CYCLE;
        else if (fighter->reaction_pose == VF3_NATIVE_POSE_COUNTER_LOW_FALL)
            end = VF3_NATIVE_COUNTER_LOW_FALL_CYCLE;
        else if (fighter->reaction_pose == VF3_NATIVE_POSE_COUNTER_STAGGER)
            end = VF3_NATIVE_COUNTER_STAGGER_CYCLE;
        ++fighter->action_frame;
        follow_throw_path(fighter);
        const vf3_native_preview_command *scene = fighter->preview_throw;
        if (scene) {
            follow_throw_clips(fighter, scene->throw_follow, scene->throw_follow_start);
            if (fighter->throw_path && scene->throw_turn_tick &&
                (unsigned)fighter->action_frame == scene->throw_turn_tick)
                fighter->facing = -fighter->throw_direction;
        }
        if (fighter->action_frame >= end) {
            fighter->throw_path = NULL;
            fighter->clip_start = 0;
            fighter->action = VF3_NATIVE_IDLE;
            fighter->action_frame = 0;
            fighter->active_preview_motion = NULL;
            fighter->preview_reaction_ticks = 0;
            fighter->preview_throw = NULL;
            fighter->reaction_travels = false;
            fighter->reaction_pose = VF3_NATIVE_POSE_IDLE;
        }
    }
}

static unsigned contact_hitstop(const vf3_native_fight *fight, preview_contact contact)
{
    if (contact.attack != VF3_NATIVE_ACTION_PUNCH && contact.attack != VF3_NATIVE_ACTION_KICK)
        return 0;
    return contact.blocked ? fight->preview_hitstop_block_ticks : fight->preview_hitstop_hit_ticks;
}

bool vf3_fight_attack_blockable(vf3_native_action action)
{
    const preview_move *move = attack_move(action);
    return move && !move->unblockable;
}

bool vf3_fight_attack_reaches(vf3_native_action action, float distance, float lane)
{
    const preview_move *move = attack_move(action);
    return move && preview_overlap(move, distance, lane);
}

vf3_fight_contact_result vf3_fight_resolve_contacts(vf3_native_fight *fight,
                                                  vf3_native_contact_test contact, void *context)
{
    const preview_contact player_hit = find_contact(&fight->player, &fight->cpu,
        fight->preview_units_per_ring_unit, contact, context);
    preview_contact cpu_hit = find_contact(&fight->cpu, &fight->player,
        fight->preview_units_per_ring_unit, contact, context);
    preview_contact first_hit = player_hit;
    /* Preview: two catches on the same tick cancel each other. */
    if (first_hit.move && cpu_hit.move &&
        fight->player.throw_catch == VF3_NATIVE_THROW_IN_RANGE &&
        fight->cpu.throw_catch == VF3_NATIVE_THROW_IN_RANGE)
        first_hit = cpu_hit = (preview_contact){0};
    apply_contact(&fight->player_contact, &fight->player, &fight->cpu, first_hit);
    apply_contact(&fight->cpu_contact, &fight->cpu, &fight->player, cpu_hit);
    apply_throw_damage(&fight->player);
    apply_throw_damage(&fight->cpu);

    const unsigned player_pause = contact_hitstop(fight, first_hit);
    const unsigned cpu_pause = contact_hitstop(fight, cpu_hit);
    return (vf3_fight_contact_result){
        .player_interrupted = cpu_hit.move && !cpu_hit.escaped && (!cpu_hit.blocked || !fight->player.health),
        .opponent_interrupted = first_hit.move && !first_hit.escaped && (!first_hit.blocked || !fight->cpu.health),
        .hitstop = player_pause > cpu_pause ? player_pause : cpu_pause
    };
}
