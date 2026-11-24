/* motion_state_exec.h - native port of 0x8C0357BC.  See motion_state_exec.c
 * and docs/re/native_motion_state_exec.md. */
#ifndef VF3_NATIVE_MOTION_STATE_EXEC_H
#define VF3_NATIVE_MOTION_STATE_EXEC_H

#include "aim_math.h"

/* The state record's selected handler is an explicit callback (r0 = answer). */
typedef int (*vf3_native_motion_handler)(vf3_native_aim *);

int vf3_native_motion_state_exec(vf3_native_aim *a,
                                 vf3_native_motion_handler handler);

#endif
