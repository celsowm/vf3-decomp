/* uncached_call.h - native port of 0x8C011984, the uncached-mirror call.
 *
 * See uncached_call.c and docs/re/native_uncached_call.md. */
#ifndef VF3_NATIVE_UNCACHED_CALL_H
#define VF3_NATIVE_UNCACHED_CALL_H

#include "aim_math.h"

/* The dynamic target is explicit: the caller must supply a handler that
 * represents the callee.  It is called with a->pr set to the guest's
 * continuation and must leave the answer in a->r[0].  Return 0 to signal an
 * unresolved target (the native side never invents a callee). */
typedef int (*vf3_native_uncached_handler)(vf3_native_aim *, uint32_t);

int vf3_native_uncached_call(vf3_native_aim *a,
                             vf3_native_uncached_handler handler);

/* The mirror the run came through, set by the caller like the generated
 * module's vf3_matrix_call_alias / _pc words. */
extern uint32_t vf3_native_call_alias;
extern uint32_t vf3_native_call_alias_pc;

#endif
