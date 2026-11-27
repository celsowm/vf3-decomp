#ifndef VF3_NATIVE_WALL_BAND_H
#define VF3_NATIVE_WALL_BAND_H
#include "motion_aim.h"

/* Native port of the wall-band probe leaf at 0x8C0BF4B2 (generated body:
 * fight_adapters_2.c).  Call-free, no stack frame.
 *
 * In: r4 = the output float pointer.  It reads the global block pointer from
 * the pool (0x0C0BF550 -> 0x0C29B864) and the band table from 0x0C0BF554
 * (-> 0x0C10FCD4), takes the low nibble of the byte at block+0x1C as a table
 * index (entry stride 4), loads fr3 = table[index], stores it to *r4, and
 * leaves fr0 = fr4 - fr3.  The pool and the table live in the 1ST_READ image,
 * so a replay loads it.  FR width is four (FPSCR.SZ = 0). */
void vf3_native_wall_band(vf3_native_aim *a);

#endif