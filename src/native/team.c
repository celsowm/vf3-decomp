#include "team.h"

#include <string.h>

void vf3_team_open(vf3_team_choice *choice, unsigned size)
{
    *choice = (vf3_team_choice){.size = (uint8_t)(size < 1u ? 1u : size > VF3_TEAM_MOST ? VF3_TEAM_MOST : size),
                                .wait = VF3_TEAM_ORDER_FIELDS};
}

bool vf3_team_pick(vf3_team_choice *choice, uint8_t kind, bool start)
{
    const uint32_t bit = UINT32_C(1) << kind;
    if (choice->count >= choice->size) return true;
    /* A kind keeps the suit it was first taken in. */
    bool taken = false;
    for (unsigned i = 0; i < choice->count; ++i) taken |= choice->costume[i] == kind;
    if (start && !taken) choice->other_suits |= bit;
    choice->costume[choice->count++] =
        (uint8_t)(kind + (choice->other_suits & bit ? VF3_TEAM_OTHER_SUIT : 0));
    return choice->count == choice->size;
}

bool vf3_team_order(vf3_team_choice *choice, bool turn)
{
    if (turn) {
        const uint8_t first = choice->costume[0];
        memmove(choice->costume, choice->costume + 1, choice->size - 1u);
        choice->costume[choice->size - 1u] = first;
    }
    if (choice->wait) --choice->wait;
    return !choice->wait;
}

void vf3_team_begin(vf3_team *team, const vf3_team_choice *choice, uint32_t *seed)
{
    *team = (vf3_team){.size = choice->size};
    memcpy(team->costume[0], choice->costume, sizeof choice->costume);
    for (unsigned place = 0; place < team->size; ++place)
        vf3_arcade_ladder(seed, team->ladder[place]);
}

void vf3_team_meet(vf3_team *team, unsigned fight)
{
    for (unsigned place = 0; place < team->size; ++place) {
        const uint8_t kind = team->ladder[place][fight - 1u];
        uint8_t costume = (uint8_t)(kind + VF3_TEAM_OTHER_SUIT);
        for (unsigned i = 0; i < team->size; ++i)
            if (team->costume[0][i] == costume) {
                costume = kind;
                break;
            }
        team->costume[1][place] = costume;
    }
}

uint8_t vf3_team_member(const vf3_team *team, unsigned side, unsigned lost)
{
    return team->costume[side][lost < team->size ? lost : team->size - 1u];
}

uint8_t vf3_team_stage(const vf3_team *team, unsigned fight, const uint8_t *image, size_t size,
                       uint32_t *seed)
{
    enum { STAGES = 0x100B64, REACH = 0x100B6E, COSTUMES = 26 };
    const uint8_t first = team->ladder[0][fight - 1u];
    if (first != VF3_ARCADE_DURAL) return vf3_arcade_stage(first);
    if (!image || size < REACH + COSTUMES) return 0;
    /* Who is in the team limits which of the ten stages can come. */
    uint32_t reach = 10;
    for (unsigned i = 0; i < team->size; ++i) {
        const uint8_t own = image[REACH + team->costume[0][i]];
        if (own && own < reach) reach = own;
    }
    return image[STAGES + vf3_arcade_draw(seed) % reach];
}
