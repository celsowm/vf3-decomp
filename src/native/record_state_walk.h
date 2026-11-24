/* record_state_walk.h - native port of 0x8C03550C.  See record_state_walk.c
 * and docs/re/native_record_state_walk.md. */
#ifndef VF3_NATIVE_RECORD_STATE_WALK_H
#define VF3_NATIVE_RECORD_STATE_WALK_H

#include "aim_math.h"

/* The node callback (only for kinds other than 2) and the state getter are
 * explicit callbacks.  The getter answers the state in r0. */
typedef int (*vf3_native_walk_cb)(vf3_native_aim *);

int vf3_native_record_state_walk(vf3_native_aim *a,
                                 vf3_native_walk_cb node_cb,
                                 vf3_native_walk_cb getter);

#endif
