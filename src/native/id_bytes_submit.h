/* id_bytes_submit.h - native port of 0x8C0A045C.  See id_bytes_submit.c and
 * docs/re/native_id_bytes_submit.md. */
#ifndef VF3_NATIVE_ID_BYTES_SUBMIT_H
#define VF3_NATIVE_ID_BYTES_SUBMIT_H

#include "aim_math.h"

/* The word stamper and the three byte stampers answer in r0; the final
 * transfer is a tail call with a->pr = the caller's pr. */
typedef int (*vf3_native_id_word)(vf3_native_aim *);
typedef int (*vf3_native_id_byte)(vf3_native_aim *, uint32_t /*key*/);
typedef int (*vf3_native_id_tail)(vf3_native_aim *);

int vf3_native_id_bytes_submit(vf3_native_aim *a,
                               vf3_native_id_word word,
                               vf3_native_id_byte byte,
                               vf3_native_id_tail tail);

#endif
