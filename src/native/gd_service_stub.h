/* gd_service_stub.h - native ports of 0x8C0430A0 / 0x8C0430B4, the loader's
 * REIOS-vector stubs.  See gd_service_stub.c and docs/re/native_gd_service_stub.md. */
#ifndef VF3_NATIVE_GD_SERVICE_STUB_H
#define VF3_NATIVE_GD_SERVICE_STUB_H

#include "aim_math.h"

/* The service boundary is explicit: the handler is called with the BIOS call
 * number in a->r[7] and must leave the service's answer in a->r[0].  A missing
 * handler fails closed instead of inventing drive state. */
typedef int (*vf3_native_gd_handler)(vf3_native_aim *, uint32_t /* call */,
                                     uint32_t /* vector */);

int vf3_native_gd_get_cmd_stat_stub(vf3_native_aim *a,
                                    vf3_native_gd_handler handler);
int vf3_native_gd_exec_server_stub(vf3_native_aim *a,
                                   vf3_native_gd_handler handler);

#endif
