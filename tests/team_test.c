/* Team Battle's rules, and the health the winner of a bout goes on with:
 * team_test extract/gamedata */
#include "fight.h"
#include "retail_fight.h"
#include "team.h"

#include <stdio.h>
#include <stdlib.h>

#define CHECK(x) do { if (!(x)) { printf("team_test: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static vf3_retail_file read_file(const char *folder, const char *name)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *f = fopen(path, "rb");
    if (!f) return (vf3_retail_file){0};
    fseek(f, 0, SEEK_END);
    const long size = ftell(f);
    rewind(f);
    void *data = malloc((size_t)size);
    const size_t got = data ? fread(data, 1, (size_t)size, f) : 0;
    fclose(f);
    return (vf3_retail_file){data, got};
}

static int rules(const vf3_retail_file *program)
{
    vf3_team_choice choice;
    vf3_team_open(&choice, 4);
    CHECK(!vf3_team_pick(&choice, 0, false) && !vf3_team_pick(&choice, 7, true));
    CHECK(!vf3_team_pick(&choice, 0, true) && vf3_team_pick(&choice, 7, false));
    CHECK(choice.costume[0] == 0 && choice.costume[1] == 20 && choice.costume[2] == 0 && choice.costume[3] == 20);
    CHECK(!vf3_team_order(&choice, true));
    CHECK(choice.costume[0] == 20 && choice.costume[3] == 0);
    unsigned fields = 1;
    while (!vf3_team_order(&choice, false)) ++fields;
    CHECK(fields + 1u == VF3_TEAM_ORDER_FIELDS);

    for (uint32_t start = 1; start < 200u; ++start) {
        vf3_team team;
        uint32_t seed = start;
        vf3_team_begin(&team, &choice, &seed);
        for (unsigned fight = 1; fight <= VF3_ARCADE_FIGHTS; ++fight) {
            vf3_team_meet(&team, fight);
            for (unsigned i = 0; i < team.size; ++i) {
                const uint8_t costume = vf3_team_member(&team, 1, i);
                CHECK(costume < 26u && costume % 13u == team.ladder[i][fight - 1u]);
                CHECK((costume % 13u == VF3_ARCADE_DURAL) == (fight == VF3_ARCADE_FIGHTS));
                for (unsigned j = 0; j < team.size; ++j) CHECK(costume != team.costume[0][j]);
            }
            const uint8_t stage = vf3_team_stage(&team, fight, program->data, program->size, &seed) & 15u;
            CHECK(stage && stage != 3u && stage != 10u);
        }
    }
    return 0;
}

/* Plays rounds that end at once, with these fighters down; a zero ends the list. */
static vf3_native_fight match(int points, const char *downs)
{
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    fight.rounds_to_win = points;
    const vf3_native_played_round standing = {.health = {200, 200}};
    vf3_native_fight_step_played(&fight, VF3_NATIVE_START, &standing);
    for (; *downs; ++downs) {
        while (fight.phase == VF3_NATIVE_FIGHT && fight.ready_frames)
            vf3_native_fight_step_played(&fight, 0, &standing);
        const vf3_native_played_round over = {.health = {100, 100}, .down = {*downs != 'R', *downs != 'L'}};
        vf3_native_fight_step_played(&fight, 0, &over);
        for (int i = 0; i < 2000 && fight.phase == VF3_NATIVE_ROUND_END; ++i)
            vf3_native_fight_step_played(&fight, 0, &standing);
    }
    return fight;
}

/* R: the right one is down, L: the left one, D: both. */
static int draws(void)
{
    vf3_native_fight fight = match(3, "D");
    CHECK(fight.player.rounds == 1 && fight.cpu.rounds == 1 && fight.round_number == 2);
    CHECK(fight.phase == VF3_NATIVE_FIGHT && !fight.sudden_death);
    fight = match(3, "RRD");
    CHECK(fight.phase == VF3_NATIVE_MATCH_END && fight.player.rounds == 3 && fight.cpu.rounds == 1);
    fight = match(3, "DDD");
    CHECK(fight.phase == VF3_NATIVE_FIGHT && fight.sudden_death && fight.player.rounds == 2 &&
          fight.cpu.rounds == 2);
    fight = match(3, "DDDL");
    CHECK(fight.phase == VF3_NATIVE_MATCH_END && fight.player.rounds == 2 && fight.cpu.rounds == 3);
    fight = match(3, "DDDD");
    CHECK(fight.phase == VF3_NATIVE_MATCH_END && fight.player.rounds == 3 && fight.cpu.rounds == 2);
    return 0;
}

static int carried(const char *folder, const vf3_retail_file *program)
{
    const vf3_retail_files files = {*program, read_file(folder, "MOTHEAD.BIN"),
        read_file(folder, "MTAKIWOL.BIN"), read_file(folder, "ST0E.CLI"), 0x0e};
    const uint8_t kinds[2] = {0, 7}, costumes[2] = {0, 20};
    vf3_retail_fight *fight = vf3_retail_fight_create();
    CHECK(fight && vf3_retail_fight_load(fight, &files));
    static const struct {
        uint8_t recovery;
        vf3_retail_bout last;
        int health[2];
    } cases[] = {
        {0, {.number = 2, .winner = 0, .health = 50, .seconds = 12, .knockout = true}, {92, 200}},
        {0, {.number = 2, .winner = 1, .health = 50, .seconds = 12, .knockout = false}, {200, 82}},
        {0, {.number = 3, .winner = 1, .health = 190, .seconds = 12, .knockout = true}, {200, 200}},
        {1, {.number = 2, .winner = 0, .health = 50, .seconds = 12, .knockout = true}, {200, 200}},
        {2, {.number = 2, .winner = 0, .health = 50, .seconds = 12, .knockout = true}, {50, 200}},
        {2, {.number = 2, .winner = 2, .health = 0, .seconds = 12, .knockout = true}, {200, 200}},
        {0, {.number = 5, .winner = 2, .sudden_death = true}, {15, 15}},
        {2, {.number = 1, .winner = 0, .health = 50}, {200, 200}},
    };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        vf3_retail_fight_set(fight, &(vf3_retail_options){{200, 200}, 1, cases[i].recovery});
        vf3_retail_fight_after(fight, &cases[i].last, true);
        vf3_retail_fight_round(fight, kinds, costumes, 1800);
        for (unsigned side = 0; side < 2; ++side) {
            vf3_retail_view view;
            vf3_retail_fight_view(fight, side, &view);
            if (view.health != cases[i].health[side]) {
                printf("team_test: case %zu side %u starts with %d, not %d\n", i, side, view.health,
                       cases[i].health[side]);
                return 1;
            }
        }
    }
    vf3_retail_fight_destroy(fight);
    return 0;
}

int main(int argc, char **argv)
{
    const char *folder = argc > 1 ? argv[1] : "extract/gamedata";
    const vf3_retail_file program = read_file(folder, "1ST_READ.BIN");
    CHECK(program.size);
    if (rules(&program) || draws() || carried(folder, &program)) return 1;
    puts("team_test: pass");
    return 0;
}
