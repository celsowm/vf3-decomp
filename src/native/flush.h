/* flush.h - native port of the stream flush (0x8C04B9AC).
 *
 * See flush.c and docs/re/native_flush.md. */
#ifndef VF3_NATIVE_FLUSH_H
#define VF3_NATIVE_FLUSH_H
#include "aim_math.h"

/* Run 0x8C04B9AC.  r4 -> the output state { dest, stream, count @8, limit @12 }.
 * When the state's first word is 1, a 0 byte is written at the stream pointer
 * (state+4).  r0 is left as the state's first word; r2/r3 are clobbered. */
void vf3_native_flush(vf3_native_aim *a);

#endif