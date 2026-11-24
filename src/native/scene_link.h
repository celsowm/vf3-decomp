/* scene_link.h - native port of 0x8C0B1A46.  See scene_link.c and
 * docs/re/native_scene_link.md. */
#ifndef VF3_NATIVE_SCENE_LINK_H
#define VF3_NATIVE_SCENE_LINK_H

#include "aim_math.h"

/* All five calls are explicit callbacks.  The last one (the pass close) is
 * called with a->pr = the continuation the guest pops on return. */
typedef int (*vf3_native_scene_link_cb)(vf3_native_aim *);

int vf3_native_scene_link(vf3_native_aim *a,
                          vf3_native_scene_link_cb setup,
                          vf3_native_scene_link_cb pass,
                          vf3_native_scene_link_cb field,
                          vf3_native_scene_link_cb node_pass,
                          vf3_native_scene_link_cb close);

#endif
