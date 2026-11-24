/* task_sched.h - native port of 0x8C09616A.  See task_sched.c and
 * docs/re/native_task_sched.md. */
#ifndef VF3_NATIVE_TASK_SCHED_H
#define VF3_NATIVE_TASK_SCHED_H

#include "aim_math.h"

/* Each enabled task's handler is an explicit callback with r4 = the task. */
typedef int (*vf3_native_task_handler)(vf3_native_aim *);

int vf3_native_task_sched(vf3_native_aim *a, vf3_native_task_handler handler);

#endif
