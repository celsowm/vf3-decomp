/* The hat or mask that a heavy blow knocks off: it flies, bounces, lies down,
 * and then the feet push it around.
 *
 * It works in the same memory as the fight (retail_ram.h). */
#ifndef VF3_NATIVE_FIGHTER_HAT_H
#define VF3_NATIVE_FIGHTER_HAT_H

#include "fighter_hair.h"

/* Both hats are on again. */
void hats_begin(vf3_retail *g); /* 0x0C08640C */
/* One 1/60 second, after the blows are dealt. */
void hats_step(vf3_retail *g);  /* 0x0C08648C */
/* The hat that is off, and its shadow, in the world.  Nothing while it is on. */
void hat_draw(vf3_retail *g, uint32_t f, hair_piece piece, void *user);        /* 0x0C0869BC */
void hat_shadow_draw(vf3_retail *g, uint32_t f, hair_piece piece, void *user);

#endif
