/* sys/guest_bus.c - the RAM executor's bus over the port's guest memory.
 * See sys/guest_bus.h for the contract.  The decode is the port's own
 * (vf3_matrix_read/vf3_matrix_write + vf3_matrix_pref); this file only maps
 * the executor's 8-bit/16-bit/32-bit/64-bit operations onto it. */
#include "sys/guest_bus.h"

#include "fight/family_hooks.h"   /* vf3_matrix_pref */

static int width_ok(unsigned width)
{
    return width == 1u || width == 2u || width == 4u || width == 8u;
}

void vf3_guest_bus_attach(vf3_ram_bus *bus, vf3_ram_map *map)
{
    if (!bus) return;
    bus->context = map;
    bus->read = map ? vf3_guest_bus_read : NULL;
    bus->write = map ? vf3_guest_bus_write : NULL;
    bus->sq_write = map ? vf3_guest_bus_sq_write : NULL;
    bus->sq_flush = map ? vf3_guest_bus_sq_flush : NULL;
}

int vf3_guest_bus_read(void *context, uint32_t address, unsigned width, uint64_t *value)
{
    const vf3_ram_map *map = (const vf3_ram_map *)context;
    if (!map || !value || !width_ok(width)) return 0;
    if (width == 8u) {
        /* The SH-4 has no 64-bit data bus: a double load is two word cycles,
         * and the port's own FP load helpers already split it that way. */
        const uint64_t lo = vf3_matrix_read(map, address, 4);
        const uint64_t hi = vf3_matrix_read(map, address + 4u, 4);
        *value = lo | (hi << 32);
    } else {
        *value = vf3_matrix_read(map, address, width);
    }
    return 1;
}

int vf3_guest_bus_write(void *context, uint32_t address, unsigned width, uint64_t value)
{
    const vf3_ram_map *map = (const vf3_ram_map *)context;
    if (!map || !width_ok(width)) return 0;
    if (width == 8u) {
        vf3_matrix_write(map, address, (uint32_t)value, 4);
        vf3_matrix_write(map, address + 4u, (uint32_t)(value >> 32), 4);
    } else {
        vf3_matrix_write(map, address, (uint32_t)value, width);
    }
    return 1;
}

int vf3_guest_bus_sq_write(void *context, uint32_t address, uint32_t value)
{
    const vf3_ram_map *map = (const vf3_ram_map *)context;
    if (!map) return 0;
    vf3_matrix_write(map, address, value, 4);
    return 1;
}

int vf3_guest_bus_sq_flush(void *context, uint32_t address)
{
    const vf3_ram_map *map = (const vf3_ram_map *)context;
    if (!map) return 0;
    vf3_matrix_pref(map, address);
    return 1;
}
