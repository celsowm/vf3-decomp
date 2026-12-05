#ifndef VF3_NATIVE_TRIANGLE_CLIP_WALK_H
#define VF3_NATIVE_TRIANGLE_CLIP_WALK_H
#include "motion_aim.h"

/* 0x8C048D60; helper calls are supplied by the caller's guest-call hook. */
int vf3_native_triangle_clip_walk(vf3_native_aim *a);
#endif
