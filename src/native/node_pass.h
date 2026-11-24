/* node_pass.h - native port of 0x8C0A76EC.  See node_pass.c and
 * docs/re/native_node_pass.md. */
#ifndef VF3_NATIVE_NODE_PASS_H
#define VF3_NATIVE_NODE_PASS_H

#include "aim_math.h"

/* All calls in this entry are explicit callbacks.  The first three prepare
 * the pass; the fourth/fifth handle a record by scale or kind; the last is
 * the closing tail transfer with a->pr = the caller's pr. */
typedef int (*vf3_native_node_pass_cb)(vf3_native_aim *);

int vf3_native_node_pass(vf3_native_aim *a,
                         vf3_native_node_pass_cb setup,
                         vf3_native_node_pass_cb scene,
                         vf3_native_node_pass_cb pass,
                         vf3_native_node_pass_cb scaled,
                         vf3_native_node_pass_cb kinded,
                         vf3_native_node_pass_cb tail);

#endif
