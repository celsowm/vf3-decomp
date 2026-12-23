#ifndef VF3_NATIVE_PORT_ASSETS_H
#define VF3_NATIVE_PORT_ASSETS_H

#include "asset_pack.h"
#include "terrain_height.h"
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *data;
    size_t size;
} loaded_asset;

void vf3_port_assets_release(loaded_asset *assets, size_t count);
int vf3_port_asset_load(const vf3_asset_pack *pack, const char *name, loaded_asset *asset);
enum { VF3_PORT_MOTION_PAIR_NAME_SIZE = 13 };
/* Match either filename order. On success, the caller owns the asset bytes. */
bool vf3_port_motion_pair_load(const vf3_asset_pack *pack, const char *first,
    const char *second, char name[VF3_PORT_MOTION_PAIR_NAME_SIZE], loaded_asset *asset);
size_t vf3_port_load_platform_replay(const char *path, vf3_st0b_platform **out);

#endif
