#include "native_port_assets.h"
#include <stdlib.h>

void vf3_port_assets_release(loaded_asset *assets, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        free(assets[i].data);
        assets[i].data = NULL;
        assets[i].size = 0;
    }
}

int vf3_port_asset_load(const vf3_asset_pack *pack, const char *name, loaded_asset *asset)
{
    size_t size;
    const int query = vf3_asset_pack_read(pack, name, NULL, 0, &size);
    if (query == -1)
        return -1;
    if (query != -2 || !size)
        return -2;
    uint8_t *bytes = malloc(size);
    if (!bytes || vf3_asset_pack_read(pack, name, bytes, size, NULL) != 0) {
        free(bytes);
        return -2;
    }
    *asset = (loaded_asset){bytes, size};
    return 0;
}

