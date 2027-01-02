/* What hangs from a fighter and swings: hair, braids, sashes, headband ends,
 * beards, and the pieces that only sit there, such as hats and masks.
 *
 * It works in the same memory as the fight (retail_ram.h).  A strand is a root
 * tied to a joint and a row of links behind it; each link keeps its length,
 * falls, is carried by the wind and is pushed out of the head and the body. */
#ifndef VF3_NATIVE_FIGHTER_HAIR_H
#define VF3_NATIVE_FIGHTER_HAIR_H

#include "retail_ram.h"

/* Hangs the strands of this fighter's costume.  In a portrait only what is tied
 * to the head shows, and the air moves as in the selection screen. */
void hair_begin(vf3_retail *g, uint32_t f, int portrait); /* 0x0C093B54, 0x0C0944F2 */
/* One 1/60 second for both fighters, after their joints are placed. */
void hair_step(vf3_retail *g);                            /* 0x0C092268 */

/* Gives each piece by the program's model number and its matrix in the world. */
typedef void (*hair_piece)(void *user, uint32_t model, const float matrix[16]);
void hair_draw(vf3_retail *g, uint32_t f, hair_piece piece, void *user); /* 0x0C0940C8 */
void accessories_draw(vf3_retail *g, uint32_t f, hair_piece piece, void *user); /* 0x0C0B1B7C */

#endif
