#ifndef VF3_NATIVE_PORT_OPTIONS_H
#define VF3_NATIVE_PORT_OPTIONS_H
#include <stdbool.h>
#include <stdint.h>
const char *vf3_port_default_asset_path(void);
int vf3_port_parse_options(int argc, char **argv, const char **assets,
    const char **capture, const char **camera_trace, const char **physics_trace,
    const char **physics_input, const char **preview_moves, const char **platform_replay,
    uint64_t *frames, uint64_t *title_field,
    uint8_t *stage, bool *title, bool *platform_response, unsigned *hitstop_hit, unsigned *hitstop_block);
#endif
