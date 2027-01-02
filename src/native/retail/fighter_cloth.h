/* The loose panels of a costume: skirts, tails of jackets, wide sleeves.
 *
 * It works in the same memory as the fight (retail_ram.h).  A panel is a sheet
 * of points, columns by rows, whose top is sewn to a joint.  Each point hangs
 * from the one above it, falls, and is kept out of two capsules in the legs. */
#ifndef VF3_NATIVE_FIGHTER_CLOTH_H
#define VF3_NATIVE_FIGHTER_CLOTH_H

#include "retail_ram.h"

#include <stdbool.h>
#include <stddef.h>

enum { CLOTH_PANELS = 4, CLOTH_VERTEX_SIZE = 24, CLOTH_VERTICES = 250 /* of one fighter */ };

/* Sews the panels of this fighter's costume on.  `model` is its ROB_xxx.POL,
 * where the sheets are at rest.  False when that file is not good. */
bool cloth_begin(vf3_retail *g, uint32_t f, const uint8_t *model, size_t size); /* 0x0C06EF3C */
/* One 1/60 second, after the joints are placed. */
void cloth_step(vf3_retail *g, uint32_t f);                                     /* 0x0C06F3BA */

typedef struct {
    uint32_t model;  /* the program's number for it */
    uint32_t joint;  /* address of its matrix */
    uint32_t points; /* address of position and normal, 24 bytes each; the
                      * sheet's other face has the same with the normals turned */
    uint32_t count;
} cloth_panel;
/* False after the last panel. */
bool cloth_get(const vf3_retail *g, uint32_t f, unsigned index, cloth_panel *panel);

#endif
