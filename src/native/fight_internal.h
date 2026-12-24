#ifndef VF3_NATIVE_FIGHT_INTERNAL_H
#define VF3_NATIVE_FIGHT_INTERNAL_H

#include "fight.h"

#define VF3_FIGHT_DEPTH_STEP 0.0037f

static inline bool vf3_fight_can_act(const vf3_native_fighter *fighter)
{
    return fighter->action == VF3_NATIVE_IDLE;
}

static inline bool vf3_fight_is_attack(vf3_native_action action)
{
    return action >= VF3_NATIVE_ACTION_PUNCH && action <= VF3_NATIVE_ACTION_THROW;
}

typedef struct {
    bool player_interrupted;
    bool opponent_interrupted;
    unsigned hitstop;
} vf3_fight_contact_result;

void vf3_fight_start_attack(vf3_native_fighter *fighter, vf3_native_attack_request request);
unsigned vf3_fight_last_active_end(const vf3_native_fighter *fighter);
bool vf3_fight_attack_blockable(vf3_native_action action);
bool vf3_fight_attack_reaches(vf3_native_action action, float distance, float lane);
vf3_fight_contact_result vf3_fight_resolve_contacts(vf3_native_fight *fight,
                                                  vf3_native_contact_test contact, void *context);
void vf3_fight_install_queued_reaction(vf3_native_fighter *fighter);
void vf3_fight_advance_action(vf3_native_fighter *fighter);

vf3_native_pose_state vf3_fight_step_controlled(vf3_native_fight *fight,
    vf3_native_fighter *fighter, uint32_t input, uint32_t *previous_direction,
    uint32_t *previous_attack_buttons, vf3_native_attack_request *queued,
    vf3_native_direction_history *history);
void vf3_fight_sample_hitstop_input(const vf3_native_fighter *fighter, uint32_t input,
    uint32_t *previous_direction, uint32_t *previous_attack_buttons, vf3_native_attack_request *queued,
    vf3_native_direction_history *history);
void vf3_fight_sample_escape(vf3_native_fighter *fighter, uint32_t input);
void vf3_fight_age_escape(vf3_native_fighter *fighter);

vf3_native_pose_state vf3_fight_step_cpu(vf3_native_fight *fight);

void vf3_fight_end_dash(vf3_native_fighter *fighter);
/* Read the taps and run a dash; false leaves the tick to walking. */
bool vf3_fight_step_dash(const vf3_native_fight *fight, vf3_native_fighter *fighter,
    int horizontal, vf3_native_pose_state *pose);
vf3_native_pose_state vf3_fight_move_fighter(const vf3_native_fight *fight,
    vf3_native_fighter *fighter, int direction, int depth_direction);
void vf3_fight_update_facing(vf3_native_fight *fight);
void vf3_fight_travel_attack(const vf3_native_fight *fight, vf3_native_fighter *fighter);
void vf3_fight_separate_grounded_fighters(vf3_native_fight *fight);
void vf3_fight_update_pose(vf3_native_fighter *fighter, vf3_native_pose_state locomotion, int tick);

#endif
