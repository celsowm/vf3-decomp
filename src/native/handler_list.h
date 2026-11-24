/* handler_list.h - native port of 0x8C0B1B2E.  See handler_list.c and
 * docs/re/native_handler_list.md. */
#ifndef VF3_NATIVE_HANDLER_LIST_H
#define VF3_NATIVE_HANDLER_LIST_H

#include "aim_math.h"

/* Each non-null handler is called with r4 = the saved argument; a->pr is the
 * guest's continuation. */
typedef int (*vf3_native_handler_list_cb)(vf3_native_aim *);

int vf3_native_handler_list(vf3_native_aim *a,
                            vf3_native_handler_list_cb handler);

#endif
