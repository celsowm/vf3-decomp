/* Deterministic checks for the native match shell and round lifecycle. */
#include "fight.h"
#include "collision.h"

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
                           const vf3_native_fighter *defender)
{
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

int main(void)
{
    check_start_move_rematch();
    check_hit_guard_and_match();
    check_timeout();
    check_attack_windows();
    check_round_combat();
    check_pose_and_contact();
    check_preview_contact_units();
    puts(failures ? "native_fight_replay: FAIL" : "native_fight_replay: PASS");
    return failures ? 1 : 0;
}
