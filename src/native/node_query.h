/* node_query.h - native port of 0x8C053CA4.  See node_query.c and
 * docs/re/native_node_query.md. */
#ifndef VF3_NATIVE_NODE_QUERY_H
#define VF3_NATIVE_NODE_QUERY_H

#include "aim_math.h"

/* Each handler is called with the node and a->pr set to the guest's
 * continuation.  The first returns a pointer to a status byte, the second a
 * pointer to a flags word.  Return 0 to leave the dynamic edge unresolved. */
typedef int (*vf3_native_node_handler)(vf3_native_aim *, uint32_t);

int vf3_native_node_query(vf3_native_aim *a,
                          vf3_native_node_handler status_handler,
                          vf3_native_node_handler flags_handler);

#endif
