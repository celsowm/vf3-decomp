/* scene_slot.h - native port of 0x8C0A7750.  See scene_slot.c and
 * docs/re/native_scene_slot.md. */
#ifndef VF3_NATIVE_SCENE_SLOT_H
#define VF3_NATIVE_SCENE_SLOT_H

#include "aim_math.h"

/* The two setup calls, the slot hook and the closing tail transfer are
 * explicit callbacks.  The first three continuations carry the run's mirror. */
typedef int (*vf3_native_scene_slot_cb)(vf3_native_aim *);

int vf3_native_scene_slot(vf3_native_aim *a,
                          vf3_native_scene_slot_cb setup,
                          vf3_native_scene_slot_cb second,
                          vf3_native_scene_slot_cb hook,
                          vf3_native_scene_slot_cb tail);

#endif
