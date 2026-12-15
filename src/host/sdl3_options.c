/* Command line and native asset discovery for the guest SDL3 host. */
#include "host/sdl3_options.h"

#include <SDL3/SDL.h>

#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/native_tick.h"

#define DEFAULT_GBR 0x0C16B880u
#define DEFAULT_FPS 60u
#define DEFAULT_SLICE 200000u

static void usage(void)
{
    fprintf(stderr,
            "usage: vf3sdl [--assets DIR] [--state FILE] [--pair N] [--frames N]\n"
            "              [--gbr ADDR] [--entry ADDR] [--gdi DISC] [--gd-state FILE]\n"
            "              [--dump-frame FILE.ppm] [--wav-out FILE.wav] [--dump-aram FILE] [--headless] [--fps N]\n"
            "              [--dump-pvr FILE]\n"
            "              [--slice STEPS] [--ta-out FILE]\n"
            "              [--show-on-logo]\n"
            "              [--pad-script FILE]\n"
            "       vf3sdl --preview-pvr FILE [--frames N] [--dump-frame FILE.ppm]\n"
            "\n"
            "With no --state, the native bundle in --assets, $VF3_ASSETS, next to\n"
            "the executable or in build/vf3_assets is loaded (boot.state + disc.vf3).\n"
            "Windowed runs continue until closed unless --frames sets a limit.\n");
}

int vf3_sdl3_options_parse(int argc, char **argv, vf3_sdl3_options *options)
{
    *options = (vf3_sdl3_options){
        .fps = DEFAULT_FPS,
        .slice = DEFAULT_SLICE,
        .gbr = DEFAULT_GBR,
        .entry = VF3_NATIVE_SCHED_ENTRY,
    };
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--state") && i + 1 < argc) options->state = argv[++i];
        else if (!strcmp(argv[i], "--pad-script") && i + 1 < argc) options->pad_script = argv[++i];
        else if (!strcmp(argv[i], "--assets") && i + 1 < argc) options->assets_dir = argv[++i];
        else if (!strcmp(argv[i], "--pair") && i + 1 < argc) options->pair = (unsigned)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--frames") && i + 1 < argc) {
            const char *arg = argv[++i];
            char *end;
            errno = 0;
            const unsigned long limit = strtoul(arg, &end, 0);
            if (arg[0] < '0' || arg[0] > '9' || *end || errno || limit > UINT_MAX) {
                fprintf(stderr, "vf3sdl: invalid frame count: %s\n", arg);
                return 2;
            }
            options->frames = (unsigned)limit;
            options->frames_given = 1;
        }
        else if (!strcmp(argv[i], "--gbr") && i + 1 < argc) options->gbr = (uint32_t)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--entry") && i + 1 < argc) {
            options->entry = (uint32_t)strtoul(argv[++i], NULL, 0);
            options->entry_given = 1;
        }
        else if (!strcmp(argv[i], "--dump-vram") && i + 1 < argc) options->vram_out = argv[++i];
        else if (!strcmp(argv[i], "--gdi") && i + 1 < argc) options->gdi_path = argv[++i];
        else if (!strcmp(argv[i], "--bios") && i + 1 < argc) options->bios_path = argv[++i];
        else if (!strcmp(argv[i], "--gd-state") && i + 1 < argc) options->gd_state = argv[++i];
        else if (!strcmp(argv[i], "--dump-frame") && i + 1 < argc) options->dump = argv[++i];
        else if (!strcmp(argv[i], "--pvr-state") && i + 1 < argc) options->pvr_state = argv[++i];
        else if (!strcmp(argv[i], "--preview-pvr") && i + 1 < argc) options->preview = argv[++i];
        else if (!strcmp(argv[i], "--dump-pvr") && i + 1 < argc) options->pvr_out = argv[++i];
        else if (!strcmp(argv[i], "--ta-out") && i + 1 < argc) options->ta_out = argv[++i];
        else if (!strcmp(argv[i], "--dump-ram") && i + 1 < argc) options->ram_out = argv[++i];
        else if (!strcmp(argv[i], "--dump-aram") && i + 1 < argc) options->aram_out = argv[++i];
        else if (!strcmp(argv[i], "--fps") && i + 1 < argc) options->fps = (unsigned)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--slice") && i + 1 < argc) options->slice = (unsigned)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--wav-out") && i + 1 < argc) options->wav_out = argv[++i];
        else if (!strcmp(argv[i], "--headless")) options->headless = 1;
        else if (!strcmp(argv[i], "--show-on-logo")) options->show_on_logo = true;
        else {
            usage();
            return 2;
        }
    }
    return 0;
}

int vf3_sdl3_options_open_assets(vf3_sdl3_options *options)
{
    if (options->assets_dir) {
        if (vf3_native_assets_open(&options->assets, options->assets_dir) != 0) {
            fprintf(stderr, "vf3sdl: cannot open the native bundle %s\n", options->assets_dir);
            return 2;
        }
        options->have_assets = 1;
    }
    if (options->state)
        return 0;

    /* The native bundle: search an explicit --assets, $VF3_ASSETS, the
     * executable's directory, the working directory, then build/vf3_assets.
     * None of these files is a Dreamcast artefact: boot.state and disc.vf3
     * are this port's own. */
    if (!options->have_assets) {
        char exe_cand[600] = "", cwd_cand[600] = "", build_cand[600] = "";
        const char *cands[4];
        int ncand = 0;
        const char *env = getenv("VF3_ASSETS");
        const char *base = SDL_GetBasePath();
        if (env && *env) cands[ncand++] = env;
        if (base && *base) {
            snprintf(exe_cand, sizeof exe_cand, "%svf3_assets", base);
            cands[ncand++] = exe_cand;
        }
        snprintf(cwd_cand, sizeof cwd_cand, "vf3_assets");
        cands[ncand++] = cwd_cand;
        snprintf(build_cand, sizeof build_cand, "build/vf3_assets");
        cands[ncand++] = build_cand;
        for (int i = 0; i < ncand; ++i) {
            if (vf3_native_assets_open(&options->assets, cands[i]) == 0) {
                options->have_assets = 1;
                options->assets_dir = cands[i];
                break;
            }
        }
    }
    if (!options->have_assets) {
        fprintf(stderr, "vf3sdl: no --state and no native asset bundle; build one with\n"
                        "  python tools/make_native_assets.py\n");
        usage();
        return 2;
    }
    options->state = vf3_native_assets_boot_state(&options->assets);
    if (!options->entry_given)
        options->entry = 0x8C004000u;
    fprintf(stderr, "vf3sdl: native bundle %s (%u sectors from LBA %u)\n",
            options->assets.dir, options->assets.nsectors, options->assets.first_lba);
    return 0;
}
