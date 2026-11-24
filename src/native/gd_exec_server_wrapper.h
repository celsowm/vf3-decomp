/* gd_exec_server_wrapper.h - native port of 0x8C0434C8.  See
 * gd_exec_server_wrapper.c and docs/re/native_gd_exec_server_wrapper.md. */
#ifndef VF3_NATIVE_GD_EXEC_SERVER_WRAPPER_H
#define VF3_NATIVE_GD_EXEC_SERVER_WRAPPER_H

#include "aim_math.h"

/* The exec-server BIOS stub is an explicit callback. */
typedef int (*vf3_native_gd_exec_cb)(vf3_native_aim *);

int vf3_native_gd_exec_server_wrapper(vf3_native_aim *a,
                                      vf3_native_gd_exec_cb exec);

#endif
