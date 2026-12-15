/* Command line and native asset discovery for the guest SDL3 host. */
#ifndef VF3_HOST_SDL3_OPTIONS_H
#define VF3_HOST_SDL3_OPTIONS_H

#include <stdbool.h>
#include <stdint.h>

#include "sys/native_assets.h"

typedef struct {
    const char *state;
    const char *vram_out;
    const char *bios_path;
    const char *gdi_path;
    const char *gd_state;
    const char *dump;
    const char *ta_out;
    const char *ram_out;
    const char *aram_out;
    const char *pvr_state;
    const char *preview;
    const char *pvr_out;
    const char *wav_out;
    const char *assets_dir;
    const char *pad_script;
    vf3_native_assets assets;
    int have_assets;
    unsigned pair;
    unsigned frames;
    unsigned fps;
    unsigned slice;
    int frames_given;
    uint32_t gbr;
    uint32_t entry;
    int entry_given;
    int headless;
    bool show_on_logo;
} vf3_sdl3_options;

/* Parse the command line.  Returns zero on success and two on invalid input. */
int vf3_sdl3_options_parse(int argc, char **argv, vf3_sdl3_options *options);

/* Find and open the native boot bundle when no snapshot was supplied. */
int vf3_sdl3_options_open_assets(vf3_sdl3_options *options);

#endif
