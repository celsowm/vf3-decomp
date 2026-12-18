#ifndef VF3_NATIVE_TERRAIN_HEIGHT_H
#define VF3_NATIVE_TERRAIN_HEIGHT_H
#include <stddef.h>
#include <stdint.h>
#include "motion_aim.h"
/* Native terrain height lookup, 0x8c068e0e. */
void vf3_native_terrain_height(vf3_native_aim *a);

enum { VF3_ST0B_PLATFORM_COUNT = 8 };

typedef struct {
    float matrix[16];
    float origin[3];
    float size_xz[2];
} vf3_st0b_platform;

/* The ST0B CLI grid and the eight regions from the current platform tick. */
float vf3_st0b_terrain_height(const uint8_t *grid,
    const vf3_st0b_platform platforms[VF3_ST0B_PLATFORM_COUNT], float x, float z);

/* Standalone preview compliance state. Positions are grounded world X/Z anchors. */
void vf3_platform_response_preview(vf3_st0b_platform output[VF3_ST0B_PLATFORM_COUNT],
    const vf3_st0b_platform base[VF3_ST0B_PLATFORM_COUNT], float offsets[VF3_ST0B_PLATFORM_COUNT],
    const float anchors[][2], size_t anchor_count);
#endif
