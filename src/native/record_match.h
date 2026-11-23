/* record_match.h - native port of 0x8C03772A.  See record_match.c and
 * docs/re/native_record_match.md. */
#ifndef VF3_NATIVE_RECORD_MATCH_H
#define VF3_NATIVE_RECORD_MATCH_H

#include "aim_math.h"

typedef int (*vf3_native_record_first)(vf3_native_aim *);
typedef int (*vf3_native_record_second)(vf3_native_aim *, uint32_t);

int vf3_native_record_match(vf3_native_aim *a,
                            vf3_native_record_first first,
                            vf3_native_record_second second);

#endif
