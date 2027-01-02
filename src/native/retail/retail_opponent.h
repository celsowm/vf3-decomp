/* The game's CPU player on the readable fight: it reads the two records and
 * answers with a pad byte, as the original does.  docs/re/cpu_ai_recon.md. */
#ifndef VF3_NATIVE_RETAIL_OPPONENT_H
#define VF3_NATIVE_RETAIL_OPPONENT_H

#include "cpu_ai.h"
#include "retail_fight.h"

typedef struct {
    vf3_cpu_brain brain;
    vf3_cpu_env env;
    unsigned side;
} vf3_retail_opponent;

/* setting is the difficulty option, 0 to 4, rank the fight of the ladder from
 * 1.  Call it for every round. */
void vf3_retail_opponent_start(vf3_retail_opponent *cpu, vf3_retail_fight *fight, unsigned side,
                               uint8_t setting, int8_t rank);
/* What the opponent does in training: a level, or with level 0 an attack and
 * how often.  `fresh` forgets the level it has found.  Call it before a start
 * and after a change; the level counts from the next start. */
typedef struct {
    uint8_t level, attack, frequency;
    bool fresh;
} vf3_retail_drill;
void vf3_retail_opponent_drill(vf3_retail_fight *fight, const vf3_retail_drill *drill);

uint8_t vf3_retail_opponent_pad(vf3_retail_opponent *cpu, vf3_retail_fight *fight);

#endif
