/* Team Battle: the choice of a team (0x0C0C3210), the computer's teams
 * (0x0C0C7558, 0x0C0980C0) and who fights whom (0x0C09845C). */
#ifndef VF3_NATIVE_TEAM_H
#define VF3_NATIVE_TEAM_H

#include "arcade.h"

enum { VF3_TEAM_MOST = 5, VF3_TEAM_OTHER_SUIT = 13, VF3_TEAM_ORDER_FIELDS = 63 };

/* The player's team.  A fighter may be taken more than once. */
typedef struct {
    uint8_t size, count;
    uint8_t costume[VF3_TEAM_MOST]; /* 0 to 12, and the same again for the other suit */
    uint32_t other_suits;           /* the kinds that wear it, by bit */
    uint8_t wait;                   /* fields left to change the order */
} vf3_team_choice;

void vf3_team_open(vf3_team_choice *choice, unsigned size);
/* `start`: chosen with START, which asks for the other suit.  True when the
 * team is complete. */
bool vf3_team_pick(vf3_team_choice *choice, uint8_t kind, bool start);
/* One field of a complete team; `turn` sends the first fighter to the end.
 * True when the time for that is over. */
bool vf3_team_order(vf3_team_choice *choice, bool turn);

typedef struct {
    uint8_t size;
    uint8_t costume[2][VF3_TEAM_MOST];
    uint8_t ladder[VF3_TEAM_MOST][VF3_ARCADE_FIGHTS]; /* a ladder for each place */
} vf3_team;

void vf3_team_begin(vf3_team *team, const vf3_team_choice *choice, uint32_t *seed);
/* The computer's team for the ladder's fight, from 1. */
void vf3_team_meet(vf3_team *team, unsigned fight);
/* The fighter of `side` after it has lost `lost` bouts. */
uint8_t vf3_team_member(const vf3_team *team, unsigned side, unsigned lost);
/* The stage of a fight; `image` is 1ST_READ.BIN.  As vf3_arcade_dural_stage,
 * 16 + n is stage n and 0 stands for a table that is not there. */
uint8_t vf3_team_stage(const vf3_team *team, unsigned fight, const uint8_t *image, size_t size,
                       uint32_t *seed);

#endif
