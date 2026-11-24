/* record_lookup.h - native port of 0x8C037788.  See record_lookup.c and
 * docs/re/native_record_lookup.md. */
#ifndef VF3_NATIVE_RECORD_LOOKUP_H
#define VF3_NATIVE_RECORD_LOOKUP_H

#include "aim_math.h"

/* The record predicate (0x8C03772A) gets r4 = the index and answers in r0.
 * The table's getter gets r4..r7 plus the frame and answers in r0.  Both are
 * explicit callbacks; a->pr carries the guest's continuation on entry. */
typedef int (*vf3_native_record_predicate)(vf3_native_aim *);
typedef int (*vf3_native_record_getter)(vf3_native_aim *);

int vf3_native_record_lookup(vf3_native_aim *a,
                             vf3_native_record_predicate predicate,
                             vf3_native_record_getter getter);

#endif
