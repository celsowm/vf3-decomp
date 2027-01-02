/* Where the pieces that hang from a fighter are in the disc's files.  The
 * program names a piece by a number that holds for all fighters; ROB_xxx.POL
 * and MKAO_xxx.POL know it as a slot. */
#ifndef VF3_NATIVE_FIGHTER_PIECES_H
#define VF3_NATIVE_FIGHTER_PIECES_H

#include <stdbool.h>
#include <stdint.h>

enum { VF3_COSTUME_COUNT = 26 };

typedef struct {
    bool head;    /* in MKAO_xxx.POL; otherwise in ROB_xxx.POL */
    uint8_t slot;
} vf3_fighter_piece;

/* Whether it is the shadow of a hat on the ground: a flat disc, not to be lit. */
bool vf3_fighter_piece_is_shadow(uint32_t model);
/* False when this costume has no such piece. */
bool vf3_fighter_piece_find(unsigned costume, uint32_t model, vf3_fighter_piece *piece);

/* The loose panels of a costume (fighter_cloth.h) in the program's order, and
 * the joint that each is sewn to.  False after the last. */
bool vf3_fighter_cloth_find(unsigned costume, unsigned index, uint32_t *model, unsigned *joint);

#endif
