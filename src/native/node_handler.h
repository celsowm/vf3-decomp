/* node_handler.h - native port of 0x8C0AB870.  See node_handler.c and
 * docs/re/native_node_handler.md. */
#ifndef VF3_NATIVE_NODE_HANDLER_H
#define VF3_NATIVE_NODE_HANDLER_H

#include "aim_math.h"

/* The handler is called with its address and a->pr set to the guest's
 * continuation; r5 already points at the frame's arguments. */
typedef int (*vf3_native_node_handler_call)(vf3_native_aim *, uint32_t);

int vf3_native_node_handler(vf3_native_aim *a,
                            vf3_native_node_handler_call handler);

#endif
