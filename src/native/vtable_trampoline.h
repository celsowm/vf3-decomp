/* vtable_trampoline.h - native port of 0x8C035CBA.  See vtable_trampoline.c
 * and docs/re/native_vtable_trampoline.md. */
#ifndef VF3_NATIVE_VTABLE_TRAMPOLINE_H
#define VF3_NATIVE_VTABLE_TRAMPOLINE_H

#include "aim_math.h"

/* The vtable operation is a tail call with a->pr = the caller's pr. */
typedef int (*vf3_native_vtable_op)(vf3_native_aim *);

int vf3_native_vtable_trampoline(vf3_native_aim *a,
                                 vf3_native_vtable_op op);

#endif
