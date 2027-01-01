/* Deterministic checks for the native match shell and round lifecycle. */
#include "fight.h"
#include "collision.h"
#include "matrix.h"
#include "motion_pose.h"

#include <math.h>
#include <stdio.h>

static int failures;

#define CHECK(condition, message) do { \
    if (!(condition)) { \
        fprintf(stderr, "native_fight_replay: %s\n", message); \
        failures++; \
    } \
} while (0)

static void setup_close_punch(vf3_native_fight *fight, int health)
{
    fight->player.x = 0.40f;
    fight->cpu.x = 0.50f;
    fight->player.depth = 0.50f;
    fight->cpu.depth = 0.50f;
    fight->player.action = VF3_NATIVE_ACTION_PUNCH;
    fight->player.action_frame = 8;
    fight->player.action_hit = 0;
    fight->cpu.action = VF3_NATIVE_IDLE;
    fight->cpu.action_frame = 0;
    fight->cpu.action_hit = 0;
    fight->cpu.guarding = 0;
    fight->cpu.health = health;
}

static void check_start_move_rematch(void)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    CHECK(fight.phase == VF3_NATIVE_FIGHT, "match does not start directly");
    CHECK(fight.player.health == 100 && fight.cpu.health == 100,
          "new match health is not full");
    const float start_x = fight.player.x;
    vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_RIGHT);
    CHECK(fight.player.x > start_x, "right movement did not advance the player");
    fight.phase = VF3_NATIVE_MATCH_END;
    fight.player.rounds = 2;
    vf3_native_fight_step(&fight, VF3_NATIVE_START);
    CHECK(fight.phase == VF3_NATIVE_FIGHT && fight.player.rounds == 0 &&
          fight.cpu.rounds == 0 && fight.round_number == 1,
          "Enter did not start a direct rematch");
    fight.phase = VF3_NATIVE_MATCH_END;
    vf3_native_fight_step(&fight, VF3_NATIVE_REMATCH);
    CHECK(fight.phase == VF3_NATIVE_FIGHT && fight.player.health == 100,
          "R did not restart the match immediately");
}

static void check_hit_guard_and_match(void)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    setup_close_punch(&fight, 100);
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.cpu.health == 90 && fight.player.action_hit,
          "active punch did not hit once");

    vf3_native_fight_init(&fight);
    fight.player.x = 0.40f;
    fight.cpu.x = 0.50f;
    fight.player.depth = fight.cpu.depth = 0.50f;
    fight.cpu.action = VF3_NATIVE_ACTION_KICK;
    fight.cpu.action_frame = 14;
    fight.cpu.action_hit = 0;
    vf3_native_fight_step(&fight, VF3_NATIVE_GUARD);
    CHECK(fight.player.health == 97 && fight.player.action == VF3_NATIVE_IDLE,
          "guard did not reduce an incoming kick");

    vf3_native_fight_init(&fight);
    fight.player.x = 0.45f;
    fight.cpu.x = 0.50f;
    fight.player.depth = fight.cpu.depth = 0.50f;
    fight.cpu.action = VF3_NATIVE_ACTION_THROW;
    fight.cpu.action_frame = 7;
    vf3_native_fight_step(&fight, VF3_NATIVE_GUARD);
    CHECK(fight.player.health == 76 && fight.player.action == VF3_NATIVE_HIT,
          "throw did not beat guard at close range");

    vf3_native_fight_init(&fight);
    setup_close_punch(&fight, 10);
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.phase == VF3_NATIVE_ROUND_END && fight.player.rounds == 1 &&
          fight.cpu.health == 0,
          "knockout did not award the first round");
    for (unsigned i = 0; i < 90; ++i)
        vf3_native_fight_step(&fight, 0);
    CHECK(fight.round_winner == 1 && fight.player.action == VF3_NATIVE_IDLE &&
          fight.player.pose == VF3_NATIVE_POSE_WIN && fight.player.pose_frame > 30 &&
          fight.cpu.pose == VF3_NATIVE_POSE_KNOCKOUT,
          "winner did not finish the punch and hold the win pose");
    fight.phase_frames = 179;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.phase == VF3_NATIVE_FIGHT && fight.round_number == 2,
          "round transition did not start round two");
    setup_close_punch(&fight, 10);
    vf3_native_fight_step(&fight, 0);
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.phase == VF3_NATIVE_MATCH_END && fight.player.rounds == 2,
          "second knockout did not finish the best-of-three match");
}

static void check_timeout(void)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    fight.timer_frames = 1;
    fight.player.health = 45;
    fight.cpu.health = 40;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.phase == VF3_NATIVE_ROUND_END && fight.player.rounds == 1 &&
          fight.round_result == VF3_NATIVE_RESULT_TIMEOUT && fight.timer_frames == 0,
          "timeout did not award the higher-health fighter");

    vf3_native_fight_init(&fight);
    fight.timer_frames = 1;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.round_result == VF3_NATIVE_RESULT_DRAW &&
          !fight.player.rounds && !fight.cpu.rounds,
          "tied timeout awarded a round");
    vf3_native_fight_step(&fight, VF3_NATIVE_START);
    CHECK(fight.phase == VF3_NATIVE_FIGHT && fight.round_number == 1 &&
          fight.round_result == VF3_NATIVE_RESULT_NONE,
          "draw did not replay the same round");
}

static void check_attack_windows(void)
{
    static const struct {
        vf3_native_action action;
        int first, last, total, damage;
    } attacks[] = {
        {VF3_NATIVE_ACTION_PUNCH, 8, 11, 23, 10},
        {VF3_NATIVE_ACTION_KICK, 14, 18, 33, 17},
        {VF3_NATIVE_ACTION_THROW, 7, 9, 38, 24}
    };
    for (unsigned i = 0; i < sizeof attacks / sizeof attacks[0]; ++i) {
        const int frames[] = {attacks[i].first - 1, attacks[i].first,
                              attacks[i].last, attacks[i].last + 1,
                              attacks[i].total - 1};
        for (unsigned j = 0; j < sizeof frames / sizeof frames[0]; ++j) {
            vf3_native_fight fight;
            vf3_native_fight_init(&fight);
            setup_close_punch(&fight, 100);
            fight.cpu.x = 0.48f;
            fight.cpu_think_frames = 1;
            fight.cpu_move = fight.cpu_depth = 1;
            fight.player.action = attacks[i].action;
            fight.player.action_frame = frames[j];
            vf3_native_fight_step(&fight, 0);
            const int active = j == 1 || j == 2;
            CHECK(fight.cpu.health == 100 - (active ? attacks[i].damage : 0),
                  "attack did not respect its active frame boundaries");
            CHECK(fight.player.action == (j == 4 ? VF3_NATIVE_IDLE : attacks[i].action),
                  "attack ended on the wrong frame");
        }
    }
}

static void check_round_combat(void)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    setup_close_punch(&fight, 100);
    fight.cpu.depth = 0.63f;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.cpu.health == 100 && !fight.player.action_hit,
          "side-step outside the preview strike capsule did not avoid the hit");

    vf3_native_fight_init(&fight);
    setup_close_punch(&fight, 100);
    fight.player.x = 0.82f;
    fight.cpu.x = 0.90f;
    fight.phase_frames = 7;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.cpu.health == 98 && fight.cpu.guarding &&
          fight.cpu.x == 0.90f && fight.phase == VF3_NATIVE_FIGHT &&
          fight.player_contact.attack == VF3_NATIVE_ACTION_PUNCH && fight.player_contact.blocked,
          "CPU did not maintain guard through contact near the edge");

    fight.player.action_hit = 0;
    fight.phase_frames = 0;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.round_result == VF3_NATIVE_RESULT_RING_OUT &&
          fight.cpu.health == 88 && fight.player.rounds == 1 && fight.cpu.x > 0.91f,
          "knockback past the side boundary did not award a ring-out");

    vf3_native_fight_init(&fight);
    setup_close_punch(&fight, 100);
    fight.player.depth = 0.76f;
    fight.cpu.depth = 0.83f;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.round_result == VF3_NATIVE_RESULT_RING_OUT && fight.cpu.depth > 0.84f,
          "knockback past the front boundary did not award a ring-out");

    vf3_native_fight_init(&fight);
    setup_close_punch(&fight, 10);
    fight.player.health = 10;
    fight.cpu.action = VF3_NATIVE_ACTION_PUNCH;
    fight.cpu.action_frame = 8;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.player.health == 0 && fight.cpu.health == 0 &&
          fight.round_result == VF3_NATIVE_RESULT_DRAW && !fight.player.rounds &&
          !fight.cpu.rounds && fight.player_contact.attack == VF3_NATIVE_ACTION_PUNCH &&
          fight.cpu_contact.attack == VF3_NATIVE_ACTION_PUNCH &&
          !fight.player_contact.blocked && !fight.cpu_contact.blocked,
          "simultaneous lethal punches did not resolve as a draw");
}

typedef struct {
    float height;
    unsigned calls;
} contact_fixture;

static int capsule_contact(void *context, const vf3_native_fighter *attacker,
                           const vf3_native_fighter *defender, vf3_native_contact_geometry *geometry)
{
    (void)geometry;
    contact_fixture *fixture = context;
    ++fixture->calls;
    CHECK(attacker->pose == VF3_NATIVE_POSE_PUNCH && attacker->pose_frame == 8,
          "collision did not receive the active punch pose");
    const vf3_native_capsule strike = {
        .first = {attacker->x, fixture->height, attacker->depth},
        .second = {attacker->x + (float)attacker->facing * 0.1f,
                   fixture->height, attacker->depth},
        .radius = 0.02f, .enabled = 1
    };
    const vf3_native_capsule body = {
        .first = {defender->x, 0.0f, defender->depth},
        .second = {defender->x, 1.0f, defender->depth},
        .radius = 0.02f, .enabled = 1
    };
    vf3_native_collision_result result;
    if (vf3_native_capsule_collide(&strike, 1, &body, 1, &result) != 0)
        return -1;
    return result.overlap_pairs != 0;
}

static void check_pose_and_contact(void)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_RIGHT);
    CHECK(fight.player.pose == VF3_NATIVE_POSE_ADVANCE && fight.player.pose_frame == 0,
          "advance pose did not start at frame zero");
    vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_RIGHT);
    CHECK(fight.player.pose_frame == 1, "advance pose did not advance one tick");
    vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_LEFT);
    CHECK(fight.player.pose == VF3_NATIVE_POSE_RETREAT && fight.player.pose_frame == 0,
          "retreat pose did not restart the pose clock");
    vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_FWD);
    CHECK(fight.player.pose == VF3_NATIVE_POSE_STEP_FORWARD,
          "depth movement did not select a step pose");
    vf3_native_fight_step(&fight, VF3_NATIVE_GUARD);
    CHECK(fight.player.pose == VF3_NATIVE_POSE_GUARD, "guard did not select a guard pose");
    vf3_native_fight_step(&fight, VF3_NATIVE_KICK);
    CHECK(fight.player.pose == VF3_NATIVE_POSE_KICK && fight.player.pose_frame == 0,
          "kick did not start its pose at frame zero");
    vf3_native_fight_step(&fight, VF3_NATIVE_REMATCH);
    CHECK(fight.player.pose == VF3_NATIVE_POSE_IDLE && fight.player.pose_frame == 0,
          "rematch did not reset the pose");
    vf3_native_fight_step(&fight, VF3_NATIVE_THROW);
    CHECK(fight.player.pose == VF3_NATIVE_POSE_THROW, "throw did not select a throw pose");

    vf3_native_fight_init(&fight);
    setup_close_punch(&fight, 100);
    contact_fixture fixture = {.height = 2.0f};
    vf3_native_fight_step_with_contact(&fight, 0, capsule_contact, &fixture);
    CHECK(fixture.calls == 1 && fight.cpu.health == 100,
          "custom capsule miss fell through to preview collision");

    setup_close_punch(&fight, 100);
    fixture.height = 0.5f;
    vf3_native_fight_step_with_contact(&fight, 0, capsule_contact, &fixture);
    CHECK(fixture.calls == 2 && fight.cpu.health == 90 &&
          fight.cpu.pose == VF3_NATIVE_POSE_HIT && fight.cpu.pose_frame == 0,
          "capsule contact did not start the hit reaction");
    vf3_native_fight_step_with_contact(&fight, 0, capsule_contact, &fixture);
    CHECK(fixture.calls == 2 && fight.cpu.health == 90, "attack made repeat contact");
    fight.cpu.action_frame = 19;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.cpu.pose == VF3_NATIVE_POSE_RECOVERY && fight.cpu.pose_frame == 0,
          "end of hit stun did not start the recovery pose");

    setup_close_punch(&fight, 10);
    vf3_native_fight_step_with_contact(&fight, 0, capsule_contact, &fixture);
    CHECK(fight.cpu.pose == VF3_NATIVE_POSE_KNOCKOUT && fight.cpu.pose_frame == 0,
          "lethal contact did not start the knockout pose");
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.cpu.pose == VF3_NATIVE_POSE_KNOCKOUT && fight.cpu.pose_frame == 1,
          "knockout pose stopped when the round ended");
}

static void check_preview_contact_units(void)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    fight.preview_units_per_ring_unit = 3.6f;
    setup_close_punch(&fight, 100);
    fight.cpu.action = VF3_NATIVE_HIT;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.cpu.health == 100, "preview punch reached across the old render scale");

    setup_close_punch(&fight, 100);
    fight.cpu.x = fight.player.x + 0.03f;
    fight.cpu.action = VF3_NATIVE_HIT;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.cpu.health == 90, "preview punch missed within the scaled range");
}

static float test_ground_height(const void *context, const vf3_native_fighter *fighter)
{
    (void)context;
    return fighter->fighter_kind == 0 ? 0.0f : 1.0f;
}

static void check_fighter_separation(void)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    fight.player.x = fight.cpu.x = VF3_NATIVE_RING_RIGHT;
    fight.cpu_think_frames = 1;
    fight.cpu_move = fight.cpu_depth = 1;
    vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_RIGHT);
    CHECK(fight.player.x < fight.cpu.x && fight.cpu.x <= VF3_NATIVE_RING_RIGHT &&
          (fight.cpu.x - fight.player.x) * VF3_NATIVE_RING_SCENE_WIDTH > 0.30f,
          "grounded fighters overlapped or crossed at the ring edge");
    fight.player.x = fight.cpu.x = 0.5f;
    fight.cpu_think_frames = 1;
    fight.ground_height = test_ground_height;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.player.x == 0.5f && fight.cpu.x == 0.5f,
          "fighters on different levels pushed each other sideways");
}

static float test_step_distance(const void *context, const vf3_native_fighter *fighter,
    vf3_native_pose_state pose, uint32_t frame, unsigned *period)
{
    const vf3_native_fight *fight = context;
    const float stride = fight && fighter == &fight->cpu ? 0.25f : 0.125f;
    *period = 3;
    return frame && pose != VF3_NATIVE_POSE_IDLE ? stride * (float)frame : 0.0f;
}

static void check_same_kind_motion_step(void)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    fight.cpu.fighter_kind = fight.player.fighter_kind;
    fight.step_distance = test_step_distance;
    fight.step_distance_context = &fight;
    const float left = fight.player.x, right = fight.cpu.x;
    for (unsigned tick = 0; tick < 3; ++tick)
        vf3_native_fight_step_pair(&fight, VF3_NATIVE_MOVE_LEFT, VF3_NATIVE_MOVE_LEFT, NULL, NULL);
    CHECK(fight.player.x == left - 0.125f / VF3_NATIVE_RING_SCENE_WIDTH &&
          fight.cpu.x == right + 0.25f / VF3_NATIVE_RING_SCENE_WIDTH,
          "same-kind actors did not receive independent motion steps");
}

static float test_attack_travel(const void *context, const vf3_native_fighter *fighter)
{
    return fighter->action_frame ? *(const float *)context : 0.0f;
}

static void check_attack_travel(void)
{
    vf3_native_fight fight;
    float forward = 0.018f;
    vf3_native_fight_init(&fight);
    fight.attack_travel = test_attack_travel;
    fight.attack_travel_context = &forward;
    fight.cpu.x = 0.9f;
    const float left = fight.player.x, right = fight.cpu.x;
    fight.player.action = VF3_NATIVE_ACTION_PUNCH;
    fight.cpu.action = VF3_NATIVE_ACTION_KICK;
    fight.player.action_frame = fight.cpu.action_frame = 1;
    vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    CHECK(fabsf(fight.player.x - left - 0.001f) < 1e-6f &&
          fabsf(fight.cpu.x - right + 0.001f) < 1e-6f,
          "strikes did not travel towards the opponent");
    fight.player.action = VF3_NATIVE_ACTION_THROW;
    fight.cpu.action = VF3_NATIVE_HIT;
    const float held = fight.player.x, reacting = fight.cpu.x;
    vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    CHECK(fight.player.x == held && fight.cpu.x == reacting,
          "an action other than a strike travelled");
    forward = -1000.0f;
    fight.player.action = VF3_NATIVE_ACTION_PUNCH;
    fight.player.action_frame = 1;
    vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    CHECK(fight.player.x == VF3_NATIVE_RING_LEFT && fight.phase == VF3_NATIVE_FIGHT,
          "strike travel left the ring");
}

static void check_motion_step(void)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    fight.step_distance = test_step_distance;
    fight.cpu.action = VF3_NATIVE_HIT;
    const float start = fight.player.x;
    vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_RIGHT);
    CHECK(fight.player.x == start && fight.player.pose == VF3_NATIVE_POSE_IDLE,
          "direction reached the simulation before the next fight update");
    vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_RIGHT);
    CHECK(fight.player.x == start && fight.player.pose == VF3_NATIVE_POSE_ADVANCE,
          "the start pose applied travel before the first motion interval");
    vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_RIGHT);
    const float moved = start + 0.125f / VF3_NATIVE_RING_SCENE_WIDTH;
    CHECK(fight.player.x == moved && fight.player.pose_frame == 1 &&
          fight.player.x - fight.player.stride_x == start,
          "the effective position and stride frame did not advance around a fixed origin");
    vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_LEFT);
    const float planted = moved + 0.25f / VF3_NATIVE_RING_SCENE_WIDTH;
    vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_LEFT);
    CHECK(fight.player.x == planted && fight.player.pose == VF3_NATIVE_POSE_RETREAT &&
          fight.player.pose_frame == 0 && fight.player.stride_x == 0.0f,
          "reversal failed to commit the previous stride");
    vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_LEFT | VF3_NATIVE_GUARD);
    CHECK(fight.player.x == planted && fight.player.pose == VF3_NATIVE_POSE_GUARD,
          "guard applied movement from the interrupted stride");

    for (unsigned i = 0; i <= 3; ++i)
        vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_LEFT);
    CHECK(fight.player.pose_frame == 3 && fight.player.stride_x == 0.0f,
          "continuing movement failed to commit the completed cycle");
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.player.pose_frame == 4 && fight.player.stride_x < 0.0f,
          "the next cycle failed to start with fresh root travel");
    const float stopped = fight.player.x;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.player.x == stopped && fight.player.stride_x == 0.0f &&
          fight.player.pose == VF3_NATIVE_POSE_IDLE, "release lost the final step displacement");
}

static void check_diagonal_motion_step(void)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    fight.step_distance = test_step_distance;
    const uint32_t horizontal = VF3_NATIVE_MOVE_LEFT;
    const uint32_t diagonal = horizontal | VF3_NATIVE_MOVE_FWD;
    for (unsigned tick = 0; tick < 4; ++tick)
        vf3_native_fight_step_pair(&fight, horizontal, 0, NULL, NULL);
    const float start = fight.player.depth;
    vf3_native_fight_step_pair(&fight, diagonal, 0, NULL, NULL);
    vf3_native_fight_step_pair(&fight, diagonal, 0, NULL, NULL);
    CHECK(fight.player.depth == start && fight.player.pose_frame == 4,
          "adding depth input skipped its first sample or restarted the horizontal step");
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_MOVE_FWD, 0, NULL, NULL);
    const float moved = start + 0.125f / VF3_NATIVE_RING_SCENE_DEPTH;
    CHECK(fight.player.depth == moved, "depth used the horizontal step's phase");
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_MOVE_BACK, 0, NULL, NULL);
    const float depth_only = moved + 0.25f / VF3_NATIVE_RING_SCENE_DEPTH;
    CHECK(fight.player.depth == depth_only && fight.player.pose == VF3_NATIVE_POSE_STEP_FORWARD,
          "leaving diagonal movement restarted the depth step");
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_MOVE_BACK, 0, NULL, NULL);
    CHECK(fight.player.depth == depth_only && fight.player.stride_depth == 0.0f &&
          fight.player.pose == VF3_NATIVE_POSE_STEP_BACK,
          "reversing the depth input applied travel from the previous step");
}

static void check_launch_contacts(void)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    setup_close_punch(&fight, 100);
    fight.player.action = VF3_NATIVE_ACTION_KICK;
    fight.player.action_frame = 14;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.cpu.health == 83 && fight.cpu.action == VF3_NATIVE_LAUNCHED &&
          fight.cpu.pose == VF3_NATIVE_POSE_LAUNCHED, "kick did not start the launch reaction");

    fight.cpu.x = 0.47f;
    fight.cpu.action_frame = 22;
    fight.player.action = VF3_NATIVE_ACTION_THROW;
    fight.player.action_frame = 7;
    fight.player.action_hit = 0;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.cpu.health == 83 && !fight.player.action_hit, "throw caught an airborne fighter");

    fight.player.action = VF3_NATIVE_ACTION_PUNCH;
    fight.player.action_frame = 8;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.cpu.health == 73 && fight.cpu.action == VF3_NATIVE_LAUNCHED &&
          fight.cpu.action_frame == 24, "air hit restarted the launch clock or missed");
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.cpu.health == 73, "one strike hit more than once during a juggle");

    fight.cpu.x = 0.47f;
    fight.cpu.action_frame = 34;
    fight.player.action_frame = 8;
    fight.player.action_hit = 0;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.cpu.health == 73 && !fight.player.action_hit, "grounded reaction accepted an air hit");

    fight.cpu.action_frame = VF3_NATIVE_PREVIEW_LAUNCH_CYCLE - 1u;
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.cpu.action == VF3_NATIVE_IDLE && fight.cpu.pose == VF3_NATIVE_POSE_RECOVERY,
          "launch did not finish in recovery");
}

static int fixed_pose_contact(void *context, const vf3_native_fighter *attacker,
                              const vf3_native_fighter *defender, vf3_native_contact_geometry *geometry)
{
    (void)attacker;
    (void)defender;
    (void)geometry;
    return *(const int *)context;
}

static int measured_pose_contact(void *context, const vf3_native_fighter *attacker,
                                 const vf3_native_fighter *defender, vf3_native_contact_geometry *geometry)
{
    (void)attacker;
    (void)defender;
    *geometry = *(const vf3_native_contact_geometry *)context;
    return 1;
}

static void check_recovered_strike(void)
{
    static const vf3_native_strike wolf[VF3_NATIVE_BASIC_STRIKES] = {
        {11, 13, 34, 14, true, 0x80000000u}, {15, 17, 51, 30, true, 0x44000001u}
    };
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    setup_close_punch(&fight, 201);
    fight.player.fighter_kind = 7;
    fight.player.strikes = wolf;
    fight.player.action_frame = 10;
    fight.cpu_think_frames = 100;
    int overlap = 1;
    vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
    CHECK(fight.cpu.health == 201, "Wolf's standing punch hit before the authored window");
    vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
    CHECK(fight.cpu.health == 187, "Wolf's standing punch did not apply its authored base damage");
    for (unsigned i = 0; i < 21; ++i)
        vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
    CHECK(fight.player.action == VF3_NATIVE_ACTION_PUNCH && fight.player.action_frame == 33,
          "Wolf's standing punch left its authored cycle early");
    vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
    CHECK(fight.player.action == VF3_NATIVE_IDLE, "Wolf's standing punch exceeded its authored cycle");

    setup_close_punch(&fight, 201);
    fight.player.action_frame = 13;
    vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
    CHECK(fight.cpu.health == 201, "Wolf's standing punch hit after the authored window");

    setup_close_punch(&fight, 201);
    fight.player.action_frame = 11;
    fight.phase_frames = 7;
    vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
    CHECK(fight.cpu.health == 201 && fight.player_contact.blocked,
          "Guard against the recovered strike lost life or failed to block");
}

static void check_counter_damage(void)
{
    static const vf3_native_strike akira[VF3_NATIVE_BASIC_STRIKES] = {
        {8, 10, 32, 12, true, 0x80000000u}, {13, 15, 49, 25, true, 0x44000001u}
    };
    static const vf3_native_strike wolf[VF3_NATIVE_BASIC_STRIKES] = {
        {11, 13, 34, 14, true, 0x80000000u}, {15, 17, 51, 30, true, 0x44000001u}
    };
    static const float punch_anchor[] = {0.17246978f, 0.14301188f};
    static const float kick_anchor[] = {0.07587183f, 0.06962491f};
    static const struct {
        vf3_native_action attack;
        vf3_native_action interrupted_action;
        bool wolf_attacks;
        bool counter_vulnerable;
        int interrupted_damage;
        int expected_life;
        vf3_native_pose_state expected_reaction;
        float defender_clearance;
        const float *defender_anchor;
    } cases[] = {
        {VF3_NATIVE_ACTION_PUNCH, VF3_NATIVE_ACTION_PUNCH, false, true, 10, 184,
         VF3_NATIVE_POSE_COUNTER_STAGGER, INFINITY, punch_anchor},
        {VF3_NATIVE_ACTION_KICK, VF3_NATIVE_ACTION_PUNCH, false, true, 10, 171,
         VF3_NATIVE_POSE_COUNTER_FALL, 0.8058028f, kick_anchor},
        {VF3_NATIVE_ACTION_PUNCH, VF3_NATIVE_ACTION_PUNCH, false, true, 15, 183, VF3_NATIVE_POSE_COUNTER_STAGGER},
        {VF3_NATIVE_ACTION_KICK, VF3_NATIVE_ACTION_PUNCH, false, true, 11, 171, VF3_NATIVE_POSE_COUNTER_FALL},
        {VF3_NATIVE_ACTION_PUNCH, VF3_NATIVE_ACTION_PUNCH, false, false, 10, 189, VF3_NATIVE_POSE_IDLE},
        {VF3_NATIVE_ACTION_PUNCH, VF3_NATIVE_ACTION_KICK, true, true, 25, 180, VF3_NATIVE_POSE_COUNTER_STAGGER},
        {VF3_NATIVE_ACTION_PUNCH, VF3_NATIVE_ACTION_KICK, true, false, 25, 187, VF3_NATIVE_POSE_IDLE},
        {VF3_NATIVE_ACTION_KICK, VF3_NATIVE_ACTION_KICK, false, true, 2, 175, VF3_NATIVE_POSE_COUNTER_FALL},
        {VF3_NATIVE_ACTION_KICK, VF3_NATIVE_ACTION_KICK, true, true, 25, 159, VF3_NATIVE_POSE_COUNTER_FALL},
        {VF3_NATIVE_ACTION_KICK, VF3_NATIVE_ACTION_PUNCH, false, true, 10, 171,
         VF3_NATIVE_POSE_COUNTER_FALL, 0.8058028f},
        {VF3_NATIVE_ACTION_KICK, VF3_NATIVE_ACTION_PUNCH, false, true, 10, 171,
         VF3_NATIVE_POSE_COUNTER_LOW_FALL, 0.75f},
        {VF3_NATIVE_ACTION_KICK, VF3_NATIVE_ACTION_PUNCH, false, true, 10, 171,
         VF3_NATIVE_POSE_COUNTER_LOW_FALL, 0.69005966f},
    };
    int overlap = 1;
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        vf3_native_strike opponent[VF3_NATIVE_BASIC_STRIKES] = {0};
        opponent[cases[i].interrupted_action - VF3_NATIVE_ACTION_PUNCH] = (vf3_native_strike){
            6, 8, 22, cases[i].interrupted_damage, cases[i].counter_vulnerable, 0
        };
        vf3_native_fight fight;
        vf3_native_fight_init(&fight);
        setup_close_punch(&fight, 201);
        fight.player.fighter_kind = cases[i].wolf_attacks ? 7 : 0;
        fight.player.strikes = cases[i].wolf_attacks ? wolf : akira;
        fight.player.action = cases[i].attack;
        fight.player.action_frame = (int)vf3_native_fight_strike(&fight.player)->first;
        const unsigned impact_frame = (unsigned)fight.player.action_frame;
        fight.cpu.action = cases[i].interrupted_action;
        fight.cpu.action_frame = 21;  /* The interrupted clip would end on this tick. */
        fight.cpu.strikes = opponent;
        const float *anchor = cases[i].defender_anchor;
        const float before_x = fight.cpu.x, before_depth = fight.cpu.depth;
        if (cases[i].defender_clearance != 0.0f || anchor) {
            vf3_native_contact_geometry geometry = {.defender_clearance = cases[i].defender_clearance};
            if (anchor) {
                geometry.defender_attachment_x = anchor[0];
                geometry.defender_attachment_z = anchor[1];
                geometry.has_defender_attachment = true;
            }
            vf3_native_fight_step_with_contact(&fight, 0, measured_pose_contact, &geometry);
        } else {
            vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
        }
        CHECK(fight.cpu.health == cases[i].expected_life,
              "counter damage did not use the interrupted move's damage and the retail cap");
        CHECK(fight.cpu.reaction_pose == cases[i].expected_reaction,
              "standing counter chose the wrong reaction for the authored hit flags");
        if (cases[i].expected_reaction == VF3_NATIVE_POSE_IDLE)
            continue;

        const vf3_native_pose_state interrupted_pose = cases[i].interrupted_action == VF3_NATIVE_ACTION_PUNCH
            ? VF3_NATIVE_POSE_PUNCH : VF3_NATIVE_POSE_KICK;
        CHECK(fight.cpu.reaction_queued && fight.cpu.pose == interrupted_pose && fight.cpu.pose_frame == 21,
              "the damage tick replaced the defender's interrupted pose");
        if (anchor)
            CHECK(fight.cpu.x == before_x && fight.cpu.depth == before_depth,
                  "the damage tick applied preview knockback before the reaction");
        CHECK(fight.player.pose_frame == impact_frame, "the attacker did not show its impact frame");
        vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
        CHECK(!fight.cpu.reaction_queued && fight.cpu.pose == cases[i].expected_reaction && fight.cpu.pose_frame == 0,
              "the reaction did not start from frame one on the tick after life loss");
        if (anchor) {
            const float x = (fight.cpu.x - 0.5f) * VF3_NATIVE_RING_SCENE_WIDTH;
            const float z = (0.5f - fight.cpu.depth) * VF3_NATIVE_RING_SCENE_DEPTH;
            CHECK(fabsf(x - anchor[0]) < 0.000001f && fabsf(z - anchor[1]) < 0.000001f,
                  "the reaction did not install the defender's attachment position");
        }
        CHECK(fight.player.pose_frame == impact_frame + 1, "the attacker paused on the reaction tick");
        vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
        CHECK(fight.cpu.pose == cases[i].expected_reaction && fight.cpu.pose_frame == 1 &&
              fight.player.pose_frame == impact_frame + 2 && fight.cpu.health == cases[i].expected_life,
              "the defender did not advance the reaction or the strike hit again");
    }
}

static void check_posed_launch_contacts(void)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    setup_close_punch(&fight, 100);
    fight.cpu.action = VF3_NATIVE_LAUNCHED;
    fight.cpu.action_frame = 61;
    int overlap = 0;
    vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
    CHECK(fight.cpu.health == 100 && !fight.player.action_hit,
          "a raised target was hit without pose overlap");
    overlap = 1;
    vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
    CHECK(fight.cpu.health == 90 && fight.cpu.action_frame == 63 &&
          fight.cpu.action == VF3_NATIVE_LAUNCHED,
          "the old frame gate discarded a contact confirmed by the pose");
    vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
    CHECK(fight.cpu.health == 90, "the same strike hit an airborne target twice");

    fight.player.action = VF3_NATIVE_ACTION_THROW;
    fight.player.action_frame = 7;
    fight.player.action_hit = 0;
    vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
    CHECK(fight.cpu.health == 90 && !fight.player.action_hit,
          "a standing throw hit during the launch reaction");
    fight.player.action = VF3_NATIVE_ACTION_KICK;
    fight.player.action_frame = 14;
    fight.cpu.x = fight.player.x - 0.04f;
    vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
    CHECK(fight.cpu.health == 90 && !fight.player.action_hit,
          "the forward kick hit a target behind the attacker");
}

static void check_queued_attack(void)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    setup_close_punch(&fight, 100);
    fight.player.action = VF3_NATIVE_ACTION_KICK;
    fight.player.action_frame = 31;
    fight.cpu.action = VF3_NATIVE_LAUNCHED;
    fight.cpu.action_frame = 20;
    vf3_native_fight_step(&fight, VF3_NATIVE_PUNCH);
    CHECK(fight.queued_attack.action == VF3_NATIVE_ACTION_PUNCH &&
          fight.player.action == VF3_NATIVE_ACTION_KICK,
          "a punch pressed during kick recovery was dropped or interrupted the kick");
    vf3_native_fight_step(&fight, 0);
    vf3_native_fight_step(&fight, 0);
    CHECK(fight.player.action == VF3_NATIVE_ACTION_PUNCH && fight.player.pose_frame == 0 &&
          fight.queued_attack.action == VF3_NATIVE_IDLE, "the buffered punch did not start on the first free tick");
    int overlap = 1;
    for (unsigned i = 0; i < 8; ++i)
        vf3_native_fight_step_with_contact(&fight, 0, fixed_pose_contact, &overlap);
    CHECK(fight.cpu.health == 90 && fight.cpu.action == VF3_NATIVE_LAUNCHED,
          "the buffered punch did not connect during the launch reaction");

    setup_close_punch(&fight, 100);
    fight.player.action_frame = 21;
    fight.cpu.action = VF3_NATIVE_ACTION_PUNCH;
    fight.cpu.action_frame = 8;
    vf3_native_fight_step_with_contact(&fight, VF3_NATIVE_KICK, fixed_pose_contact, &overlap);
    CHECK(fight.player.action == VF3_NATIVE_HIT && fight.queued_attack.action == VF3_NATIVE_IDLE,
          "an interrupted attack left a stale buffered command");
}

static void check_scripted_pair(void)
{
    /* Synthetic records keep the cases independent of assets and CPU decisions. */
    static const vf3_native_strike strikes[] = {
        {.first = 2, .end = 4, .duration = 6, .damage = 12, .counter_vulnerable = true},
        {.first = 3, .end = 5, .duration = 7, .damage = 20}
    };
    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned scenario = 0; scenario < 5; ++scenario) {
            vf3_native_fight fight;
            vf3_native_fight_init(&fight);
            vf3_native_fight_step_pair(&fight, VF3_NATIVE_START, 0, NULL, NULL);
            vf3_native_fighter *attacker = side ? &fight.cpu : &fight.player;
            vf3_native_fighter *defender = side ? &fight.player : &fight.cpu;
            const vf3_native_contact_event *event = side ? &fight.cpu_contact : &fight.player_contact;
            const bool guard = scenario == 1 || scenario == 4;
            const bool kick = scenario == 2;
            const bool whiff = scenario == 3;
            const bool throw = scenario == 4;
            const bool counter = kick;
            const unsigned impact = kick ? 4 : throw ? 8 : 3;
            const vf3_native_action action = kick ? VF3_NATIVE_ACTION_KICK
                : throw ? VF3_NATIVE_ACTION_THROW : VF3_NATIVE_ACTION_PUNCH;
            const uint32_t button = kick ? VF3_NATIVE_KICK
                : throw ? VF3_NATIVE_PUNCH | VF3_NATIVE_GUARD : VF3_NATIVE_PUNCH;
            const int damage = scenario == 0 ? 12 : kick ? 26 : throw ? 24 : 0;
            attacker->strikes = defender->strikes = strikes;
            const int initial_health = defender->health;
            const float initial_x = defender->x;
            int overlap = whiff ? 0 : 1;
            unsigned contacts = 0;
            for (unsigned tick = 1; tick <= 40; ++tick) {
                const uint32_t attack_input = tick == 1 ? button : 0;
                const uint32_t defend_input = guard ? VF3_NATIVE_GUARD
                    : counter && tick == impact ? VF3_NATIVE_PUNCH : 0;
                vf3_native_fight_step_pair(&fight, side ? defend_input : attack_input,
                    side ? attack_input : defend_input, fixed_pose_contact, &overlap);
                if (tick == 1)
                    CHECK(attacker->action == action, "scripted command selected the wrong action");
                if (event->attack != VF3_NATIVE_IDLE) {
                    ++contacts;
                    CHECK(tick == impact && event->attack == action,
                          "scripted contact occurred on the wrong tick or action");
                    CHECK(event->blocked == (guard && !throw) && event->counter == counter &&
                          event->damage == damage, "scripted contact reported the wrong outcome");
                    CHECK(defender->health == initial_health - damage,
                          "scripted contact applied the wrong life change");
                }
                if (tick == 6 && !kick && !throw)
                    CHECK(attacker->action == VF3_NATIVE_IDLE, "punch recovery ended on the wrong tick");
            }
            CHECK(contacts == (whiff ? 0u : 1u), "scripted case had a missing or repeated contact");
            CHECK(defender->health == initial_health - damage, "scripted result changed after contact");
            CHECK(damage ? defender->x != initial_x : defender->x == initial_x,
                  "scripted contact displaced the wrong target");
        }
    }
}

static void check_preview_directional_commands(void)
{
    const uint32_t retreat = VF3_NATIVE_MOVE_LEFT;
    const uint32_t advance = VF3_NATIVE_MOVE_RIGHT;
    const uint32_t diagonal = VF3_NATIVE_MOVE_RIGHT | VF3_NATIVE_MOVE_FWD;
    const uint32_t punch = VF3_NATIVE_PUNCH;
    const uint32_t sequence[] = {retreat, 0, diagonal};
    const uint32_t suffix[] = {0, diagonal};
    const vf3_native_preview_command commands[] = {
        {.directions = sequence, .direction_count = 3, .window = 4,
         .trigger = VF3_NATIVE_ACTION_PUNCH, .action = VF3_NATIVE_ACTION_KICK},
        {.directions = suffix, .direction_count = 2, .window = 2,
         .trigger = VF3_NATIVE_ACTION_PUNCH, .action = VF3_NATIVE_ACTION_THROW}
    };
    const struct {
        uint32_t input[5];
        vf3_native_action action;
    } cases[] = {
        {{0, retreat, retreat, 0, diagonal | punch}, VF3_NATIVE_ACTION_KICK},
        {{retreat, 0, 0, 0, diagonal | punch}, VF3_NATIVE_ACTION_THROW},
        {{0, retreat, advance, 0, diagonal | punch}, VF3_NATIVE_ACTION_THROW},
        {{0, retreat, 0, 0, advance | punch}, VF3_NATIVE_ACTION_PUNCH},
        {{0, retreat, 0, punch, diagonal | punch}, VF3_NATIVE_ACTION_PUNCH},
        {{0, retreat, retreat, retreat | advance, diagonal | punch}, VF3_NATIVE_ACTION_KICK},
        {{0, retreat, 0, 0, diagonal | punch | VF3_NATIVE_GUARD}, VF3_NATIVE_ACTION_THROW}
    };
    int overlap = 0;
    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned scenario = 0; scenario < sizeof cases / sizeof cases[0]; ++scenario) {
            vf3_native_fight fight;
            vf3_native_fight_init(&fight);
            vf3_native_fighter *actor = side ? &fight.cpu : &fight.player;
            vf3_native_fighter *other = side ? &fight.player : &fight.cpu;
            actor->preview_commands = other->preview_commands = commands;
            actor->preview_command_count = other->preview_command_count = 2;
            for (unsigned tick = 0; tick < VF3_NATIVE_PREVIEW_DIRECTION_WINDOW - 2; ++tick)
                vf3_native_fight_step_pair(&fight, 0, 0, fixed_pose_contact, &overlap);
            for (unsigned tick = 0; tick < 5; ++tick) {
                const uint32_t input = cases[scenario].input[tick];
                const uint32_t other_input = tick == 4 ? punch : 0;
                vf3_native_fight_step_pair(&fight, side ? other_input : input,
                    side ? input : other_input, fixed_pose_contact, &overlap);
            }
            CHECK(actor->action == cases[scenario].action &&
                  other->action == VF3_NATIVE_ACTION_PUNCH,
                  "directional command selected the wrong action or crossed sides");
        }
    }

    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    fight.player.preview_commands = commands;
    fight.player.preview_command_count = 1;
    fight.hitstop_remaining = 3;
    vf3_native_fight_step_pair(&fight, retreat, 0, fixed_pose_contact, &overlap);
    vf3_native_fight_step_pair(&fight, 0, 0, fixed_pose_contact, &overlap);
    vf3_native_fight_step_pair(&fight, diagonal | punch, 0, fixed_pose_contact, &overlap);
    CHECK(fight.hitstop_tick && fight.player.action == VF3_NATIVE_IDLE &&
          fight.queued_attack.action == VF3_NATIVE_ACTION_KICK, "hitstop lost the directional command");
    vf3_native_fight_step_pair(&fight, diagonal | punch, 0, fixed_pose_contact, &overlap);
    CHECK(fight.player.action == VF3_NATIVE_ACTION_KICK && fight.queued_attack.action == VF3_NATIVE_IDLE,
          "directional command did not execute on the first resumed tick");

    vf3_native_fight_step_pair(&fight, retreat, 0, fixed_pose_contact, &overlap);
    vf3_native_fight_step_pair(&fight, 0, 0, fixed_pose_contact, &overlap);
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_REMATCH, 0, fixed_pose_contact, &overlap);
    vf3_native_fight_step_pair(&fight, diagonal | punch, 0, fixed_pose_contact, &overlap);
    CHECK(fight.player.action == VF3_NATIVE_ACTION_PUNCH,
          "direction history survived a rematch");

    const vf3_native_preview_command reusable_window = {
        .directions = sequence, .direction_count = 3, .window = 5,
        .trigger = VF3_NATIVE_ACTION_PUNCH, .action = VF3_NATIVE_ACTION_KICK
    };
    const vf3_native_strike brief_strikes[VF3_NATIVE_BASIC_STRIKES] = {{0}, {.duration = 1}};
    vf3_native_fight_init(&fight);
    fight.player.preview_commands = &reusable_window;
    fight.player.preview_command_count = 1;
    fight.player.strikes = brief_strikes;
    vf3_native_fight_step_pair(&fight, retreat, 0, fixed_pose_contact, &overlap);
    vf3_native_fight_step_pair(&fight, 0, 0, fixed_pose_contact, &overlap);
    vf3_native_fight_step_pair(&fight, diagonal | punch, 0, fixed_pose_contact, &overlap);
    CHECK(fight.player.action == VF3_NATIVE_IDLE, "one-tick command failed to finish");
    vf3_native_fight_step_pair(&fight, diagonal, 0, fixed_pose_contact, &overlap);
    vf3_native_fight_step_pair(&fight, diagonal | punch, 0, fixed_pose_contact, &overlap);
    CHECK(fight.player.action == VF3_NATIVE_ACTION_PUNCH,
          "a new press reused a consumed directional command");
}

static void check_preview_strike_profiles(void)
{
    const uint32_t advance = VF3_NATIVE_MOVE_RIGHT;
    const vf3_native_strike basic[VF3_NATIVE_BASIC_STRIKES] = {
        {.first = 1, .end = 2, .duration = 4, .damage = 5}
    };
    const vf3_native_strike custom = {.first = 2, .end = 4, .duration = 6, .damage = 17};
    const vf3_native_strike invalid = {.first = 3, .end = 2, .duration = 6, .damage = 99};
    const vf3_native_preview_command commands[] = {
        {.directions = &advance, .direction_count = 1, .window = 1,
         .trigger = VF3_NATIVE_ACTION_PUNCH, .action = VF3_NATIVE_ACTION_PUNCH, .strike = &invalid},
        {.directions = &advance, .direction_count = 1, .window = 1,
         .trigger = VF3_NATIVE_ACTION_PUNCH, .action = VF3_NATIVE_ACTION_PUNCH, .strike = &custom}
    };
    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned pause = 0; pause < 2; ++pause) {
            vf3_native_fight fight;
            vf3_native_fight_init(&fight);
            vf3_native_fighter *actor = side ? &fight.cpu : &fight.player;
            const vf3_native_fighter *target = side ? &fight.player : &fight.cpu;
            const vf3_native_contact_event *event = side ? &fight.cpu_contact : &fight.player_contact;
            const vf3_native_attack_request *queue = side ? &fight.queued_opponent_attack : &fight.queued_attack;
            actor->strikes = basic;
            actor->preview_commands = commands;
            actor->preview_command_count = 2;
            int overlap = 1;
            for (unsigned tick = 1; tick <= 10 + pause; ++tick) {
                const uint32_t input = tick == 1 ? VF3_NATIVE_PUNCH
                    : tick == 3 ? advance | VF3_NATIVE_PUNCH : 0;
                if (tick == 3)
                    fight.hitstop_remaining = pause;
                vf3_native_fight_step_pair(&fight, side ? 0 : input, side ? input : 0,
                                           fixed_pose_contact, &overlap);
                const unsigned impact = 7 + pause;
                CHECK(event->damage == (tick == 2 ? 5 : tick == impact ? 17 : 0),
                      "custom strike used the wrong damage or active ticks");
                if (tick == 3)
                    CHECK(queue->strike == &custom && vf3_native_fight_strike(actor) == basic,
                          "buffer lost the custom strike or replaced the active strike early");
                if (tick == 5 + pause)
                    CHECK(queue->action == VF3_NATIVE_IDLE && vf3_native_fight_strike(actor) == &custom,
                          "queued custom strike did not start after recovery");
                if (tick == impact + 2)
                    CHECK(actor->action == VF3_NATIVE_ACTION_PUNCH,
                          "custom recovery ended early");
            }
            CHECK(target->health == 78 && actor->action == VF3_NATIVE_IDLE &&
                  !actor->active_preview_strike, "custom strike repeated or survived recovery");
            vf3_native_fight_step_pair(&fight, side ? 0 : VF3_NATIVE_PUNCH,
                side ? VF3_NATIVE_PUNCH : 0, fixed_pose_contact, &overlap);
            CHECK(vf3_native_fight_strike(actor) == basic,
                  "a basic attack inherited the custom strike");
        }
    }
}

static void check_preview_throw_profile(void)
{
    const vf3_native_strike timing = {.first = 1, .end = 3, .duration = 5, .damage = 19};
    const vf3_native_preview_command command = {
        .trigger = VF3_NATIVE_ACTION_THROW, .action = VF3_NATIVE_ACTION_THROW, .strike = &timing
    };
    for (unsigned side = 0; side < 2; ++side) {
        vf3_native_fight fight;
        vf3_native_fight_init(&fight);
        vf3_native_fighter *actor = side ? &fight.cpu : &fight.player;
        const vf3_native_fighter *target = side ? &fight.player : &fight.cpu;
        const vf3_native_contact_event *event = side ? &fight.cpu_contact : &fight.player_contact;
        actor->preview_commands = &command;
        actor->preview_command_count = 1;
        int overlap = 1;
        for (unsigned tick = 1; tick <= timing.duration; ++tick) {
            const uint32_t attack = tick == 1 ? VF3_NATIVE_THROW | VF3_NATIVE_MOVE_LEFT : 0;
            vf3_native_fight_step_pair(&fight, side ? VF3_NATIVE_GUARD : attack,
                side ? attack : VF3_NATIVE_GUARD, fixed_pose_contact, &overlap);
            CHECK(event->damage == (tick == 2 ? 19 : 0) && !event->blocked && !event->counter,
                  "custom throw used the wrong window or lost its guard bypass");
        }
        CHECK(target->health == 81 && actor->action == VF3_NATIVE_IDLE &&
              !actor->active_preview_strike, "custom throw used the wrong duration or repeated");
    }
}

static void check_preview_move_chain(void)
{
    const vf3_native_strike first = {.first = 2, .end = 4, .duration = 8, .damage = 7};
    const vf3_native_strike followup = {.first = 0, .end = 1, .duration = 4, .damage = 13};
    const vf3_native_preview_command commands[] = {
        {.trigger = VF3_NATIVE_ACTION_PUNCH, .action = VF3_NATIVE_ACTION_PUNCH,
         .strike = &first, .id = 10},
        {.trigger = VF3_NATIVE_ACTION_KICK, .action = VF3_NATIVE_ACTION_PUNCH, .strike = &followup,
         .chain_from = 10, .chain_first = 3, .chain_end = 5}
    };
    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned scenario = 0; scenario < 4; ++scenario) {
            vf3_native_fight fight;
            vf3_native_fight_init(&fight);
            vf3_native_fighter *actor = side ? &fight.cpu : &fight.player;
            const vf3_native_contact_event *event = side ? &fight.cpu_contact : &fight.player_contact;
            actor->preview_commands = commands;
            actor->preview_command_count = 2;
            const unsigned command_tick = scenario == 0 ? 2 : scenario == 1 ? 4 : scenario == 2 ? 4 : 6;
            const unsigned pause = scenario == 2;
            int overlap = 1;
            for (unsigned tick = 1; tick <= 8; ++tick) {
                if (tick == command_tick)
                    fight.hitstop_remaining = pause;
                const uint32_t input = tick == 1 ? VF3_NATIVE_PUNCH
                    : tick == command_tick ? VF3_NATIVE_KICK : 0;
                vf3_native_fight_step_pair(&fight, side ? 0 : input, side ? input : 0,
                                           fixed_pose_contact, &overlap);
                const bool chained = (scenario == 1 || scenario == 2) && tick == command_tick + pause;
                CHECK(event->damage == (tick == 3 ? 7 : chained ? 13 : 0),
                      "chain activated outside its window or lost the buffered command");
                if (chained)
                    CHECK(actor->active_preview_command == &commands[1] && actor->pose_frame == 0,
                          "chain did not restart the attack and its pose");
            }
        }
    }
}

/* Combo presses made early wait for their tick of the parent, in order. */
static void check_buffered_combo(void)
{
    static const vf3_native_strike strike = {.first = 2, .end = 3, .duration = 20, .damage = 1};
    static const vf3_native_preview_command commands[] = {
        {.trigger = VF3_NATIVE_ACTION_KICK, .action = VF3_NATIVE_ACTION_KICK, .strike = &strike,
         .id = 4, .chain_from = 3, .chain_end = 6, .chain_at = 6},
        {.trigger = VF3_NATIVE_ACTION_PUNCH, .action = VF3_NATIVE_ACTION_PUNCH, .strike = &strike,
         .id = 3, .chain_from = 2, .chain_end = 4, .chain_at = 4},
        {.trigger = VF3_NATIVE_ACTION_PUNCH, .action = VF3_NATIVE_ACTION_PUNCH, .strike = &strike,
         .id = 2, .chain_from = 1, .chain_end = 9, .chain_at = 9},
        {.trigger = VF3_NATIVE_ACTION_PUNCH, .action = VF3_NATIVE_ACTION_PUNCH, .strike = &strike,
         .id = 1},
    };
    for (unsigned presses = 2; presses <= 4; ++presses) {
        vf3_native_fight fight;
        vf3_native_fight_init(&fight);
        fight.player.preview_commands = commands;
        fight.player.preview_command_count = 4;
        unsigned seen[5] = {0};
        for (unsigned tick = 1; tick <= 45; ++tick) {
            uint32_t input = 0;
            if (tick < 2 * presses && (tick & 1))
                input = tick == 7 ? VF3_NATIVE_KICK : VF3_NATIVE_PUNCH;
            vf3_native_fight_step_pair(&fight, input, 0, NULL, NULL);
            const vf3_native_preview_command *now = fight.player.active_preview_command;
            if (now && !seen[now->id])
                seen[now->id] = tick;
            if (tick == 10)
                CHECK(fight.player.combo_count == presses - 2, "a started move stayed queued");
        }
        CHECK(seen[1] == 1 && seen[2] == 10, "second move did not wait for tick 9 of the first");
        CHECK(seen[3] == (presses > 2 ? 14u : 0u), "third move did not wait for the second");
        CHECK(seen[4] == (presses > 3 ? 20u : 0u), "fourth move did not wait for the third");
        CHECK(!fight.player.combo_count, "combo presses were left waiting");
    }
    /* Without its parent a waiting press is dropped, not started later. */
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    fight.player.preview_commands = commands;
    fight.player.preview_command_count = 4;
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_PUNCH, 0, NULL, NULL);
    vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_PUNCH, 0, NULL, NULL);
    fight.player.active_preview_command = NULL;
    vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    CHECK(!fight.player.combo_count, "a press outlived its parent move");

    /* Nor may it follow some other move that replaced the parent. */
    vf3_native_fight_init(&fight);
    fight.player.preview_commands = commands;
    fight.player.preview_command_count = 4;
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_PUNCH, 0, NULL, NULL);
    vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_PUNCH, 0, NULL, NULL);
    fight.player.active_preview_command = &commands[0];
    for (unsigned tick = 4; tick <= 8; ++tick)
        vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    CHECK(fight.player.active_preview_command == &commands[0] && !fight.player.combo_count,
          "a press followed a move that was not its parent");
}

/* A recorded reaction: the defender plays the clip, moves with its root,
 * slides off by two thirds less each tick and gets no instant knockback. */
static void check_recorded_reaction(void)
{
    static const vf3_native_move_motion reaction = {0};
    static const vf3_native_strike strike = {.first = 1, .end = 3, .duration = 8, .damage = 10};
    const vf3_native_preview_command command = {
        .trigger = VF3_NATIVE_ACTION_PUNCH, .action = VF3_NATIVE_ACTION_PUNCH, .strike = &strike,
        .hit_reaction = &reaction, .hit_reaction_ticks = 5, .hit_push = 0.9f};
    CHECK(vf3_native_preview_command_valid(&command), "reaction command rejected");
    vf3_native_preview_command broken = command;
    broken.hit_reaction_ticks = 0;
    CHECK(!vf3_native_preview_command_valid(&broken), "reaction without a length accepted");

    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned guard = 0; guard < 2; ++guard) {
            vf3_native_fight fight;
            float forward = -0.18f;
            int overlap = 1;
            vf3_native_fight_init(&fight);
            vf3_native_fighter *actor = side ? &fight.cpu : &fight.player;
            vf3_native_fighter *other = side ? &fight.player : &fight.cpu;
            fight.player.x = 0.4f;
            fight.cpu.x = 0.6f;
            actor->preview_commands = &command;
            actor->preview_command_count = 1;
            const float away = side ? -1.0f : 1.0f;
            float before = other->x;
            unsigned hit = 0;
            for (unsigned tick = 0; tick < 4 && !hit; ++tick) {
                const uint32_t press = tick ? 0 : VF3_NATIVE_PUNCH;
                const uint32_t block = guard ? VF3_NATIVE_GUARD : 0;
                before = other->x;
                vf3_native_fight_step_pair(&fight, side ? block : press, side ? press : block,
                                           fixed_pose_contact, &overlap);
                hit = (side ? fight.cpu_contact : fight.player_contact).attack != 0;
            }
            CHECK(hit, "the strike never landed");
            if (guard) {
                CHECK(!other->active_preview_motion && !other->reaction_travels,
                      "a blocked strike played the reaction");
                continue;
            }
            CHECK(other->active_preview_motion == &reaction && other->reaction_travels &&
                  other->action == VF3_NATIVE_HIT, "the reaction did not start");
            CHECK(other->x == before, "a recorded reaction was also knocked back");
            fight.attack_travel = test_attack_travel;
            fight.attack_travel_context = &forward;
            /* 0.9 units of slide then 0.6, 0.4; the root adds 0.18 backwards. */
            const float slide[] = {0.9f, 0.6f, 0.4f, 0.8f / 3.0f};
            for (unsigned tick = 0; tick < 4; ++tick) {
                before = other->x;
                vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
                CHECK(fabsf((other->x - before) * away -
                            (slide[tick] + 0.18f) / VF3_NATIVE_RING_SCENE_WIDTH) < 1e-6f,
                      "wrong reaction movement");
            }
            /* Five ticks counting the one that landed. */
            CHECK(other->action == VF3_NATIVE_IDLE && !other->reaction_travels &&
                  !other->active_preview_motion, "the reaction did not end");
        }
    }
}

static void check_preview_multiple_impacts(void)
{
    const vf3_native_strike strike = {.first = 1, .end = 3, .duration = 9, .damage = 7};
    const vf3_native_hit_window windows[] = {{3, 5, 11}, {6, 8, 13}};
    const vf3_native_preview_command command = {
        .trigger = VF3_NATIVE_ACTION_PUNCH, .action = VF3_NATIVE_ACTION_PUNCH, .strike = &strike,
        .extra_hits = windows, .extra_hit_count = 2
    };
    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned scenario = 0; scenario < 3; ++scenario) {
            vf3_native_fight fight;
            vf3_native_fight_init(&fight);
            vf3_native_fighter *actor = side ? &fight.cpu : &fight.player;
            const vf3_native_contact_event *event = side ? &fight.cpu_contact : &fight.player_contact;
            actor->preview_commands = &command;
            actor->preview_command_count = 1;
            for (unsigned tick = 1; tick <= 9; ++tick) {
                const uint32_t input = tick == 1 ? VF3_NATIVE_PUNCH : 0;
                const uint32_t defense = scenario == 2 ? VF3_NATIVE_GUARD : 0;
                int overlap = scenario != 1 || tick > 3;
                vf3_native_fight_step_pair(&fight, side ? defense : input, side ? input : defense,
                                           fixed_pose_contact, &overlap);
                const bool contact = (tick == 2 && scenario != 1) || tick == 4 || tick == 7;
                const int damage = scenario == 2 || !contact ? 0 : tick == 2 ? 7 : tick == 4 ? 11 : 13;
                CHECK((event->attack != VF3_NATIVE_IDLE) == contact &&
                      event->damage == damage && event->blocked == (contact && scenario == 2),
                      "multiple-impact window was missed or resolved more than once");
            }
        }
    }
}

static void check_preview_throw_escape(void)
{
    const vf3_native_strike strike = {.first = 3, .end = 5, .duration = 7, .damage = 19};
    const vf3_native_preview_command command = {
        .trigger = VF3_NATIVE_ACTION_THROW, .action = VF3_NATIVE_ACTION_THROW,
        .strike = &strike, .escape_window = 2
    };
    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned scenario = 0; scenario < 4; ++scenario) {
            vf3_native_fight fight;
            vf3_native_fight_init(&fight);
            vf3_native_fighter *actor = side ? &fight.cpu : &fight.player;
            const vf3_native_fighter *target = side ? &fight.player : &fight.cpu;
            const vf3_native_contact_event *event = side ? &fight.cpu_contact : &fight.player_contact;
            actor->preview_commands = &command;
            actor->preview_command_count = 1;
            const unsigned pause = scenario == 3;
            const unsigned escape_tick = scenario == 0 ? 2 : scenario == 1 ? 3 : 4;
            int overlap = 1;
            for (unsigned tick = 1; tick <= 7 + pause; ++tick) {
                if (tick == 4)
                    fight.hitstop_remaining = pause;
                const uint32_t attack = tick == 1 ? VF3_NATIVE_THROW : 0;
                const uint32_t defense = VF3_NATIVE_GUARD | (tick >= escape_tick ? VF3_NATIVE_ESCAPE : 0);
                vf3_native_fight_step_pair(&fight, side ? defense : attack, side ? attack : defense,
                                           fixed_pose_contact, &overlap);
                const bool contact = tick == 4 + pause;
                CHECK((event->attack != VF3_NATIVE_IDLE) == contact &&
                      event->escaped == (contact && scenario != 0) &&
                      event->damage == (contact && scenario == 0 ? 19 : 0),
                      "throw escape rearmed on hold, was lost in hitstop or resolved twice");
            }
            CHECK(target->health == (scenario == 0 ? 81 : 100), "throw escape changed life");
        }
    }
}

static void check_preview_throw_damage(void)
{
    const vf3_native_move_motion victim_motion = {0};
    const vf3_native_strike strike = {.first = 1, .end = 2, .duration = 8, .damage = 1};
    const vf3_native_throw_damage damage[] = {{2, 5}, {4, 7}};
    const vf3_native_preview_command command = {
        .trigger = VF3_NATIVE_ACTION_THROW, .action = VF3_NATIVE_ACTION_THROW,
        .strike = &strike, .escape_window = 1, .throw_reaction = &victim_motion,
        .throw_reaction_ticks = 6, .throw_damage = damage, .throw_damage_count = 2
    };
    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned scenario = 0; scenario < 3; ++scenario) {
            const bool escaped = scenario == 1;
            const bool lethal = scenario == 2;
            vf3_native_fight fight;
            vf3_native_fight_init(&fight);
            vf3_native_fighter *actor = side ? &fight.cpu : &fight.player;
            vf3_native_fighter *target = side ? &fight.player : &fight.cpu;
            actor->preview_commands = &command;
            actor->preview_command_count = 1;
            target->health = lethal ? 8 : 100;
            for (unsigned tick = 1; tick <= 8; ++tick) {
                const uint32_t attack = tick == 1 ? VF3_NATIVE_THROW : 0;
                const uint32_t defense = escaped && tick == 2 ? VF3_NATIVE_ESCAPE : 0;
                int overlap = tick <= 2;
                if (tick == 3)
                    fight.hitstop_remaining = 1;
                vf3_native_fight_step_pair(&fight, side ? defense : attack, side ? attack : defense,
                                          fixed_pose_contact, &overlap);
                const int scheduled = escaped ? 0 : tick == 5 ? 5 : tick == 7 ? (lethal ? 2 : 7) : 0;
                CHECK(target->preview_throw_damage_taken == scheduled,
                      "throw damage did not follow the unpaused reaction ticks");
            }
            CHECK(target->health == (escaped ? 100 : lethal ? 0 : 87) && !target->preview_throw,
                  "throw schedule did not finish or was applied on escape");
            CHECK(!lethal || fight.round_result == VF3_NATIVE_RESULT_KNOCKOUT,
                  "lethal throw damage did not end the round");
        }
    }
}

static void check_preview_hitstop(void)
{
    static const vf3_native_strike strikes[VF3_NATIVE_BASIC_STRIKES] = {
        {.first = 1, .end = 3, .duration = 4, .damage = 12},
        {.first = 2, .end = 3, .duration = 5, .damage = 20}
    };
    for (unsigned side = 0; side < 2; ++side) {
        for (unsigned block = 0; block < 2; ++block) {
            vf3_native_fight fight;
            int overlap = 1;
            vf3_native_fight_init(&fight);
            fight.preview_hitstop_hit_ticks = 3;
            fight.preview_hitstop_block_ticks = 2;
            vf3_native_fighter *attacker = side ? &fight.cpu : &fight.player;
            vf3_native_fighter *defender = side ? &fight.player : &fight.cpu;
            const vf3_native_contact_event *event = side ? &fight.cpu_contact : &fight.player_contact;
            attacker->strikes = defender->strikes = strikes;
            const uint32_t guard = block ? VF3_NATIVE_GUARD : 0;
            vf3_native_fight_step_pair(&fight, side ? guard : VF3_NATIVE_PUNCH,
                side ? VF3_NATIVE_PUNCH : guard, fixed_pose_contact, &overlap);
            CHECK(!fight.hitstop_remaining, "startup scheduled a pause before contact");
            vf3_native_fight_step_pair(&fight, side ? guard : 0, side ? 0 : guard,
                fixed_pose_contact, &overlap);
            const unsigned duration = block ? 2 : 3;
            const int life = defender->health;
            const unsigned timer = fight.timer_frames;
            const vf3_native_fighter saved_attacker = *attacker, saved_defender = *defender;
            CHECK(event->attack == VF3_NATIVE_ACTION_PUNCH && event->blocked == block &&
                  life == fight.health_limit - (block ? 0 : 12) &&
                  !fight.hitstop_tick && fight.hitstop_remaining == duration,
                  "strike selected the wrong preview pause");

            for (unsigned paused = 0; paused < duration; ++paused) {
                const uint32_t request = paused == 0 ? VF3_NATIVE_KICK : 0;
                vf3_native_fight_step_pair(&fight, side ? guard : request,
                    side ? request : guard, fixed_pose_contact, &overlap);
                CHECK(fight.hitstop_tick && fight.hitstop_remaining == duration - paused - 1 &&
                      fight.timer_frames == timer && event->attack == VF3_NATIVE_IDLE,
                      "paused tick advanced the timer or repeated the contact");
                CHECK(attacker->action_frame == saved_attacker.action_frame &&
                      defender->action_frame == saved_defender.action_frame &&
                      attacker->pose_frame == saved_attacker.pose_frame &&
                      defender->pose_frame == saved_defender.pose_frame &&
                      attacker->x == saved_attacker.x && defender->x == saved_defender.x &&
                      defender->health == life, "paused tick advanced the fighters");
            }
            overlap = 0;
            vf3_native_fight_step_pair(&fight, 0, 0, fixed_pose_contact, &overlap);
            CHECK(!fight.hitstop_tick && fight.timer_frames == timer - 1 &&
                  attacker->action_frame == saved_attacker.action_frame + 1,
                  "fight did not resume on the first tick after hitstop");
            vf3_native_fight_step_pair(&fight, 0, 0, fixed_pose_contact, &overlap);
            CHECK(attacker->action == VF3_NATIVE_IDLE, "pause changed the remaining recovery");
            vf3_native_fight_step_pair(&fight, 0, 0, fixed_pose_contact, &overlap);
            CHECK(attacker->action == VF3_NATIVE_ACTION_KICK,
                  "attack pressed during hitstop was lost before recovery ended");
        }
    }
}

static void check_scripted_match(void)
{
    static const vf3_native_strike strikes[VF3_NATIVE_BASIC_STRIKES] = {
        {.first = 1, .end = 2, .duration = 4, .damage = 20}
    };
    vf3_native_fight fight;
    int overlap = 1;
    vf3_native_fight_init(&fight);
    fight.player.strikes = strikes;
    fight.preview_hitstop_hit_ticks = 3;
    fight.health_limit = 12;
    fight.phase = VF3_NATIVE_TITLE;
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_START, 0, NULL, NULL);

    for (int round = 1; round <= 2; ++round) {
        vf3_native_fight_step_pair(&fight, VF3_NATIVE_PUNCH, 0, fixed_pose_contact, &overlap);
        CHECK(fight.phase == VF3_NATIVE_FIGHT, "scripted round ended before the active tick");
        vf3_native_fight_step_pair(&fight, 0, 0, fixed_pose_contact, &overlap);
        CHECK(fight.phase == VF3_NATIVE_ROUND_END && fight.round_result == VF3_NATIVE_RESULT_KNOCKOUT &&
              fight.cpu.health == 0 && fight.player.rounds == round && fight.player_contact.damage == 12 &&
              fight.hitstop_remaining == 0,
              "scripted knockout failed to award the round or clamp damage");
        vf3_native_fight_step_pair(&fight, VF3_NATIVE_START, 0, NULL, NULL);
    }
    CHECK(fight.phase == VF3_NATIVE_MATCH_END, "scripted match did not end after two wins");
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_REMATCH, 0, NULL, NULL);
    CHECK(fight.phase == VF3_NATIVE_FIGHT && fight.round_number == 1 &&
          fight.player.rounds == 0 && fight.cpu.health == 12, "scripted rematch did not reset the match");
}

static void check_rendered_pose_capsules(void)
{
    vf3_native_fighter attacker = {.facing = 1};
    vf3_native_fighter defender = {.facing = -1};
    float joints[18][16];
    for (unsigned i = 0; i < sizeof joints / sizeof joints[0]; ++i)
        vf3_native_matrix_identity(joints[i]);
    joints[4][12] = 0.3f;
    joints[5][12] = 0.6f;
    vf3_native_capsule strike[VF3_NATIVE_CAPSULE_LIMIT], body[VF3_NATIVE_CAPSULE_LIMIT];
    vf3_native_collision_result result;
    const float center[3] = {0, 0, 0}, close[3] = {0.81f, 0, 0};
    vf3_native_pose_capsules(strike, &attacker, center, joints, VF3_NATIVE_ACTION_PUNCH);
    vf3_native_pose_capsules(body, &defender, close, joints, VF3_NATIVE_IDLE);
    CHECK(vf3_native_capsule_collide(strike, VF3_NATIVE_CAPSULE_LIMIT, body,
          VF3_NATIVE_CAPSULE_LIMIT, &result) == 0 && result.overlap_pairs,
          "extended hand did not reach the defender's pose");

    const float higher[3] = {0.81f, 0.6f, 0};
    vf3_native_pose_capsules(body, &defender, higher, joints, VF3_NATIVE_IDLE);
    CHECK(vf3_native_capsule_collide(strike, VF3_NATIVE_CAPSULE_LIMIT, body,
          VF3_NATIVE_CAPSULE_LIMIT, &result) == 0 && !result.overlap_pairs,
          "a body above the hand produced a phantom hit");
}

static void check_guard_followup(void)
{
    for (unsigned kind_index = 0; kind_index < 2; ++kind_index) {
        vf3_native_fight fight;
        vf3_native_fight_init(&fight);
        fight.player.fighter_kind = kind_index ? 7 : 0;
        /* Keep the AI in a launch recovery so it neither attacks nor moves. */
        fight.cpu.action = VF3_NATIVE_LAUNCHED;
        fight.cpu.action_frame = 0;

        /* 0x93 entry: ten frames, then the stance clip for two. */
        vf3_native_fight_step(&fight, VF3_NATIVE_GUARD);
        CHECK(fight.player.pose == VF3_NATIVE_POSE_GUARD && fight.player.pose_frame == 0,
              "guard press did not start the 0x93 entry");
        for (unsigned i = 1; i < 10; ++i) {
            vf3_native_fight_step(&fight, VF3_NATIVE_GUARD);
            CHECK(fight.player.pose == VF3_NATIVE_POSE_GUARD,
                  "guard entry clip ended before its tenth frame");
        }
        CHECK(fight.player.pose_frame == 9, "guard entry frame count mismatch");
        vf3_native_fight_step(&fight, VF3_NATIVE_GUARD);
        CHECK(fight.player.pose == VF3_NATIVE_POSE_GUARD_ENTRY && fight.player.pose_frame == 0,
              "guard did not hand off to the stance entry clip");
        vf3_native_fight_step(&fight, VF3_NATIVE_GUARD);
        CHECK(fight.player.pose == VF3_NATIVE_POSE_GUARD_ENTRY && fight.player.pose_frame == 1,
              "guard stance entry did not advance");
        vf3_native_fight_step(&fight, VF3_NATIVE_GUARD);
        CHECK(fight.player.pose == VF3_NATIVE_POSE_GUARD_HOLD && fight.player.pose_frame == 0,
              "guard did not enter the hold clip");

        /* Release during the hold: the current 20-frame cycle finishes. */
        vf3_native_fight_step(&fight, 0);
        CHECK(fight.player.pose == VF3_NATIVE_POSE_GUARD_HOLD,
              "guard release cut the hold clip before its cycle ended");
        unsigned held = 1;
        while (fight.player.pose == VF3_NATIVE_POSE_GUARD_HOLD && held < 40) {
            vf3_native_fight_step(&fight, 0);
            ++held;
        }
        CHECK(fight.player.pose == VF3_NATIVE_POSE_IDLE,
              "guard did not return to idle after the hold cycle");
        CHECK(held == 20, "guard hold cycle length mismatch");

        /* Holding keeps the hold clip looping past its cycle. */
        vf3_native_fight_step(&fight, VF3_NATIVE_GUARD);
        unsigned steps = 1;
        while (fight.player.pose != VF3_NATIVE_POSE_GUARD_HOLD && steps < 40) {
            vf3_native_fight_step(&fight, VF3_NATIVE_GUARD);
            ++steps;
        }
        CHECK(fight.player.pose == VF3_NATIVE_POSE_GUARD_HOLD,
              "second guard press did not reach the hold clip");
        for (unsigned i = 0; i < 25; ++i)
            vf3_native_fight_step(&fight, VF3_NATIVE_GUARD);
        CHECK(fight.player.pose == VF3_NATIVE_POSE_GUARD_HOLD,
              "guard hold clip did not persist while guarding");

        /* A movement input on release pre-empts the guard tail. */
        vf3_native_fight_step(&fight, VF3_NATIVE_MOVE_RIGHT);
        CHECK(fight.player.pose == VF3_NATIVE_POSE_ADVANCE,
              "movement on release did not leave the guard tail");
    }
}

/* The retail catch test replaces the hand contact for a plain throw. */
static void check_throw_range(void)
{
    static const vf3_native_throw_damage later[] = {{3, 7}};
    const vf3_native_move_motion victim = {0};
    const vf3_native_strike strike = {.first = 0, .end = 2, .duration = 8};
    const vf3_native_preview_command caught = {
        .trigger = VF3_NATIVE_ACTION_THROW, .action = VF3_NATIVE_ACTION_THROW,
        .strike = &strike, .throw_reaction = &victim, .throw_reaction_ticks = 6,
        .throw_damage = later, .throw_damage_count = 1};
    CHECK(vf3_native_preview_command_valid(&caught), "catch command rejected");

    for (unsigned side = 0; side < 2; ++side) {
        /* range, what the hand contact would answer, expected life lost */
        const int cases[][3] = {
            {VF3_NATIVE_THROW_IN_RANGE, 0, 7},
            {VF3_NATIVE_THROW_OUT_OF_RANGE, 1, 0},
            {VF3_NATIVE_THROW_UNKNOWN, 0, 0}};
        for (unsigned n = 0; n < 3; ++n) {
            vf3_native_fight fight;
            vf3_native_fight_init(&fight);
            vf3_native_fighter *actor = side ? &fight.cpu : &fight.player;
            vf3_native_fighter *other = side ? &fight.player : &fight.cpu;
            actor->standing_catch = &caught;
            actor->throw_range = (uint8_t)cases[n][0];
            int overlap = cases[n][1];
            const int before = other->health;
            for (unsigned tick = 0; tick < 12; ++tick) {
                const uint32_t input = tick ? 0 : VF3_NATIVE_THROW;
                vf3_native_fight_step_pair(&fight, side ? 0 : input,
                    side ? input : 0, fixed_pose_contact, &overlap);
                if (!tick)
                    CHECK((actor->active_preview_command == &caught) ==
                          (cases[n][0] == VF3_NATIVE_THROW_IN_RANGE),
                          "catch command chosen at the wrong range");
                /* The range moving afterwards must not undo the choice. */
                actor->throw_range = VF3_NATIVE_THROW_OUT_OF_RANGE;
            }
            CHECK(before - other->health == cases[n][2], "wrong throw outcome");
        }
    }

    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    fight.player.throw_range = fight.cpu.throw_range = VF3_NATIVE_THROW_IN_RANGE;
    int overlap = 1;
    for (unsigned tick = 0; tick < 12; ++tick)
        vf3_native_fight_step_pair(&fight, tick ? 0 : VF3_NATIVE_THROW,
            tick ? 0 : VF3_NATIVE_THROW, fixed_pose_contact, &overlap);
    CHECK(fight.player.health == fight.cpu.health && fight.player.health == fight.health_limit,
          "two catches on one tick did not cancel");
}

/* A catch with recorded choreography: both fighters stand where their paths
 * say, change clips on the recorded ticks and are not pushed apart. */
static void check_throw_path(void)
{
    static const vf3_native_throw_damage later[] = {{3, 7}};
    const vf3_native_move_motion clips[4] = {{0}};
    const vf3_native_strike strike = {.first = 0, .end = 2, .duration = 10};
    static const float ahead[12][2] = {
        {0.0f, 0.0f}, {0.1f, 0.0f}, {0.2f, 0.158f}, {0.3f, 0.158f},
        {0.4f, 0.158f}, {0.5f, 0.158f}, {0.6f, 0.158f}, {0.7f, 0.158f},
        {0.8f, 0.158f}, {0.9f, 0.158f}, {1.0f, 0.158f}, {1.1f, 0.158f}};
    static const float held[12][2] = {
        {1.4f, 0.0f}, {1.2f, 0.0f}, {0.8f, 0.158f}, {0.3f, 0.158f},
        {0.4f, 0.158f}, {0.5f, 0.158f}, {0.6f, 0.158f}, {0.7f, 0.158f},
        {0.8f, 0.158f}, {0.9f, 0.158f}, {1.0f, 0.158f}, {1.1f, 0.158f}};
    const vf3_native_throw_path thrower = {ahead, 10, 0.0f}, victim = {held, 12, 1.4f};
    const vf3_native_preview_command caught = {
        .trigger = VF3_NATIVE_ACTION_THROW, .action = VF3_NATIVE_ACTION_THROW,
        .strike = &strike, .motion = &clips[0],
        .throw_reaction = &clips[1], .throw_reaction_ticks = 12,
        .throw_damage = later, .throw_damage_count = 1,
        .throw_path = &thrower, .throw_victim_path = &victim,
        .thrower_follow = {&clips[2]}, .thrower_follow_start = {6},
        .throw_follow = {&clips[3]}, .throw_follow_start = {4},
        .throw_turn_tick = 8};
    CHECK(vf3_native_preview_command_valid(&caught), "choreographed catch rejected");

    /* The third run knocks the caught fighter out on the damage tick. */
    for (unsigned run = 0; run < 3; ++run) {
        const unsigned side = run & 1u;
        vf3_native_fight fight;
        vf3_native_fight_init(&fight);
        fight.player.x = 0.45f;
        fight.cpu.x = 0.45f + 1.2f / VF3_NATIVE_RING_SCENE_WIDTH;
        fight.player.depth = fight.cpu.depth = 0.5f;
        vf3_native_fighter *actor = side ? &fight.cpu : &fight.player;
        vf3_native_fighter *other = side ? &fight.player : &fight.cpu;
        const float direction = side ? -1.0f : 1.0f, origin = actor->x;
        const float base = 1.2f - 1.4f;
        actor->standing_catch = &caught;
        actor->throw_range = VF3_NATIVE_THROW_IN_RANGE;
        if (run == 2)
            other->health = 5;
        unsigned followed = 0;
        float left_at = 0.0f;
        for (unsigned tick = 0; tick < 24; ++tick) {
            const uint32_t input = tick ? 0 : VF3_NATIVE_THROW;
            int overlap = 0;
            vf3_native_fight_step_pair(&fight, side ? 0 : input,
                side ? input : 0, fixed_pose_contact, &overlap);
            if (actor->throw_path && actor->action_frame > 0) {
                const unsigned at = (unsigned)actor->action_frame;
                const float slide = base * (1.0f - 1.0f / (float)(1u << at));
                const float x = origin + direction * (ahead[at][0] + slide) /
                                VF3_NATIVE_RING_SCENE_WIDTH;
                const float depth = 0.5f + direction * ahead[at][1] /
                                    VF3_NATIVE_RING_SCENE_DEPTH;
                CHECK(fabsf(actor->x - x) < 1e-5f && fabsf(actor->depth - depth) < 1e-5f,
                      "thrower left its path");
                CHECK(actor->active_preview_motion == &clips[at < 6 ? 0 : 2] &&
                      actor->clip_start == (at < 6 ? 0u : 6u), "thrower clip wrong");
                ++followed;
            }
            /* The thrower finishes first and must not be pushed off the
             * spot while the other fighter is still held. */
            if (actor->throw_path)
                left_at = actor->x;
            else if (other->throw_path && left_at != 0.0f)
                CHECK(actor->x == left_at, "thrower was pushed off a held fighter");
            if (other->throw_path && other->action_frame > 0) {
                const unsigned at = (unsigned)other->action_frame;
                const float x = origin + direction * (held[at][0] + base) /
                                VF3_NATIVE_RING_SCENE_WIDTH;
                const float depth = 0.5f + direction * held[at][1] /
                                    VF3_NATIVE_RING_SCENE_DEPTH;
                CHECK(fabsf(other->x - x) < 1e-5f && fabsf(other->depth - depth) < 1e-5f,
                      "caught fighter left its path");
                CHECK(other->active_preview_motion == &clips[at < 4 ? 1 : 3] &&
                      other->clip_start == (at < 4 ? 0u : 4u), "caught clip wrong");
                CHECK(other->facing == (at < 8 ? (int)direction : -(int)direction),
                      "caught fighter faced the wrong way");
                ++followed;
            }
        }
        if (run == 2) {
            CHECK(!other->health && !other->throw_path && !other->clip_start,
                  "knocked-out fighter stayed on the catch path");
            continue;
        }
        CHECK(followed >= 18, "catch paths were not followed");
        CHECK(!actor->throw_path && !other->throw_path && !actor->clip_start &&
              !other->clip_start, "catch state outlived the catch");
    }
}

static void check_dash(void)
{
    static const vf3_native_move_motion forward, back;
    static const float ahead[] = {0.0f, 0.2f, 0.5f}, away[] = {-0.1f, -0.4f};
    static const vf3_native_dash dashes[] = {{&forward, ahead, 3}, {&back, away, 2}};
    vf3_native_fight fight;
    unsigned gap;

    for (gap = VF3_NATIVE_DASH_TAP_TICKS; gap <= VF3_NATIVE_DASH_TAP_TICKS + 1u; ++gap) {
        vf3_native_fight_init(&fight);
        fight.player.dashes = dashes;
        vf3_native_fight_step_pair(&fight, VF3_NATIVE_MOVE_RIGHT, 0, NULL, NULL);
        for (unsigned i = 1; i < gap; ++i) vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
        vf3_native_fight_step_pair(&fight, VF3_NATIVE_MOVE_RIGHT, 0, NULL, NULL);
        CHECK((fight.player.dashing == &dashes[VF3_NATIVE_DASH_FORWARD]) ==
              (gap == VF3_NATIVE_DASH_TAP_TICKS), "wrong double tap window");
    }

    /* Forward runs its travel towards the opponent, in depth too, and ends. */
    vf3_native_fight_init(&fight);
    fight.player.dashes = dashes;
    fight.cpu.depth = fight.player.depth + 0.2f;
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_MOVE_RIGHT, 0, NULL, NULL);
    vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    const float x = fight.player.x, depth = fight.player.depth;
    for (unsigned i = 0; i < 3; ++i) {
        vf3_native_fight_step_pair(&fight, i ? 0 : VF3_NATIVE_MOVE_RIGHT, 0, NULL, NULL);
        CHECK(fight.player.pose == VF3_NATIVE_POSE_ADVANCE &&
              fight.player.pose_frame == i &&
              fight.player.active_preview_motion == &forward, "dash did not play its clip");
    }
    const float went_x = (fight.player.x - x) * VF3_NATIVE_RING_SCENE_WIDTH;
    const float went_z = (fight.player.depth - depth) * VF3_NATIVE_RING_SCENE_DEPTH;
    CHECK(fabsf(hypotf(went_x, went_z) - 0.5f) < 0.001f && went_z > 0.05f,
          "dash did not travel towards the opponent");
    vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    CHECK(!fight.player.dashing && !fight.player.active_preview_motion, "dash did not end");

    /* Two taps back retreat; an attack cuts the dash short. */
    vf3_native_fight_init(&fight);
    fight.player.dashes = dashes;
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_MOVE_LEFT, 0, NULL, NULL);
    vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    const float start = fight.player.x;
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_MOVE_LEFT, 0, NULL, NULL);
    CHECK(fight.player.dashing == &dashes[VF3_NATIVE_DASH_BACK] &&
          fight.player.pose == VF3_NATIVE_POSE_RETREAT && fight.player.x < start,
          "back dash did not retreat");
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_PUNCH, 0, NULL, NULL);
    CHECK(!fight.player.dashing && fight.player.action == VF3_NATIVE_ACTION_PUNCH &&
          !fight.player.active_preview_motion, "punch did not cut the dash");

    /* A move with its own clip keeps it when it cuts the dash. */
    static const vf3_native_move_motion strike_clip;
    vf3_native_fight_init(&fight);
    fight.player.dashes = dashes;
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_MOVE_RIGHT, 0, NULL, NULL);
    vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_MOVE_RIGHT, 0, NULL, NULL);
    fight.player.action = VF3_NATIVE_ACTION_PUNCH;
    fight.player.active_preview_motion = &strike_clip;
    vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    CHECK(!fight.player.dashing && fight.player.active_preview_motion == &strike_clip,
          "dash took the clip of the move that cut it");

    /* Forward then back is not a double tap. */
    vf3_native_fight_init(&fight);
    fight.player.dashes = dashes;
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_MOVE_RIGHT, 0, NULL, NULL);
    vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_MOVE_LEFT, 0, NULL, NULL);
    CHECK(!fight.player.dashing, "opposite taps dashed");
}

int main(void)
{
    check_throw_range();
    check_throw_path();
    check_dash();
    check_start_move_rematch();
    check_hit_guard_and_match();
    check_timeout();
    check_attack_windows();
    check_round_combat();
    check_pose_and_contact();
    check_preview_contact_units();
    check_fighter_separation();
    check_motion_step();
    check_attack_travel();
    check_same_kind_motion_step();
    check_diagonal_motion_step();
    check_launch_contacts();
    check_posed_launch_contacts();
    check_recovered_strike();
    check_counter_damage();
    check_queued_attack();
    check_scripted_pair();
    check_preview_directional_commands();
    check_preview_strike_profiles();
    check_preview_throw_profile();
    check_preview_move_chain();
    check_buffered_combo();
    check_recorded_reaction();
    check_preview_multiple_impacts();
    check_preview_throw_escape();
    check_preview_throw_damage();
    check_preview_hitstop();
    check_scripted_match();
    check_guard_followup();
    check_rendered_pose_capsules();
    puts(failures ? "native_fight_replay: FAIL" : "native_fight_replay: PASS");
    return failures ? 1 : 0;
}
