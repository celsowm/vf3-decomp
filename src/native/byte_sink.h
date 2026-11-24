/* byte_sink.h - native port of 0x8C04B952.  See byte_sink.c and
 * docs/re/native_byte_sink.md. */
#ifndef VF3_NATIVE_BYTE_SINK_H
#define VF3_NATIVE_BYTE_SINK_H

#include "aim_math.h"

/* Mode 1: the whole run goes through one block-copy callback (r4 = dest,
 * r5 = source, r6 = count).  Any other mode: one callback per byte (r4 = the
 * sign-extended byte, r5 = the context) which may answer -1 to stop early. */
typedef int (*vf3_native_byte_sink_block)(vf3_native_aim *, uint32_t /*dest*/,
                                          uint32_t /*src*/, uint32_t /*count*/);
typedef int (*vf3_native_byte_sink_byte)(vf3_native_aim *, int32_t /*byte*/,
                                         uint32_t /*ctx*/);

int vf3_native_byte_sink(vf3_native_aim *a,
                         vf3_native_byte_sink_block block,
                         vf3_native_byte_sink_byte sink);

#endif
