/* fight_tick_driver.h - native port of 0x8C055BE0.  See fight_tick_driver.c
 * and docs/re/native_fight_tick_driver.md. */
#ifndef VF3_NATIVE_FIGHT_TICK_DRIVER_H
#define VF3_NATIVE_FIGHT_TICK_DRIVER_H

#include "aim_math.h"

/* Six explicit callbacks: matrix select, GBR prepare, the two-float step,
 * the GBR helper, matrix pop and the submit walk. */
typedef int (*vf3_native_tick_cb)(vf3_native_aim *);

int vf3_native_fight_tick_driver(vf3_native_aim *a,
                                 vf3_native_tick_cb select,
                                 vf3_native_tick_cb prepare,
                                 vf3_native_tick_cb float_step,
                                 vf3_native_tick_cb gbr_helper,
                                 vf3_native_tick_cb pop,
                                 vf3_native_tick_cb submit);

#endif
