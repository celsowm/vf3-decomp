#ifndef VF3_NATIVE_RING_PROBE_H
#define VF3_NATIVE_RING_PROBE_H
#include "motion_aim.h"

/* Native port of the per-frame ring summary at 0x8C0CA6C6 (generated body:
 * eighth_adapters).  Requires FPSCR.PR = SZ = 0; the double-width stack
 * stores of the generated body are not modelled. */
void vf3_native_ring_probe(vf3_native_aim *a);

#endif
