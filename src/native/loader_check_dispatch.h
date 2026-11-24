/* loader_check_dispatch.h - native port of 0x8C034A20.  See loader_check_dispatch.c
 * and docs/re/native_loader_check_dispatch.md. */
#ifndef VF3_NATIVE_LOADER_CHECK_DISPATCH_H
#define VF3_NATIVE_LOADER_CHECK_DISPATCH_H

#include "aim_math.h"

/* The dispatch tail (0x8C035238) is an explicit callback. */
typedef int (*vf3_native_loader_dispatch_cb)(vf3_native_aim *);

int vf3_native_loader_check_dispatch(vf3_native_aim *a,
                                     vf3_native_loader_dispatch_cb dispatch);

#endif
