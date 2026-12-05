#ifndef VF3_NATIVE_DISPLAY_BRIDGE_H
#define VF3_NATIVE_DISPLAY_BRIDGE_H
#include "fight/matrix_family.h"
/* Returns -1 when the RAM layout cannot be bridged, else the walk result. */
int vf3_native_display_bridge(vf3_matrix_state *s, const vf3_ram_map *ram);
/* Invoke an individual display entry with the same state and bus contract. */
int vf3_native_display_entry(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram);
#endif
