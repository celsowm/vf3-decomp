/* poly_clip_walk.h - native port of the polygon clip walk (0x8C0488E0).
 *
 * See poly_clip_walk.c and docs/re/native_poly_clip_walk.md. */
#ifndef VF3_NATIVE_POLY_CLIP_WALK_H
#define VF3_NATIVE_POLY_CLIP_WALK_H

#include "motion_aim.h"

/* Run 0x8C0488E0 on the `vf3_native_aim` context: r4 = the strip body.  The
 * helpers (vertex_light, the emit and ring routines, clip_edge) are guest
 * calls through a->call; a target the hook does not map fails closed (returns
 * 0).  Returns 1 when the walk returns, 0 when it stops early. */
int vf3_native_poly_clip_walk(vf3_native_aim *a);

#endif /* VF3_NATIVE_POLY_CLIP_WALK_H */
