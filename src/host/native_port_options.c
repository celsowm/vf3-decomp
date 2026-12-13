/* Command line and asset path selection for the native port. */
#include "native_port_options.h"
#include <SDL3/SDL.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static char g_asset_path[600];
const char *vf3_port_default_asset_path(void)
{
    const char *base = SDL_GetBasePath();
    if (base && *base) {
        const int written = snprintf(g_asset_path, sizeof g_asset_path,
                                     "%svf3_assets.vfa", base);
        if (written > 0 && (size_t)written < sizeof g_asset_path) {
            FILE *f = fopen(g_asset_path, "rb");
            if (f) { fclose(f); return g_asset_path; }
        }
    }
    FILE *f = fopen("vf3_assets.vfa", "rb");
    if (f) { fclose(f); return "vf3_assets.vfa"; }
    return "build/vf3_assets.vfa";
}

static int parse_stage(const char *name, uint8_t *stage)
{
    /* Stages with a standalone floor and a supported CLI height query. */
    static const uint8_t stages[] = {1, 2, 4, 5, 6, 7, 8, 9, 12, 13, 14, 15};
    char candidate[5];
    for (size_t i = 0; i < SDL_arraysize(stages); ++i) {
        snprintf(candidate, sizeof candidate, "ST%02X", (unsigned)stages[i]);
        if (SDL_strcasecmp(candidate, name) == 0) {
            *stage = stages[i];
            return 1;
        }
    }
    return 0;
}

int vf3_port_parse_options(int argc, char **argv, const char **assets,
                         const char **capture, const char **camera_trace,
                         const char **physics_trace, const char **physics_input,
                         uint64_t *frames, uint64_t *title_field, uint8_t *stage, bool *title)
{
    for (int i = 1; i < argc; ++i) {
        const bool seek = !strcmp(argv[i], "--title-field");
        if ((seek || !strcmp(argv[i], "--frames")) && i + 1 < argc) {
            const char *value = argv[++i];
            char *end;
            errno = 0;
            const uint64_t number = strtoull(value, &end, 10);
            if (*value < '0' || *value > '9' || *end || errno || number == UINT64_MAX ||
                (!seek && !number))
                return 0;
            if (seek)
                *title_field = number;
            else
                *frames = number;
        } else if (!strcmp(argv[i], "--capture") && i + 1 < argc) {
            *capture = argv[++i];
        } else if (!strcmp(argv[i], "--camera-trace") && i + 1 < argc) {
            *camera_trace = argv[++i];
        } else if (!strcmp(argv[i], "--physics-trace") && i + 1 < argc) {
            *physics_trace = argv[++i];
        } else if (!strcmp(argv[i], "--physics-input") && i + 1 < argc) {
            *physics_input = argv[++i];
        } else if (!strcmp(argv[i], "--stage") && i + 1 < argc) {
            if (!parse_stage(argv[++i], stage))
                return 0;
        } else if (!strcmp(argv[i], "--title")) {
            *title = true;
        } else if (!*assets && strncmp(argv[i], "--", 2) != 0) {
            *assets = argv[i];
        } else {
            return 0;
        }
    }
    if ((*physics_trace || *physics_input) && (!*frames || *title || *title_field != UINT64_MAX))
        return 0;
    if (*title_field != UINT64_MAX)
        return !*frames && *capture;
    return !*capture || *frames;
}

