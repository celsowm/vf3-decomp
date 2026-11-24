/* gate_dispatch.h - native port of 0x8C08B5DA.  See gate_dispatch.c and
 * docs/re/native_gate_dispatch.md. */
#ifndef VF3_NATIVE_GATE_DISPATCH_H
#define VF3_NATIVE_GATE_DISPATCH_H

#include "aim_math.h"

/* Two checks and the final tail transfer are explicit callbacks.  The checks
 * answer in r0; the tail transfer is called with a->pr = the caller's pr and
 * returns straight to it. */
typedef int (*vf3_native_gate_check)(vf3_native_aim *);
typedef int (*vf3_native_gate_tail)(vf3_native_aim *, uint32_t /*record*/);

int vf3_native_gate_dispatch(vf3_native_aim *a,
                             vf3_native_gate_check first,
                             vf3_native_gate_check second,
                             vf3_native_gate_tail tail);

#endif
