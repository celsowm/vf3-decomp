/* queue_flush.h - native port of 0x8C03FFD0.  See queue_flush.c and
 * docs/re/native_queue_flush.md. */
#ifndef VF3_NATIVE_QUEUE_FLUSH_H
#define VF3_NATIVE_QUEUE_FLUSH_H

#include "aim_math.h"

/* Six explicit callbacks: the entry's queue prime, three staging steps, the
 * job submit and the closing tail transfer. */
typedef int (*vf3_native_queue_flush_cb)(vf3_native_aim *);

int vf3_native_queue_flush(vf3_native_aim *a,
                           vf3_native_queue_flush_cb prime,
                           vf3_native_queue_flush_cb step1,
                           vf3_native_queue_flush_cb step2,
                           vf3_native_queue_flush_cb step3,
                           vf3_native_queue_flush_cb submit,
                           vf3_native_queue_flush_cb tail);

#endif
