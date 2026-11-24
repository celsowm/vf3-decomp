/* slot_pass.h - native port of 0x8C0A756C.  See slot_pass.c and
 * docs/re/native_slot_pass.md. */
#ifndef VF3_NATIVE_SLOT_PASS_H
#define VF3_NATIVE_SLOT_PASS_H

#include "aim_math.h"

/* The pass setup, the scene setup, the optional record pass and the final
 * tail transfer are explicit callbacks.  The tail is called with a->pr set
 * to the caller's pr so it returns straight to this function's caller. */
typedef int (*vf3_native_slot_pass_cb)(vf3_native_aim *);

int vf3_native_slot_pass(vf3_native_aim *a,
                         vf3_native_slot_pass_cb setup,
                         vf3_native_slot_pass_cb scene,
                         vf3_native_slot_pass_cb record,
                         vf3_native_slot_pass_cb tail);

#endif
