/* terrain_quad_test.h - native port of 0x8C068FE4, the terrain-quad point test.
 *
 * See terrain_quad_test.c and docs/re/native_terrain_quad_test.md. */
#ifndef VF3_NATIVE_TERRAIN_QUAD_TEST_H
#define VF3_NATIVE_TERRAIN_QUAD_TEST_H

#include "aim_math.h"

/* Run 0x8C068FE4 on `a`.  r4 is the quad record; the result (0, 1, 2 or 4)
 * is left in r0.  The five winding calls are made directly to the native
 * 0x8C068F92 leaf, in the guest's order and with the guest's FR setup.  The
 * caller's frame, saved registers, saved FR14/FR15 and pr are reproduced at
 * the guest's addresses. */
void vf3_native_terrain_quad_test(vf3_native_aim *a);

#endif
