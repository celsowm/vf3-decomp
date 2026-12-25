/* Controller commands, buffering and escape input. */
#include "fight_internal.h"

#include <limits.h>
#include <stddef.h>

static const uint32_t direction_buttons = VF3_NATIVE_MOVE_RIGHT | VF3_NATIVE_MOVE_LEFT |
                                          VF3_NATIVE_MOVE_FWD | VF3_NATIVE_MOVE_BACK;

static uint32_t command_direction(uint32_t input)
{
    const uint32_t horizontal = VF3_NATIVE_MOVE_RIGHT | VF3_NATIVE_MOVE_LEFT;
    const uint32_t depth = VF3_NATIVE_MOVE_FWD | VF3_NATIVE_MOVE_BACK;
    uint32_t direction = input & direction_buttons;
    if ((direction & horizontal) == horizontal)
        direction &= ~horizontal;
    if ((direction & depth) == depth)
        direction &= ~depth;
    return direction;
}

static bool matches_command(const vf3_native_direction_history *history,
                            const vf3_native_preview_command *command)
{
    const unsigned capacity = VF3_NATIVE_PREVIEW_DIRECTION_WINDOW;
    if (!command->direction_count)
        return !command->directions && !command->window;
    if (!command->directions ||
        command->direction_count > command->window || command->window > capacity)
        return false;
    const unsigned samples = command->window < history->count ? command->window : history->count;
    unsigned remaining = command->direction_count;
    unsigned index = history->next;
    uint32_t previous = UINT32_MAX;
    for (unsigned tick = 0; tick < samples; ++tick) {
        index = (index + capacity - 1) % capacity;
        const uint32_t direction = history->samples[index];
        if (direction == previous)
            continue;
        if (direction != command->directions[--remaining])
            return false;
        if (!remaining)
            return true;
        previous = direction;
    }
    return false;
}

bool vf3_native_preview_command_valid(const vf3_native_preview_command *command)
{
    if (!command || !vf3_fight_is_attack(command->action) || !vf3_fight_is_attack(command->trigger) ||
        (command->chain_from && command->chain_first >= command->chain_end) ||
        (!command->chain_from && (command->chain_first || command->chain_end)) ||
        (command->chain_at && !command->chain_from) ||
        command->escape_window > INT_MAX ||
        (command->escape_window && command->action != VF3_NATIVE_ACTION_THROW) ||
        (command->throw_reaction && command->action != VF3_NATIVE_ACTION_THROW) ||
        ((command->throw_reaction != NULL) != (command->throw_reaction_ticks != 0)) ||
        ((command->hit_reaction != NULL) != (command->hit_reaction_ticks != 0)) ||
        command->hit_reaction_ticks > INT_MAX ||
        command->throw_reaction_ticks > INT_MAX ||
        command->throw_damage_count > VF3_NATIVE_PREVIEW_EXTRA_HITS ||
        (command->throw_damage_count && (!command->throw_damage || !command->throw_reaction)) ||
        command->extra_hit_count > VF3_NATIVE_PREVIEW_EXTRA_HITS ||
        (command->extra_hit_count && (!command->extra_hits || !command->strike ||
                                     command->action == VF3_NATIVE_ACTION_THROW)))
        return false;
    unsigned previous_delay = 0;
    for (unsigned i = 0; i < command->throw_damage_count; ++i) {
        const vf3_native_throw_damage *event = &command->throw_damage[i];
        if (event->delay <= previous_delay || event->delay >= command->throw_reaction_ticks || event->damage <= 0)
            return false;
        previous_delay = event->delay;
    }
    const vf3_native_strike *strike = command->strike;
    if (!strike)
        return true;
    if (strike->first >= strike->end || strike->end > strike->duration ||
        strike->duration > INT_MAX || strike->damage < 0 || strike->damage > INT_MAX / 2)
        return false;
    unsigned previous_end = strike->end;
    for (unsigned i = 0; i < command->extra_hit_count; ++i) {
        const vf3_native_hit_window *hit = &command->extra_hits[i];
        if (hit->first < previous_end || hit->first >= hit->end || hit->end > strike->duration ||
            hit->damage < 0 || hit->damage > INT_MAX / 2)
            return false;
        previous_end = hit->end;
    }
    return true;
}

static bool chain_allowed(const vf3_native_fighter *fighter, const vf3_native_preview_command *command)
{
    if (command && command->chain_at && fighter->combo_count)
        return fighter->combo_count < VF3_NATIVE_COMBO_PENDING &&
            fighter->combo[fighter->combo_count - 1]->id == command->chain_from;
    return command && command->chain_from && fighter->active_preview_command &&
        fighter->active_preview_command->id == command->chain_from &&
        (unsigned)fighter->action_frame >= command->chain_first &&
        (unsigned)fighter->action_frame < command->chain_end;
}

static vf3_native_attack_request attack_command(const vf3_native_fighter *fighter, uint32_t input,
    uint32_t *previous_buttons, vf3_native_direction_history *history)
{
    const uint32_t chord = VF3_NATIVE_PUNCH | VF3_NATIVE_GUARD;
    const uint32_t buttons = input & (chord | VF3_NATIVE_KICK | VF3_NATIVE_THROW);
    const uint32_t pressed = buttons & ~*previous_buttons;
    *previous_buttons = buttons;

    vf3_native_attack_request request = {0};
    if ((pressed & VF3_NATIVE_THROW) || ((buttons & chord) == chord && (pressed & chord)))
        request.action = VF3_NATIVE_ACTION_THROW;
    else if (pressed & VF3_NATIVE_KICK)
        request.action = VF3_NATIVE_ACTION_KICK;
    else if (pressed & VF3_NATIVE_PUNCH)
        request.action = VF3_NATIVE_ACTION_PUNCH;

    if (!fighter->preview_commands || !fighter->preview_command_count) {
        history->count = 0;
        return request;
    }
    const unsigned capacity = VF3_NATIVE_PREVIEW_DIRECTION_WINDOW;
    history->samples[history->next] = command_direction(input);
    history->next = (history->next + 1) % capacity;
    if (history->count < capacity)
        ++history->count;
    if (request.action == VF3_NATIVE_IDLE)
        return request;
    for (unsigned i = 0; i < fighter->preview_command_count; ++i) {
        const vf3_native_preview_command *command = &fighter->preview_commands[i];
        if (command->trigger == request.action && vf3_native_preview_command_valid(command) &&
            (!command->chain_from || chain_allowed(fighter, command)) &&
            matches_command(history, command)) {
            history->count = 0;
            return (vf3_native_attack_request){command->action, command->strike, command->motion, command};
        }
    }
    return request;
}

/* Start the oldest waiting combo move once its parent reaches the tick. A
 * parent that ended or was interrupted takes the waiting presses with it. */
static bool release_combo(vf3_native_fighter *fighter)
{
    if (!fighter->combo_count)
        return false;
    const vf3_native_preview_command *next = fighter->combo[0];
    const vf3_native_preview_command *parent = fighter->active_preview_command;
    if (!parent || parent->id != next->chain_from) {
        fighter->combo_count = 0;
        return false;
    }
    if ((unsigned)fighter->action_frame < next->chain_at)
        return false;
    for (unsigned i = 1; i < fighter->combo_count; ++i)
        fighter->combo[i - 1] = fighter->combo[i];
    --fighter->combo_count;
    vf3_fight_start_attack(fighter,
        (vf3_native_attack_request){next->action, next->strike, next->motion, next});
    return true;
}

static void step_controlled_attack(vf3_native_fighter *player, vf3_native_attack_request request,
                                   vf3_native_attack_request *queued)
{
    const bool attacking = vf3_fight_is_attack(player->action);
    const bool released = release_combo(player);
    const bool fresh = request.action != VF3_NATIVE_IDLE;
    if (!fresh && queued->command && queued->command->chain_from) {
        request = *queued;
        *queued = (vf3_native_attack_request){0};
    }
    if (chain_allowed(player, request.command)) {
        *queued = (vf3_native_attack_request){0};
        if (request.command->chain_at)
            player->combo[player->combo_count++] = request.command;
        else
            vf3_fight_start_attack(player, request);
        return;
    }
    if (released || (request.command && request.command->chain_from))
        return;
    if (attacking && (unsigned)player->action_frame >= vf3_fight_last_active_end(player) &&
        request.action != VF3_NATIVE_IDLE)
        *queued = request;
    if (!vf3_fight_can_act(player)) {
        if (!attacking)
            *queued = (vf3_native_attack_request){0};
        return;
    }
    if (request.action == VF3_NATIVE_IDLE)
        request = *queued;
    *queued = (vf3_native_attack_request){0};
    if (request.action != VF3_NATIVE_IDLE)
        vf3_fight_start_attack(player, request);
}

vf3_native_pose_state vf3_fight_step_controlled(vf3_native_fight *fight,
    vf3_native_fighter *fighter, uint32_t input, uint32_t *previous_direction,
    uint32_t *previous_attack_buttons, vf3_native_attack_request *queued,
    vf3_native_direction_history *history)
{
    /* With a clip bank, locomotion samples the previous tick's direction. */
    const uint32_t movement = fight->step_distance ? *previous_direction : input;
    *previous_direction = input & direction_buttons;
    const int horizontal = !!(movement & VF3_NATIVE_MOVE_RIGHT) - !!(movement & VF3_NATIVE_MOVE_LEFT);
    const int depth = !!(movement & VF3_NATIVE_MOVE_FWD) - !!(movement & VF3_NATIVE_MOVE_BACK);
    fighter->guarding = !!(input & VF3_NATIVE_GUARD) && vf3_fight_can_act(fighter);
    step_controlled_attack(fighter, attack_command(fighter, input, previous_attack_buttons, history), queued);
    /* Taps are read from this tick's input, not the delayed walking one. */
    vf3_native_pose_state dash;
    if (vf3_fight_step_dash(fight, fighter,
            !!(input & VF3_NATIVE_MOVE_RIGHT) - !!(input & VF3_NATIVE_MOVE_LEFT), &dash))
        return dash;
    return fighter->guarding ? VF3_NATIVE_POSE_IDLE
        : vf3_fight_move_fighter(fight, fighter, horizontal * fighter->facing, depth);
}

void vf3_fight_sample_hitstop_input(const vf3_native_fighter *fighter, uint32_t input,
    uint32_t *previous_direction, uint32_t *previous_attack_buttons, vf3_native_attack_request *queued,
    vf3_native_direction_history *history)
{
    *previous_direction = input & direction_buttons;
    const vf3_native_attack_request request =
        attack_command(fighter, input, previous_attack_buttons, history);
    const bool attacking = vf3_fight_is_attack(fighter->action);
    if (request.action != VF3_NATIVE_IDLE && !fighter->reaction_queued &&
        (chain_allowed(fighter, request.command) || vf3_fight_can_act(fighter) ||
         (attacking && (fighter->action_hit ||
          (unsigned)fighter->action_frame >= vf3_fight_last_active_end(fighter)))))
        *queued = request;
}

void vf3_fight_sample_escape(vf3_native_fighter *fighter, uint32_t input)
{
    const bool pressed = (input & VF3_NATIVE_ESCAPE) != 0;
    if (pressed && !fighter->escape_down)
        fighter->escape_age = 1;
    fighter->escape_down = pressed;
}

void vf3_fight_age_escape(vf3_native_fighter *fighter)
{
    if (fighter->escape_age && fighter->escape_age < UINT_MAX)
        ++fighter->escape_age;
}
