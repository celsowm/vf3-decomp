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

static void update_facing(vf3_native_fight *fight)
{
    if (fight->cpu.x < fight->player.x) {
        fight->player.facing = -1;
        fight->cpu.facing = 1;
    } else {
        fight->player.facing = 1;
        fight->cpu.facing = -1;
    }
}

static void move_fighter(vf3_native_fighter *fighter, int direction,
                         int depth_direction)
{
    if (!can_act(fighter)) return;
    fighter->x = clampf(fighter->x + (float)direction * WALK_SPEED,
                        VF3_NATIVE_RING_LEFT, VF3_NATIVE_RING_RIGHT);
    fighter->depth = clampf(fighter->depth + (float)depth_direction * DEPTH_SPEED,
                            VF3_NATIVE_RING_REAR, VF3_NATIVE_RING_FRONT);
}

static void update_pose(vf3_native_fighter *fighter, float old_x,
                        float old_depth, int tick)
{
    static const vf3_native_pose_state action_pose[] = {
        VF3_NATIVE_POSE_IDLE, VF3_NATIVE_POSE_PUNCH, VF3_NATIVE_POSE_KICK,
        VF3_NATIVE_POSE_THROW, VF3_NATIVE_POSE_HIT, VF3_NATIVE_POSE_KNOCKOUT
    };
    vf3_native_pose_state pose = action_pose[fighter->action];
    if (pose == VF3_NATIVE_POSE_IDLE) {
        const float advance = (fighter->x - old_x) * (float)fighter->facing;
        if (fighter->guarding) pose = VF3_NATIVE_POSE_GUARD;
        else if (advance > 0.0f) pose = VF3_NATIVE_POSE_ADVANCE;
        else if (advance < 0.0f) pose = VF3_NATIVE_POSE_RETREAT;
        else if (fighter->depth > old_depth) pose = VF3_NATIVE_POSE_STEP_FORWARD;
        else if (fighter->depth < old_depth) pose = VF3_NATIVE_POSE_STEP_BACK;
        else if (fighter->pose == VF3_NATIVE_POSE_HIT ||
                 (fighter->pose == VF3_NATIVE_POSE_RECOVERY &&
                  (!tick || fighter->pose_frame < RECOVERY_POSE_FRAMES - 1u)))
            pose = VF3_NATIVE_POSE_RECOVERY;
    }
    if (fighter->pose != pose) {
        fighter->pose = pose;
        fighter->pose_frame = 0;
    } else if (tick && fighter->pose_frame < UINT32_MAX) {
        ++fighter->pose_frame;
    }
    if (tick && fighter->action != VF3_NATIVE_IDLE && fighter->action != VF3_NATIVE_KNOCKOUT)
        fighter->pose_frame = (uint32_t)fighter->action_frame;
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
    int blocked;
    float push_x;
    float push_depth;
} preview_contact;

static preview_contact find_contact(const vf3_native_fighter *attacker,
                                    const vf3_native_fighter *defender,
                                    float preview_units_per_ring_unit,
                                    vf3_native_contact_test contact, void *context)
{
    const preview_move *move = attack_move(attacker->action);
    if (!move || attacker->action_hit || attacker->action_frame < move->active_first ||
        attacker->action_frame > move->active_last)
        return (preview_contact){0};

    const float dx = defender->x - attacker->x;
    const float distance = dx * (float)attacker->facing;
    const float lane = defender->depth - attacker->depth;
    const int overlap = contact ? contact(context, attacker, defender) : -1;
    if (!overlap || (overlap < 0 &&
        !preview_overlap(move, distance * preview_units_per_ring_unit,
                         lane * preview_units_per_ring_unit)))
        return (preview_contact){0};

    const float length = sqrtf(dx * dx + lane * lane);
    return (preview_contact){
        .move = move,
        .attack = attacker->action,
        .blocked = !move->unblockable && defender->guarding && can_act(defender) &&
                   defender->facing == -attacker->facing,
        .push_x = move->knockback * (length > 0.0f ? dx / length : (float)attacker->facing),
        .push_depth = length > 0.0f ? move->knockback * lane / length : 0.0f
    };
}

static void apply_contact(vf3_native_contact_event *event, vf3_native_fighter *attacker,
                          vf3_native_fighter *defender, preview_contact hit)
{
    if (!hit.move) return;
    attacker->action_hit = 1;
    const int damage = hit.move->damage;
    defender->health -= hit.blocked ? (damage + 5) / 6 : damage;
    if (defender->health < 0) defender->health = 0;
    if (!hit.blocked || !defender->health) {
        defender->action = defender->health ? VF3_NATIVE_HIT : VF3_NATIVE_KNOCKOUT;
        defender->action_frame = 0;
        defender->guarding = 0;
    }
    if (!hit.blocked) {
        defender->x += hit.push_x;
        defender->depth += hit.push_depth;
    }
    *event = (vf3_native_contact_event){ hit.attack, (uint8_t)hit.blocked };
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
    if (winner > 0) ++fight->player.rounds;
    if (winner < 0) ++fight->cpu.rounds;
}

static void advance_action(vf3_native_fighter *fighter)
{
    const preview_move *move = attack_move(fighter->action);
    if (move) {
        ++fighter->action_frame;
        if (fighter->action_frame >= move->total_frames) {
            fighter->action = VF3_NATIVE_IDLE;
            fighter->action_frame = 0;
            fighter->action_hit = 0;
        }
    } else if (fighter->action == VF3_NATIVE_HIT) {
        if (++fighter->action_frame >= HIT_STUN_FRAMES) {
            fighter->action = VF3_NATIVE_IDLE;
            fighter->action_frame = 0;
        }
    }
}

static void reset_round(vf3_native_fight *fight)
{
    fight->round_result = VF3_NATIVE_RESULT_NONE;
    /* ST01 actors open one world unit to either side of the centerline. */
    fight->player.x = 0.5f - 1.0f / VF3_NATIVE_RING_SCENE_WIDTH;
    fight->player.depth = 0.5f;
    fight->player.health = 100;
    fight->player.facing = 1;
    fight->player.fighter_kind = 0;
    fight->player.action = VF3_NATIVE_IDLE;
    fight->player.action_frame = 0;
    fight->player.action_hit = 0;
    fight->player.guarding = 0;
    fight->player.pose = VF3_NATIVE_POSE_IDLE;
    fight->player.pose_frame = 0;
    fight->cpu.x = 0.5f + 1.0f / VF3_NATIVE_RING_SCENE_WIDTH;
    fight->cpu.depth = 0.5f;
    fight->cpu.health = 100;
    fight->cpu.facing = -1;
    fight->cpu.fighter_kind = 7;
    fight->cpu.action = VF3_NATIVE_IDLE;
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
    fight->player_attack = 0;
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
    fight->preview_units_per_ring_unit = 1.0f;
    begin_match(fight);
}

static void step_cpu(vf3_native_fight *fight)
{
    vf3_native_fighter *cpu = &fight->cpu;
    const vf3_native_fighter *player = &fight->player;
    const float horizontal = player->x - cpu->x;
    const float distance = fabsf(horizontal) * fight->preview_units_per_ring_unit;
    const float lane = player->depth - cpu->depth;
    const float preview_lane = lane * fight->preview_units_per_ring_unit;

    cpu->guarding = 0;
    if (!can_act(cpu)) return;
    const preview_move *threat = attack_move(player->action);
    if (threat && !threat->unblockable && !player->action_hit &&
        player->action_frame >= 3 && player->action_frame <= threat->active_last &&
        preview_overlap(threat, distance, preview_lane) && ((fight->phase_frames / 7u) % 3u) != 0u)
        cpu->guarding = 1;
    if (cpu->guarding) return;

    if (fight->cpu_think_frames) {
        --fight->cpu_think_frames;
        move_fighter(cpu, (int)fight->cpu_move - 1, (int)fight->cpu_depth - 1);
        return;
    }

    ++fight->phase_frames;
    fight->cpu_think_frames = 3u + (fight->phase_frames % 5u);
    fight->cpu_move = 1u;
    fight->cpu_depth = 1u;
    if (distance > 0.155f || fabsf(preview_lane) > 0.10f) {
        if (distance > 0.155f) fight->cpu_move = horizontal < 0.0f ? 0u : 2u;
        if (lane < -DEPTH_SPEED) fight->cpu_depth = 0u;
        if (lane > DEPTH_SPEED) fight->cpu_depth = 2u;
        move_fighter(cpu, (int)fight->cpu_move - 1, (int)fight->cpu_depth - 1);
    } else if (distance < 0.075f && (fight->phase_frames % 4u) == 0u) {
        fight->cpu_move = horizontal < 0.0f ? 2u : 0u;
        move_fighter(cpu, (int)fight->cpu_move - 1, 0);
    } else if ((fight->phase_frames % 3u) != 0u) {
        const vf3_native_action action = (fight->phase_frames % 11u) == 0u
            ? VF3_NATIVE_ACTION_THROW
            : (fight->phase_frames % 5u) == 0u
                ? VF3_NATIVE_ACTION_KICK : VF3_NATIVE_ACTION_PUNCH;
        if (preview_overlap(&moves[action], distance, preview_lane)) start_attack(cpu, action);
    }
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
    if (fight->phase == VF3_NATIVE_MATCH_END) {
        if (start_pressed) begin_match(fight);
        else {
            update_pose(&fight->player, fight->player.x, fight->player.depth, 1);
            update_pose(&fight->cpu, fight->cpu.x, fight->cpu.depth, 1);
        }
        return;
    }
    if (fight->phase == VF3_NATIVE_ROUND_END) {
        update_pose(&fight->player, fight->player.x, fight->player.depth, 1);
        update_pose(&fight->cpu, fight->cpu.x, fight->cpu.depth, 1);
        step_round_end(fight, start_pressed ? VF3_NATIVE_START : 0u);
        return;
    }

    const float player_x = fight->player.x, player_depth = fight->player.depth;
    const float cpu_x = fight->cpu.x, cpu_depth = fight->cpu.depth;
    if (fight->timer_frames) --fight->timer_frames;
    const int horizontal = !!(input & VF3_NATIVE_MOVE_RIGHT) - !!(input & VF3_NATIVE_MOVE_LEFT);
    const int depth = !!(input & VF3_NATIVE_MOVE_FWD) - !!(input & VF3_NATIVE_MOVE_BACK);
    /* The horizontal controls are relative to the opponent: pressing toward
     * the opponent keeps advancing after the fighters cross and exchange
     * facing. `horizontal` is the screen-space input; convert it to stage X
     * before applying the shared world-space movement helper. */
    move_fighter(&fight->player, horizontal * fight->player.facing, depth);
    fight->player.guarding = !!(input & VF3_NATIVE_GUARD) && can_act(&fight->player);

    if (!fight->player_attack) {
        const uint32_t throw_buttons = VF3_NATIVE_PUNCH | VF3_NATIVE_GUARD;
        /* VF3's standard throw is Punch + Guard. The low throw adds Kick.
         * Both combinations feed the current blockout throw action; V/RB is
         * retained as a convenient one-button shortcut for the native slice. */
        if ((input & throw_buttons) == throw_buttons ||
            (input & VF3_NATIVE_THROW))
            start_attack(&fight->player, VF3_NATIVE_ACTION_THROW);
        else if (input & VF3_NATIVE_KICK)
            start_attack(&fight->player, VF3_NATIVE_ACTION_KICK);
        else if (input & VF3_NATIVE_PUNCH)
            start_attack(&fight->player, VF3_NATIVE_ACTION_PUNCH);
    }
    fight->player_attack = input &
        (VF3_NATIVE_PUNCH | VF3_NATIVE_KICK | VF3_NATIVE_THROW);

    step_cpu(fight);
    update_facing(fight);
    update_pose(&fight->player, player_x, player_depth, 1);
    update_pose(&fight->cpu, cpu_x, cpu_depth, 1);
    const preview_contact player_hit = find_contact(&fight->player, &fight->cpu,
        fight->preview_units_per_ring_unit, contact, context);
    const preview_contact cpu_hit = find_contact(&fight->cpu, &fight->player,
        fight->preview_units_per_ring_unit, contact, context);
    apply_contact(&fight->player_contact, &fight->player, &fight->cpu, player_hit);
    apply_contact(&fight->cpu_contact, &fight->cpu, &fight->player, cpu_hit);
    advance_action(&fight->player);
    advance_action(&fight->cpu);
    update_pose(&fight->player, player_x, player_depth, 0);
    update_pose(&fight->cpu, cpu_x, cpu_depth, 0);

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
