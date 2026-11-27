/* record_select.h - native port of the record-select wrapper (0x8C08B5AC).
 *
 * See record_select.c and docs/re/native_record_select.md. */
#ifndef VF3_NATIVE_RECORD_SELECT_H
#define VF3_NATIVE_RECORD_SELECT_H
#include "motion_aim.h"

/* Run 0x8C08B5AC.  In: r4 = owner record.  The checker 0x8C08B40C is inlined;
 * the string scan 0x8C08B4DE and the action 0x8C08B430 (matrix + function
 * pointer) are not modelled - the fixture keeps the checker returning 1 or the
 * record's byte at +16 equal to 0xFF, so neither is reached. */
int vf3_native_record_select(vf3_native_aim *a);

#endif