/* Match lifecycle and orchestration of each fight tick. */
#include "fight_internal.h"

#include <string.h>

#define ROUND_FRAMES       (99u * 60u)
#define ROUNDS_TO_WIN      2
#define ROUND_END_FRAMES   180u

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
    fight->round_winner = winner > 0 ? 1 : winner < 0 ? -1 : 0;
    if (winner) (winner > 0 ? &fight->player : &fight->cpu)->guarding = 0;
    fight->phase = VF3_NATIVE_ROUND_END;
    fight->phase_frames = 0;
    fight->player.stride_x = fight->player.stride_depth = 0.0f;
    fight->cpu.stride_x = fight->cpu.stride_depth = 0.0f;
    if (winner > 0) ++fight->player.rounds;
    if (winner < 0) ++fight->cpu.rounds;
}

static void reset_round_fighter(vf3_native_fighter *fighter, float x, int facing, int health)
{
    fighter->x = x;
    fighter->depth = 0.5f;
    fighter->stride_x = fighter->stride_depth = 0.0f;
    fighter->depth_step_frame = 0;
    fighter->depth_step_direction = 0;
    fighter->health = health;
    fighter->facing = facing;
    fighter->action = VF3_NATIVE_IDLE;
    fighter->active_preview_strike = NULL;
    fighter->active_preview_motion = NULL;
    fighter->dashing = NULL;
    fighter->dash_tick = 0;
    fighter->tap_direction = fighter->held_direction = 0;
    fighter->active_preview_command = NULL;
    fighter->preview_reaction_ticks = 0;
    fighter->preview_throw = NULL;
    fighter->throw_path = NULL;
    fighter->clip_start = 0;
    fighter->throw_range = fighter->throw_catch = VF3_NATIVE_THROW_UNKNOWN;
    fighter->escape_age = 0;
    fighter->reaction_pose = VF3_NATIVE_POSE_IDLE;
    fighter->reaction_queued = false;
    fighter->action_frame = 0;
    fighter->action_hit = 0;
    fighter->guarding = 0;
    fighter->pose = VF3_NATIVE_POSE_IDLE;
    fighter->pose_frame = 0;
}

static void reset_round(vf3_native_fight *fight)
{
    fight->round_result = VF3_NATIVE_RESULT_NONE;
    fight->hitstop_remaining = 0;
    /* ST01 actors open one world unit to either side of the centerline. */
    reset_round_fighter(&fight->player, 0.5f - 1.0f / VF3_NATIVE_RING_SCENE_WIDTH, 1, fight->health_limit);
    reset_round_fighter(&fight->cpu, 0.5f + 1.0f / VF3_NATIVE_RING_SCENE_WIDTH, -1,
                        fight->cpu_health_limit ? fight->cpu_health_limit : fight->health_limit);
    fight->timer_frames = fight->round_time_frames;
    fight->phase_frames = 0;
    fight->cpu_think_frames = 0;
    fight->cpu_move = 0;
    fight->cpu_depth = 0;
    fight->previous_attack_buttons = 0;
    fight->queued_attack = (vf3_native_attack_request){0};
    fight->previous_direction = 0;
    fight->player_direction_history.count = 0;
    fight->previous_opponent_attack_buttons = 0;
    fight->queued_opponent_attack = (vf3_native_attack_request){0};
    fight->previous_opponent_direction = 0;
    fight->opponent_direction_history.count = 0;
    fight->round_started = 1;
    vf3_fight_update_facing(fight);
}

static void begin_match(vf3_native_fight *fight)
{
    fight->round_number = 1;
    fight->sudden_death = false;
    fight->player.rounds = 0;
    fight->cpu.rounds = 0;
    reset_round(fight);
    fight->phase = VF3_NATIVE_FIGHT;
}

void vf3_native_fight_init(vf3_native_fight *fight)
{
    memset(fight, 0, sizeof *fight);
    fight->health_limit = 100;
    fight->round_time_frames = ROUND_FRAMES;
    fight->rounds_to_win = ROUNDS_TO_WIN;
    fight->cpu.fighter_kind = 7;
    fight->preview_units_per_ring_unit = 1.0f;
    begin_match(fight);
}

/* After a round both stand still, except that the winner finishes what they
 * were doing and then holds the win pose. */
static void pose_after_round(vf3_native_fight *fight)
{
    vf3_native_fighter *fighters[] = {&fight->player, &fight->cpu};
    for (int side = 0; side < 2; ++side) {
        const int won = fight->round_winner == (side ? -1 : 1);
        if (won) vf3_fight_advance_action(fighters[side]);
        vf3_fight_update_pose(fighters[side], won ? VF3_NATIVE_POSE_WIN : VF3_NATIVE_POSE_IDLE, 1);
    }
}

static void step_round_end(vf3_native_fight *fight, uint32_t input)
{
    ++fight->phase_frames;
    if (fight->player.rounds >= fight->rounds_to_win ||
        fight->cpu.rounds >= fight->rounds_to_win) {
        fight->phase = VF3_NATIVE_MATCH_END;
        fight->phase_frames = 0;
    } else if (fight->phase_frames >= ROUND_END_FRAMES || (input & VF3_NATIVE_START)) {
        /* The preview plays a draw again; a played match has counted it. */
        if (fight->round_result != VF3_NATIVE_RESULT_DRAW || fight->draws_count) ++fight->round_number;
        reset_round(fight);
        fight->phase = VF3_NATIVE_FIGHT;
    }
}

static void step_active_round(vf3_native_fight *fight, uint32_t input, const uint32_t *opponent_input,
                              vf3_native_contact_test contact, void *context)
{
    if (fight->timer_frames) --fight->timer_frames;
    const vf3_native_pose_state player_step = vf3_fight_step_controlled(fight, &fight->player, input,
        &fight->previous_direction, &fight->previous_attack_buttons, &fight->queued_attack,
        &fight->player_direction_history);
    const vf3_native_pose_state cpu_step = opponent_input
        ? vf3_fight_step_controlled(fight, &fight->cpu, *opponent_input, &fight->previous_opponent_direction,
                          &fight->previous_opponent_attack_buttons, &fight->queued_opponent_attack,
                          &fight->opponent_direction_history)
        : vf3_fight_step_cpu(fight);
    vf3_fight_travel_attack(fight, &fight->player);
    vf3_fight_travel_attack(fight, &fight->cpu);
    if (!fight->retail_push)
        vf3_fight_separate_grounded_fighters(fight);
    vf3_fight_update_facing(fight);
    vf3_fight_update_pose(&fight->player, player_step, 1);
    vf3_fight_update_pose(&fight->cpu, cpu_step, 1);
    const vf3_fight_contact_result contact_result = vf3_fight_resolve_contacts(fight, contact, context);
    vf3_fight_age_escape(&fight->player);
    vf3_fight_age_escape(&fight->cpu);
    if (contact_result.player_interrupted)
        fight->queued_attack = (vf3_native_attack_request){0};
    if (contact_result.opponent_interrupted)
        fight->queued_opponent_attack = (vf3_native_attack_request){0};
    vf3_fight_advance_action(&fight->player);
    vf3_fight_advance_action(&fight->cpu);
    vf3_fight_update_pose(&fight->player, player_step, 0);
    vf3_fight_update_pose(&fight->cpu, cpu_step, 0);

    const vf3_native_round_result player_defeat = defeat(&fight->player);
    const vf3_native_round_result cpu_defeat = defeat(&fight->cpu);
    if (player_defeat && cpu_defeat) end_round(fight, VF3_NATIVE_RESULT_DRAW, 0);
    else if (player_defeat) end_round(fight, player_defeat, -1);
    else if (cpu_defeat) end_round(fight, cpu_defeat, 1);
    else if (!fight->timer_frames) {
        const int health_lead = fight->player.health - fight->cpu.health;
        end_round(fight, health_lead ? VF3_NATIVE_RESULT_TIMEOUT : VF3_NATIVE_RESULT_DRAW,
                  health_lead);
    } else {
        fight->hitstop_remaining = contact_result.hitstop;
    }
}

static void step_fight(vf3_native_fight *fight, uint32_t input, const uint32_t *opponent_input,
                       vf3_native_contact_test contact, void *context)
{
    fight->player_contact = (vf3_native_contact_event){0};
    fight->cpu_contact = (vf3_native_contact_event){0};
    fight->player.preview_throw_damage_taken = 0;
    fight->cpu.preview_throw_damage_taken = 0;
    fight->player.started_move_id = 0;
    fight->cpu.started_move_id = 0;
    fight->round_started = 0;
    fight->hitstop_tick = false;
    const int start_pressed = (input & VF3_NATIVE_START) && !fight->start_down;
    const int rematch_pressed = (input & VF3_NATIVE_REMATCH) && !fight->rematch_down;
    fight->start_down = !!(input & VF3_NATIVE_START);
    fight->rematch_down = !!(input & VF3_NATIVE_REMATCH);
    if (!opponent_input) {
        fight->opponent_direction_history.count = 0;
        fight->previous_opponent_attack_buttons = 0;
        fight->previous_opponent_direction = 0;
        fight->queued_opponent_attack = (vf3_native_attack_request){0};
        fight->cpu.escape_age = 0;
    }

    if (rematch_pressed) {
        begin_match(fight);
        return;
    }

    if (fight->phase == VF3_NATIVE_TITLE) {
        if (start_pressed) begin_match(fight);
        return;
    }
    if (fight->phase == VF3_NATIVE_FIGHT) {
        vf3_fight_sample_escape(&fight->player, input);
        vf3_fight_sample_escape(&fight->cpu, opponent_input ? *opponent_input : 0);
    }
    if (fight->phase == VF3_NATIVE_FIGHT && fight->hitstop_remaining) {
        fight->hitstop_tick = true;
        --fight->hitstop_remaining;
        vf3_fight_sample_hitstop_input(&fight->player, input, &fight->previous_direction,
            &fight->previous_attack_buttons, &fight->queued_attack, &fight->player_direction_history);
        if (opponent_input)
            vf3_fight_sample_hitstop_input(&fight->cpu, *opponent_input, &fight->previous_opponent_direction,
                &fight->previous_opponent_attack_buttons, &fight->queued_opponent_attack,
                &fight->opponent_direction_history);
        return;
    }
    vf3_fight_install_queued_reaction(&fight->player);
    vf3_fight_install_queued_reaction(&fight->cpu);
    if (fight->phase == VF3_NATIVE_MATCH_END) {
        if (start_pressed) begin_match(fight);
        else pose_after_round(fight);
        return;
    }
    if (fight->phase == VF3_NATIVE_ROUND_END) {
        pose_after_round(fight);
        step_round_end(fight, start_pressed ? VF3_NATIVE_START : 0u);
        return;
    }

    step_active_round(fight, input, opponent_input, contact, context);
}

/* 0x0C098C62: a draw is a point for both.  Where that would end the match for
 * both, one more round decides it, and the player has it if that is even too. */
static void draw_played(vf3_native_fight *fight)
{
    end_round(fight, VF3_NATIVE_RESULT_DRAW, 0);
    fight->draws_count = true;
    if (fight->player.rounds + 1 < fight->rounds_to_win || fight->cpu.rounds + 1 < fight->rounds_to_win) {
        ++fight->player.rounds;
        ++fight->cpu.rounds;
    } else if (fight->sudden_death) {
        ++fight->player.rounds;
    } else {
        fight->sudden_death = true;
    }
}

void vf3_native_fight_step_played(vf3_native_fight *fight, uint32_t input,
                                  const vf3_native_played_round *round)
{
    const int start_pressed = (input & VF3_NATIVE_START) && !fight->start_down;
    const int rematch_pressed = (input & VF3_NATIVE_REMATCH) && !fight->rematch_down;
    fight->start_down = !!(input & VF3_NATIVE_START);
    fight->rematch_down = !!(input & VF3_NATIVE_REMATCH);
    fight->player_contact = fight->cpu_contact = (vf3_native_contact_event){0};
    fight->round_started = 0;
    fight->hitstop_tick = false;
    fight->hitstop_remaining = 0;
    if (rematch_pressed || (start_pressed &&
            (fight->phase == VF3_NATIVE_TITLE || fight->phase == VF3_NATIVE_MATCH_END))) {
        begin_match(fight);
    } else if (fight->phase == VF3_NATIVE_ROUND_END) {
        step_round_end(fight, start_pressed ? VF3_NATIVE_START : 0u);
    } else if (fight->phase == VF3_NATIVE_FIGHT) {
        if (fight->ready_frames) {
            --fight->ready_frames;
            return;
        }
        if (fight->timer_frames) --fight->timer_frames;
        fight->player.health = round->health[0];
        fight->cpu.health = round->health[1];
        const int lead = round->health[0] - round->health[1];
        const bool lost = round->down[0] || round->out[0], won = round->down[1] || round->out[1];
        if (lost && won)
            draw_played(fight);
        else if (lost || won)
            end_round(fight, round->out[lost ? 0 : 1] ? VF3_NATIVE_RESULT_RING_OUT
                                                      : VF3_NATIVE_RESULT_KNOCKOUT, lost ? -1 : 1);
        else if (!fight->timer_frames && lead)
            end_round(fight, VF3_NATIVE_RESULT_TIMEOUT, lead);
        else if (!fight->timer_frames)
            draw_played(fight);
    }
}

void vf3_native_fight_step_with_contact(vf3_native_fight *fight, uint32_t input,
                                       vf3_native_contact_test contact, void *context)
{
    step_fight(fight, input, NULL, contact, context);
}

void vf3_native_fight_step_pair(vf3_native_fight *fight, uint32_t input,
                               uint32_t opponent_input,
                               vf3_native_contact_test contact, void *context)
{
    step_fight(fight, input, &opponent_input, contact, context);
}

void vf3_native_fight_step(vf3_native_fight *fight, uint32_t input)
{
    vf3_native_fight_step_with_contact(fight, input, NULL, NULL);
}
