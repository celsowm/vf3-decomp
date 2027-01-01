/* Combos found by fighting with the game's rules (tools/vf3combos.c). */
#ifndef VF3_COMBOS_H
#define VF3_COMBOS_H

#include <stdint.h>

enum { VF3_COMBO_LINKS = 6 };

/* They all work on a middleweight who holds guard from the first blow on. */
enum {
    VF3_COMBO_ROLLS = 1,    /* tapping P+K+G gets out of it */
    VF3_COMBO_LIGHT = 2,    /* the same timing works on Pai, */
    VF3_COMBO_HEAVY = 4,    /* on Jeffry, */
    VF3_COMBO_HEAVIEST = 8, /* and on Taka-Arashi */
    VF3_COMBO_COUNTER = 16  /* the first blow has to catch an attack */
};

typedef struct {
    uint8_t fighter;  /* the game's number */
    uint8_t damage, hits, flags;
    uint16_t links[VF3_COMBO_LINKS]; /* motions of the move list; 0 ends them */
} vf3_combo;

/* One fighter's, the most damage first. */
const vf3_combo *vf3_combos(unsigned fighter, int *count);

#endif
