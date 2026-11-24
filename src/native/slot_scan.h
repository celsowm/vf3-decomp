/* slot_scan.h - native port of 0x8C0CC4DC.  See slot_scan.c and
 * docs/re/native_slot_scan.md. */
#ifndef VF3_NATIVE_SLOT_SCAN_H
#define VF3_NATIVE_SLOT_SCAN_H

#include "aim_math.h"

/* Two setup calls, two per-slot handlers and the closing tail transfer are
 * explicit callbacks.  The slot handler gets the slot pointer in r4; the
 * argument handler gets the signed halfword at slot+28. */
typedef int (*vf3_native_slot_scan_cb)(vf3_native_aim *);

int vf3_native_slot_scan(vf3_native_aim *a,
                         vf3_native_slot_scan_cb setup1,
                         vf3_native_slot_scan_cb setup2,
                         vf3_native_slot_scan_cb slot_handler,
                         vf3_native_slot_scan_cb arg_handler,
                         vf3_native_slot_scan_cb tail);

#endif
