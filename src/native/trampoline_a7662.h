/* trampoline_a7662.h - native port of 0x8C0A7662.  See trampoline_a7662.c
 * and docs/re/native_trampoline_a7662.md. */
#ifndef VF3_NATIVE_TRAMPOLINE_A7662_H
#define VF3_NATIVE_TRAMPOLINE_A7662_H

#include "aim_math.h"

/* Six explicit callbacks: two setup calls, an optional node call, an optional
 * kind call, an optional masked call and the closing tail transfer. */
typedef int (*vf3_native_trampoline_cb6)(vf3_native_aim *);

int vf3_native_trampoline_a7662(vf3_native_aim *a,
                                vf3_native_trampoline_cb6 setup1,
                                vf3_native_trampoline_cb6 setup2,
                                vf3_native_trampoline_cb6 node_call,
                                vf3_native_trampoline_cb6 kind_call,
                                vf3_native_trampoline_cb6 masked_call,
                                vf3_native_trampoline_cb6 tail);

#endif
