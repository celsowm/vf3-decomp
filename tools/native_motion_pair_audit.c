/* Exercise the SDL asset loader and the native MT parser against the VFA. */
#include "native_port_assets.h"
#include "mt.h"

#include <SDL3/SDL.h>
#include <stdio.h>
#include <string.h>

static bool check_pair(const vf3_asset_pack *pack, const char *first, const char *second)
{
    loaded_asset assets[2] = {{0}};
    char names[2][VF3_PORT_MOTION_PAIR_NAME_SIZE];
    MtFile motions;
    bool valid = false;
    if (!vf3_port_motion_pair_load(pack, first, second, names[0], &assets[0]) ||
        !vf3_port_motion_pair_load(pack, second, first, names[1], &assets[1])) {
        fprintf(stderr, "%s / %s: %s\n", first, second, SDL_GetError());
    } else if (strcmp(names[0], names[1]) != 0 || assets[0].size != assets[1].size ||
               memcmp(assets[0].data, assets[1].data, assets[0].size) != 0) {
        fprintf(stderr, "%s / %s: swapping the fighters changed the package\n", first, second);
    } else if (assets[0].size > UINT32_MAX ||
               mt_parse(assets[0].data, (uint32_t)assets[0].size, &motions) != 0) {
        fprintf(stderr, "%s: invalid motion table\n", names[0]);
    } else {
        valid = true;
    }
    vf3_port_assets_release(assets, SDL_arraysize(assets));
    return valid;
}

static bool check_pair_errors(void)
{
    vf3_asset_entry entries[2] = {
        {.name = "MTAAABBB.BIN", .size = 1},
        {.name = "MTBBBAAA.BIN", .size = 1}
    };
    vf3_asset_pack pack = {.count = 2, .entries = entries};
    char name[VF3_PORT_MOTION_PAIR_NAME_SIZE];
    loaded_asset asset = {0};
    if (vf3_port_motion_pair_load(&pack, "AAA", "BBB", name, &asset) ||
        strstr(SDL_GetError(), "ambiguous motion package") == NULL || asset.data) {
        fputs("duplicate pair filenames were not rejected\n", stderr);
        return false;
    }
    if (vf3_port_motion_pair_load(&pack, "CCC", "DDD", name, &asset) ||
        strstr(SDL_GetError(), "missing motion package") == NULL || asset.data) {
        fputs("absent pair did not report a missing package\n", stderr);
        return false;
    }
    return true;
}

int main(int argc, char **argv)
{
    static const char *const codes[] = {
        "AIK", "AKI", "DUR", "JAC", "JEF", "KAG", "LAU",
        "PAI", "RIK", "SAR", "SUI", "TOU", "WOL"
    };
    vf3_asset_pack pack;
    if (argc != 2) {
        fputs("usage: vf3motionpairaudit <asset archive>\n", stderr);
        return 2;
    }
    if (vf3_asset_pack_open(&pack, argv[1]) != 0) {
        fprintf(stderr, "cannot open archive %s\n", argv[1]);
        return 1;
    }
    unsigned total = 0, passed = 0;
    for (size_t i = 0; i < SDL_arraysize(codes); ++i) {
        for (size_t j = i; j < SDL_arraysize(codes); ++j) {
            ++total;
            passed += check_pair(&pack, codes[i], codes[j]);
        }
    }
    vf3_asset_pack_close(&pack);
    printf("%u/%u motion packages resolved and parsed in both actor orders\n", passed, total);
    return check_pair_errors() && passed == total ? 0 : 1;
}
