/* gd_status_wrapper.h - native port of 0x8C0432DE.  See gd_status_wrapper.c
 * and docs/re/native_gd_status_wrapper.md. */
#ifndef VF3_NATIVE_GD_STATUS_WRAPPER_H
#define VF3_NATIVE_GD_STATUS_WRAPPER_H

#include "aim_math.h"

/* The BIOS GET_CMD_STAT call (0x8C0430A0) is an explicit callback.  It fills
 * the 16-byte quad at r5 and answers the status in r0. */
typedef int (*vf3_native_gd_status_cb)(vf3_native_aim *);

int vf3_native_gd_status_wrapper(vf3_native_aim *a,
                                 vf3_native_gd_status_cb bios);

#endif
