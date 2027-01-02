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
#define VF3_NATIVE_THROW_STAGES 2

/* Where a fighter stands during a catch, one entry per action tick, in scene
 * units from the thrower's position at the catch. [0] is along the thrower's
 * facing, [1] is to the side (the thrower's local X). */
typedef struct {
    const float (*points)[2];
    unsigned ticks;
    /* How far ahead of its root the caught fighter's first clip starts. Set
     * on the victim's path: the catch puts both roots that far behind it. */
    float reach;
} vf3_native_throw_path;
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

enum { VF3_NATIVE_PREVIEW_DIRECTION_WINDOW = 32 };
enum { VF3_NATIVE_PREVIEW_EXTRA_HITS = 8 };

typedef struct {
    uint32_t samples[VF3_NATIVE_PREVIEW_DIRECTION_WINDOW];
    unsigned next, count;
} vf3_native_direction_history;

/* A retail dash: the clip and how far it has gone on each of its ticks,
 * in scene units towards the opponent (negative backs away). */
typedef struct {
    const struct vf3_native_move_motion *motion;
    const float *travel;
    unsigned ticks;
} vf3_native_dash;

/* A second tap of a direction this many ticks after the first still dashes;
 * measured in retail, one more gives a second step (docs/re/cpu_ai_recon.md). */
enum { VF3_NATIVE_DASH_TAP_TICKS = 16, VF3_NATIVE_DASH_FORWARD = 0,
       VF3_NATIVE_DASH_BACK = 1, VF3_NATIVE_DASHES = 2 };

typedef struct {
    unsigned first, end, duration;
    int damage;
    bool counter_vulnerable;
    uint32_t hit_flags;
} vf3_native_strike;

struct vf3_native_move_motion;

typedef struct {
    unsigned first, end;
    int damage;
} vf3_native_hit_window;

typedef struct {
    unsigned delay;
    int damage;
} vf3_native_throw_damage;

typedef struct {
    const uint32_t *directions;
    unsigned direction_count;
    unsigned window;
    vf3_native_action trigger, action;
    /* Optional timing, damage and clip for the selected attack. */
    const vf3_native_strike *strike;
    const struct vf3_native_move_motion *motion;
    /* A nonzero chain_from selects the active command ID on [chain_first, chain_end). */
    unsigned id, chain_from, chain_first, chain_end;
    /* Optional later, nonoverlapping windows for punches and kicks. */
    const vf3_native_hit_window *extra_hits;
    unsigned extra_hit_count;
    /* Live ticks of advance input accepted for escaping a standing throw. */
    unsigned escape_window;
    /* Optional reaction played by the target of a successful throw. */
    const struct vf3_native_move_motion *throw_reaction;
    unsigned throw_reaction_ticks;
    /* Recorded reaction to this strike: the defender plays the clip, moves
     * with its root and slides away by hit_push on the first tick, two thirds
     * of the previous slide on each later one. */
    const struct vf3_native_move_motion *hit_reaction;
    unsigned hit_reaction_ticks;
    float hit_push; /* scene units */
    /* Optional catch choreography: both paths, and the victim's later clips
     * with the reaction tick each one starts on. */
    const vf3_native_throw_path *throw_path, *throw_victim_path;
    const struct vf3_native_move_motion *throw_follow[VF3_NATIVE_THROW_STAGES];
    unsigned throw_follow_start[VF3_NATIVE_THROW_STAGES];
    const struct vf3_native_move_motion *thrower_follow[VF3_NATIVE_THROW_STAGES];
    unsigned thrower_follow_start[VF3_NATIVE_THROW_STAGES];
    unsigned throw_turn_tick; /* the victim faces back from here; 0 never */
    const vf3_native_throw_damage *throw_damage;
    unsigned throw_damage_count;
    /* Retail keeps a combo press and starts it on this tick of chain_from;
     * 0 switches moves on the press. */
    unsigned chain_at;
} vf3_native_preview_command;

enum { VF3_NATIVE_COMBO_PENDING = 3 };

enum {
    VF3_NATIVE_THROW_UNKNOWN,
    VF3_NATIVE_THROW_OUT_OF_RANGE,
    VF3_NATIVE_THROW_IN_RANGE
};

typedef struct {
    vf3_native_action action;
    const vf3_native_strike *strike;
    const struct vf3_native_move_motion *motion;
    const vf3_native_preview_command *command;
} vf3_native_attack_request;

bool vf3_native_preview_command_valid(const vf3_native_preview_command *command);

/* Timing used by the preview simulation and its motion player. */
int vf3_native_fight_action_timing(vf3_native_action action,
                                   unsigned *impact, unsigned *duration);

typedef struct {
    vf3_native_action attack;
    uint8_t blocked;
    bool counter;
    int damage; /* Actual life removed, including clamping at zero. */
    bool escaped;
    unsigned move_id, window;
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
    VF3_NATIVE_POSE_WIN,     /* the winner of a round, once their last action ends */
    VF3_NATIVE_POSE_COUNT
} vf3_native_pose_state;

typedef struct {
    float x;                 /* stage position, 0..1 */
    float depth;             /* 0 is rear, 1 is front */
    float stride_x, stride_depth; /* travel relative to the current step origin */
    uint32_t depth_step_frame;
    int depth_step_direction;
    int health;
    int rounds;
    int facing;              /* -1 left, +1 right */
    uint8_t fighter_kind;    /* retail actor +0x61 pose-table selector */
    const vf3_native_strike *strikes; /* punch and kick records for this fighter */
    /* Optional preview rules in priority order. The caller owns the table
     * and its sequences for as long as they are installed. */
    const vf3_native_preview_command *preview_commands;
    unsigned preview_command_count;
    const vf3_native_strike *active_preview_strike;
    const struct vf3_native_move_motion *active_preview_motion;
    const vf3_native_preview_command *active_preview_command;
    unsigned started_move_id; /* Transient event, including one-tick attacks. */
    unsigned last_contact_window;
    unsigned escape_age;
    bool escape_down;
    /* Optional, VF3_NATIVE_DASHES entries owned by the caller. */
    const vf3_native_dash *dashes;
    const vf3_native_dash *dashing;
    unsigned dash_tick;
    float dash_x, dash_depth; /* unit direction towards the opponent at the start */
    int tap_direction, held_direction;
    unsigned tap_age;
    int guarding;
    int action_frame;
    int action_hit;
    vf3_native_action action;
    vf3_native_pose_state reaction_pose;
    unsigned preview_reaction_ticks;
    const vf3_native_preview_command *preview_throw;
    /* Combo presses waiting for their tick, oldest first. */
    const vf3_native_preview_command *combo[VF3_NATIVE_COMBO_PENDING];
    unsigned combo_count;
    bool reaction_travels;          /* playing a recorded reaction */
    float slide_x, slide_depth;     /* its next slide step, ring units */
    /* The retail catch test for this tick, set by the host before the step:
     * VF3_NATIVE_THROW_UNKNOWN leaves the hand contact preview in charge. */
    uint8_t throw_range;
    uint8_t throw_catch; /* throw_range as it was when the throw started */
    /* Optional clip, reaction and damage of this fighter's standing catch. */
    const vf3_native_preview_command *standing_catch;
    int preview_throw_damage_taken;
    /* Set while a catch moves this fighter along its path. */
    const vf3_native_throw_path *throw_path;
    float throw_origin_x, throw_origin_depth;
    int throw_direction;
    float throw_ease; /* the thrower's slide to its root, scene units */
    unsigned clip_start; /* action tick on which the current custom clip began */
    bool reaction_queued;
    float reaction_x, reaction_depth;
    vf3_native_pose_state pose;
    uint32_t pose_frame;
} vf3_native_fighter;

const vf3_native_strike *vf3_native_fight_strike(const vf3_native_fighter *fighter);

/* Sample the world-space travel of a locomotion clip at a given tick.
 * Report the number of intervals in its cycle through period. */
typedef float (*vf3_native_step_distance)(const void *context, const vf3_native_fighter *fighter,
    vf3_native_pose_state pose, uint32_t frame, unsigned *period);
/* World-space travel towards the facing side that the running punch or kick
 * makes on the current action frame. */
typedef float (*vf3_native_attack_travel)(const void *context, const vf3_native_fighter *fighter);
typedef float (*vf3_native_ground_height)(const void *context, const vf3_native_fighter *fighter);

typedef struct {
    vf3_native_phase phase;
    vf3_native_round_result round_result;
    vf3_native_fighter player;
    vf3_native_fighter cpu;
    unsigned round_number;
    int health_limit;
    int cpu_health_limit; /* 0: the same as the player's */
    unsigned timer_frames;
    /* The match rules: a round's length and the rounds that win it.  Set by
     * vf3_native_fight_init; they apply from the next round. */
    unsigned round_time_frames;
    int rounds_to_win;
    unsigned phase_frames;
    unsigned cpu_think_frames;
    unsigned cpu_move;
    unsigned cpu_depth;
    uint32_t previous_attack_buttons;
    vf3_native_attack_request queued_attack;
    uint32_t previous_direction;
    vf3_native_direction_history player_direction_history;
    uint32_t previous_opponent_attack_buttons;
    vf3_native_attack_request queued_opponent_attack;
    uint32_t previous_opponent_direction;
    vf3_native_direction_history opponent_direction_history;
    unsigned start_down;
    unsigned rematch_down;
    vf3_native_contact_event player_contact, cpu_contact;
    int round_started;
    unsigned ready_frames;   /* until the round's "Go"; only played matches have it */
    int round_winner;        /* 1 player, -1 CPU, 0 none; set when a round ends */
    bool sudden_death;       /* a played match was even at its last point */
    bool draws_count;        /* played matches give both a point for a draw */
    /* Optional preview pause after a strike. Zero disables each outcome. */
    unsigned preview_hitstop_hit_ticks, preview_hitstop_block_ticks;
    unsigned hitstop_remaining;
    bool hitstop_tick;
    /* Conversion used by the standalone preview capsules and AI ranges. */
    float preview_units_per_ring_unit;
    vf3_native_step_distance step_distance;
    const void *step_distance_context;
    vf3_native_attack_travel attack_travel; /* optional, attacks stay in place without it */
    const void *attack_travel_context;
    vf3_native_ground_height ground_height;
    const void *ground_height_context;
    /* The host moves overlapping bodies apart (fight_push.h). */
    uint8_t retail_push;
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
    VF3_NATIVE_THROW      = 1u << 9,
    VF3_NATIVE_ESCAPE     = 1u << 10,
    VF3_NATIVE_MOVE_LIST  = 1u << 11,
    VF3_NATIVE_INPUT_MASK = (VF3_NATIVE_MOVE_LIST << 1) - 1u
};

/* A preview sequence lists exact direction masks, oldest first. LEFT and
 * RIGHT are relative to the opponent (retreat and advance); FWD and BACK
 * select stage depth. Diagonals combine axes and zero denotes neutral.
 * Opposite inputs on one axis cancel. Held directions count as one step.
 * The window includes the tick of the trigger and is at most
 * VF3_NATIVE_PREVIEW_DIRECTION_WINDOW samples, including during hitstop.
 * Trigger and action use the existing attack actions (punch/kick/throw).
 * An optional strike uses [first, end) active ticks within duration.
 * The caller owns the strike and motion records through the attack.
 * The base action supplies the geometry profile and reaction. */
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
/* A round played elsewhere (retail/retail_fight.h): this keeps only the match,
 * that is the clock, who lost the round and how, and the screens around it.
 * Play one frame first and pass what came of it.  When round_started is set
 * afterwards, a new round has to begin. */
typedef struct {
    int health[2];
    bool down[2], out[2]; /* the player, then the opponent */
} vf3_native_played_round;
void vf3_native_fight_step_played(vf3_native_fight *fight, uint32_t input,
                                  const vf3_native_played_round *round);
/* Both masks use opponent-relative movement. Player one owns match controls. */
void vf3_native_fight_step_pair(vf3_native_fight *fight, uint32_t input,
                               uint32_t opponent_input,
                               vf3_native_contact_test contact, void *context);

#endif
