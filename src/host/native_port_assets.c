#include "native_port_assets.h"
#include <SDL3/SDL.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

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

bool vf3_port_motion_pair_load(const vf3_asset_pack *pack, const char *first,
    const char *second, char name[VF3_PORT_MOTION_PAIR_NAME_SIZE], loaded_asset *asset)
{
    if (strlen(first) != 3 || strlen(second) != 3)
        return SDL_SetError("invalid motion package codes '%s' and '%s'", first, second);

    char reverse[VF3_PORT_MOTION_PAIR_NAME_SIZE];
    SDL_snprintf(name, VF3_PORT_MOTION_PAIR_NAME_SIZE, "MT%s%s.BIN", first, second);
    SDL_snprintf(reverse, sizeof reverse, "MT%s%s.BIN", second, first);
    const int direct = vf3_asset_pack_read(pack, name, NULL, 0, NULL);
    const bool different = SDL_strcasecmp(name, reverse) != 0;
    const int other = different ? vf3_asset_pack_read(pack, reverse, NULL, 0, NULL) : -1;
    if (direct == -3 || other == -3)
        return SDL_SetError("cannot look up motion package %s or %s", name, reverse);
    if (direct != -1 && other != -1)
        return SDL_SetError("ambiguous motion package: %s and %s", name, reverse);
    if (direct == -1 && other == -1)
        return SDL_SetError("missing motion package: %s or %s", name, reverse);
    if (direct == -1)
        memcpy(name, reverse, sizeof reverse);
    if (vf3_port_asset_load(pack, name, asset) != 0)
        return SDL_SetError("cannot read motion package %s", name);
    return true;
}

size_t vf3_port_load_platform_replay(const char *path, vf3_st0b_platform **out)
{
    enum { HEADER_BYTES = 8, RECORD_BYTES = 21 * 4 };
    size_t size;
    uint8_t *const file = SDL_LoadFile(path, &size);
    vf3_st0b_platform *platforms = NULL;
    size_t frames = 0;
    if (!file || size <= HEADER_BYTES || memcmp(file, "VFPR\x01\0\0\0", HEADER_BYTES) != 0 ||
        (size - HEADER_BYTES) % (RECORD_BYTES * VF3_ST0B_PLATFORM_COUNT) != 0)
        goto done;
    const size_t records = (size - HEADER_BYTES) / RECORD_BYTES;
    platforms = calloc(records, sizeof *platforms);
    if (!platforms)
        goto done;
    const uint8_t *cursor = file + HEADER_BYTES;
    for (size_t i = 0; i < records; ++i) {
        float values[21];
        for (size_t j = 0; j < SDL_arraysize(values); ++j, cursor += 4) {
            uint32_t bits;
            memcpy(&bits, cursor, sizeof bits);
            bits = SDL_Swap32LE(bits);
            memcpy(&values[j], &bits, sizeof bits);
            if (!isfinite(values[j]))
                goto done;
        }
        if (values[19] <= 0.0f || values[20] <= 0.0f)
            goto done;
        memcpy(platforms[i].matrix, values, sizeof platforms[i].matrix);
        memcpy(platforms[i].origin, values + 16, sizeof platforms[i].origin);
        memcpy(platforms[i].size_xz, values + 19, sizeof platforms[i].size_xz);
    }
    frames = records / VF3_ST0B_PLATFORM_COUNT;
    *out = platforms;
done:
    if (!frames)
        free(platforms);
    SDL_free(file);
    return frames;
}

