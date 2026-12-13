#ifndef VF3_NATIVE_PORT_ASSETS_H
#define VF3_NATIVE_PORT_ASSETS_H

#include "asset_pack.h"
#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint8_t *data;
    size_t size;
} loaded_asset;

void vf3_port_assets_release(loaded_asset *assets, size_t count);
int vf3_port_asset_load(const vf3_asset_pack *pack, const char *name, loaded_asset *asset);

#endif
