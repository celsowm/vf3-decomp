#ifndef VF3_NATIVE_FIGHT_H
#define VF3_NATIVE_FIGHT_H

#include <stdbool.h>
#include <stdint.h>

#define VF3_NATIVE_RING_LEFT  0.09f
#define VF3_NATIVE_RING_RIGHT 0.91f
#define VF3_NATIVE_RING_REAR  0.16f
#define VF3_NATIVE_RING_FRONT 0.84f
#define VF3_NATIVE_RING_SCENE_WIDTH 18.0f
#define VF3_NATIVE_RING_SCENE_DEPTH 15.8f
#define VF3_NATIVE_PREVIEW_LAUNCH_CYCLE 99u
#define VF3_NATIVE_COUNTER_STAGGER_CYCLE 31u
#define VF3_NATIVE_COUNTER_FALL_CYCLE 90u
#define VF3_NATIVE_COUNTER_LOW_FALL_CYCLE 88u

typedef enum {
    VF3_NATIVE_TITLE = 0,
    VF3_NATIVE_FIGHT,
    VF3_NATIVE_ROUND_END,
    VF3_NATIVE_MATCH_END
} vf3_native_phase;

typedef enum {
    VF3_NATIVE_RESULT_NONE = 0,
    VF3_NATIVE_RESULT_KNOCKOUT,
    VF3_NATIVE_RESULT_RING_OUT,
    VF3_NATIVE_RESULT_TIMEOUT,
    VF3_NATIVE_RESULT_DRAW
} vf3_native_round_result;

typedef enum {
    VF3_NATIVE_IDLE = 0,
    VF3_NATIVE_ACTION_PUNCH,
    VF3_NATIVE_ACTION_KICK,
    VF3_NATIVE_ACTION_THROW,
    VF3_NATIVE_HIT,
    VF3_NATIVE_KNOCKOUT,
    VF3_NATIVE_LAUNCHED
} vf3_native_action;

enum { VF3_NATIVE_BASIC_STRIKES = 2 };

typedef struct {
    unsigned first, end, duration;
    int damage;
    bool counter_vulnerable;
    uint32_t hit_flags;
} vf3_native_strike;

/* Timing used by the preview simulation and its motion player. */
int vf3_native_fight_action_timing(vf3_native_action action,
                                   unsigned *impact, unsigned *duration);

typedef struct {
    vf3_native_action attack;
    uint8_t blocked;
} vf3_native_contact_event;

typedef enum {
    VF3_NATIVE_POSE_IDLE = 0,
    VF3_NATIVE_POSE_ADVANCE,
    VF3_NATIVE_POSE_RETREAT,
    VF3_NATIVE_POSE_STEP_FORWARD,
    VF3_NATIVE_POSE_STEP_BACK,
    VF3_NATIVE_POSE_GUARD,
    VF3_NATIVE_POSE_GUARD_ENTRY,
    VF3_NATIVE_POSE_GUARD_HOLD,
    VF3_NATIVE_POSE_PUNCH,
    VF3_NATIVE_POSE_KICK,
    VF3_NATIVE_POSE_THROW,
    VF3_NATIVE_POSE_HIT,
    VF3_NATIVE_POSE_KNOCKOUT,
    VF3_NATIVE_POSE_RECOVERY,
    VF3_NATIVE_POSE_LAUNCHED,
    VF3_NATIVE_POSE_COUNTER_STAGGER,
    VF3_NATIVE_POSE_COUNTER_FALL,
    VF3_NATIVE_POSE_COUNTER_LOW_FALL,
    VF3_NATIVE_POSE_COUNT
} vf3_native_pose_state;

typedef struct {
    float x;                 /* stage position, 0..1 */
    float depth;             /* 0 is rear, 1 is front */
    float stride_x, stride_depth; /* travel relative to the current step origin */
    int health;
    int rounds;
    int facing;              /* -1 left, +1 right */
    uint8_t fighter_kind;    /* retail actor +0x61 pose-table selector */
    const vf3_native_strike *strikes; /* punch and kick records for this fighter */
    int guarding;
    int action_frame;
    int action_hit;
    vf3_native_action action;
    vf3_native_pose_state reaction_pose;
    bool reaction_queued;
    float reaction_x, reaction_depth;
    vf3_native_pose_state pose;
    uint32_t pose_frame;
} vf3_native_fighter;

const vf3_native_strike *vf3_native_fight_strike(const vf3_native_fighter *fighter);

/* Sample the world-space travel of a locomotion clip at a given tick.
 * Report the number of intervals in its cycle through period. */
typedef float (*vf3_native_step_distance)(const void *context, uint8_t kind,
    vf3_native_pose_state pose, uint32_t frame, unsigned *period);
typedef float (*vf3_native_ground_height)(const void *context, const vf3_native_fighter *fighter);

typedef struct {
    vf3_native_phase phase;
    vf3_native_round_result round_result;
    vf3_native_fighter player;
    vf3_native_fighter cpu;
    unsigned round_number;
    int health_limit;
    unsigned timer_frames;
    unsigned phase_frames;
    unsigned cpu_think_frames;
    unsigned cpu_move;
    unsigned cpu_depth;
    uint32_t previous_attack_buttons;
    vf3_native_action queued_attack;
    uint32_t previous_direction;
    unsigned start_down;
    unsigned rematch_down;
    vf3_native_contact_event player_contact, cpu_contact;
    int round_started;
    /* Conversion used by the standalone preview capsules and AI ranges. */
    float preview_units_per_ring_unit;
    vf3_native_step_distance step_distance;
    const void *step_distance_context;
    vf3_native_ground_height ground_height;
    const void *ground_height_context;
} vf3_native_fight;

enum {
    VF3_NATIVE_MOVE_LEFT  = 1u << 0,
    VF3_NATIVE_MOVE_RIGHT = 1u << 1,
    VF3_NATIVE_MOVE_BACK  = 1u << 2,
    VF3_NATIVE_MOVE_FWD   = 1u << 3,
    VF3_NATIVE_PUNCH      = 1u << 4,
    VF3_NATIVE_KICK       = 1u << 5,
    VF3_NATIVE_GUARD      = 1u << 6,
    VF3_NATIVE_START      = 1u << 7,
    VF3_NATIVE_REMATCH    = 1u << 8,
    VF3_NATIVE_THROW      = 1u << 9
};

void vf3_native_fight_init(vf3_native_fight *fight);
void vf3_native_fight_step(vf3_native_fight *fight, uint32_t input);

typedef struct {
    float defender_clearance;
    float defender_attachment_x, defender_attachment_z;
    bool has_defender_attachment;
} vf3_native_contact_geometry;

/* Called during an active attack after movement and facing are resolved.
 * Return 0 for a miss, 1 for contact, or -1 to use the preview capsules.
 * A provider can supply the defender's attachment 10 X/Z in stage units
 * and, for a kick, its Y above the terrain at the attacker's attachment 10.
 * The fight still owns attack timing, guard, damage and round transitions. */
typedef int (*vf3_native_contact_test)(void *context,
    const vf3_native_fighter *attacker, const vf3_native_fighter *defender,
    vf3_native_contact_geometry *geometry);
void vf3_native_fight_step_with_contact(vf3_native_fight *fight, uint32_t input,
                                      vf3_native_contact_test contact,
                                      void *context);

#endif
