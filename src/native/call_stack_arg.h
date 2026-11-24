/* call_stack_arg.h - native port of 0x8C043064.  See call_stack_arg.c and
 * docs/re/native_call_stack_arg.md. */
#ifndef VF3_NATIVE_CALL_STACK_ARG_H
#define VF3_NATIVE_CALL_STACK_ARG_H

#include "aim_math.h"

/* The fifth-argument call (printf_core) is an explicit callback.  The
 * callback sees r4=1, r5=0, r6=a, r7=b and the fifth word c at sp-20. */
typedef int (*vf3_native_call_stack_arg_cb)(vf3_native_aim *);

int vf3_native_call_stack_arg(vf3_native_aim *a,
                              vf3_native_call_stack_arg_cb callee);

#endif
