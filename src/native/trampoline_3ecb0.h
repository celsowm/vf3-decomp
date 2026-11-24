/* trampoline_3ecb0.h - native port of 0x8C03ECB0.  See trampoline_3ecb0.c
 * and docs/re/native_trampoline_3ecb0.md. */
#ifndef VF3_NATIVE_TRAMPOLINE_3ECB0_H
#define VF3_NATIVE_TRAMPOLINE_3ECB0_H

#include "aim_math.h"

/* Three explicit callbacks: the prime (pool-supplied, FR4/FR5 zeroed), the
 * fixed second call, and the final tail transfer (pool-supplied). */
typedef int (*vf3_native_trampoline_cb)(vf3_native_aim *);

int vf3_native_trampoline_3ecb0(vf3_native_aim *a,
                                vf3_native_trampoline_cb prime,
                                vf3_native_trampoline_cb second,
                                vf3_native_trampoline_cb tail);

#endif
