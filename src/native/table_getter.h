/* table_getter.h - native ports of 0x8C044068 / 0x8C04409C / 0x8C0440C8.
 *
 * See table_getter.c and docs/re/native_table_getter.md. */
#ifndef VF3_NATIVE_TABLE_GETTER_H
#define VF3_NATIVE_TABLE_GETTER_H

#include "aim_math.h"

/* Both callbacks are called with a->pr set to the guest's continuation and
 * must leave their answer in a->r[0].  Returning 0 leaves the dynamic edge
 * unresolved. */
typedef int (*vf3_native_getter_handler)(vf3_native_aim *);
typedef int (*vf3_native_getter_fallback)(vf3_native_aim *);

int vf3_native_table_getter(vf3_native_aim *a,
                            vf3_native_getter_handler handler,
                            vf3_native_getter_fallback fallback);
int vf3_native_table_getter_1(vf3_native_aim *a,
                              vf3_native_getter_handler handler,
                              vf3_native_getter_fallback fallback);
int vf3_native_table_getter_0(vf3_native_aim *a,
                              vf3_native_getter_handler handler,
                              vf3_native_getter_fallback fallback);

#endif
