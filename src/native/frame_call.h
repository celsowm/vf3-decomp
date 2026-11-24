/* frame_call.h - native port of 0x8C0C1208.  See frame_call.c and
 * docs/re/native_frame_call.md. */
#ifndef VF3_NATIVE_FRAME_CALL_H
#define VF3_NATIVE_FRAME_CALL_H

#include "aim_math.h"

/* The first callback is the stack-argument call (0x8C043064); the second is
 * the text cursor (0x8C0C1754).  Both answer through r0. */
typedef int (*vf3_native_frame_call_cb)(vf3_native_aim *);

int vf3_native_frame_call(vf3_native_aim *a,
                          vf3_native_frame_call_cb stack_arg,
                          vf3_native_frame_call_cb cursor);

#endif
