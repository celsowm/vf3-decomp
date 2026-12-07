/* sys/guest_bus.h - the RAM executor's bus over the port's own guest memory.
 *
 * A caller that runs an untranslated interrupt vector (sys/ram_executor.h,
 * implemented outside this tree) hands the executor a vf3_ram_bus.  These
 * callbacks ARE that bus: they decode through vf3_matrix_read/vf3_matrix_write
 * with the map vf3_native_bus_map() builds, so the interpreter sees exactly
 * what the generated code sees - the four 16 MiB RAM mirrors, the device
 * models (ASIC, GD-ROM, AICA, Maple, DMAC, PVR2 registers) and the SH-4
 * store queues.
 *
 * The bus is permissive the way the port is: an address the device model does
 * not know reads as zero and a write to it is dropped, because that is what
 * vf3_matrix_read/vf3_matrix_write do for the generated code.  The only
 * refused access is a width the SH-4 does not have (not 1, 2, 4 or 8), which
 * the executor reports as a bus fault with the address and width.  An 8-byte
 * access is two 4-byte bus cycles, as vf3_matrix_load/store already do.
 *
 * The store queue follows the port's own switch (vf3_sq_model, family_hooks.h):
 * every native tick run turns it on, so an executor called between two
 * translated instructions sees the model on.  sq_flush() is PREF @Rn over the
 * queue area; the burst goes where QACR0/1 selects and reaches the TA/VRAM
 * hooks the host set, the same path a translated PREF takes.
 */
#ifndef VF3_SYS_GUEST_BUS_H
#define VF3_SYS_GUEST_BUS_H

#include <stdint.h>

#include "fight/poly_classify.h"   /* vf3_ram_map */
#include "sys/ram_executor.h"      /* vf3_ram_bus */

/* Hand the executor's bus the map vf3_native_bus_map() filled: context is the
 * map, the four operations are the callbacks below.  A NULL map attaches a bus
 * with no read/write operation, which the executor rejects as a bad argument
 * rather than running against nothing. */
void vf3_guest_bus_attach(vf3_ram_bus *bus, vf3_ram_map *map);

/* vf3_ram_bus.read: 1 on success, 0 when the width is not 1/2/4/8. */
int vf3_guest_bus_read(void *context, uint32_t address, unsigned width, uint64_t *value);
/* vf3_ram_bus.write: same width rule; the store narrows to the access size. */
int vf3_guest_bus_write(void *context, uint32_t address, unsigned width, uint64_t value);
/* vf3_ram_bus.sq_write: one 32-bit store into SQ0/SQ1. */
int vf3_guest_bus_sq_write(void *context, uint32_t address, uint32_t value);
/* vf3_ram_bus.sq_flush: the PREF burst of the selected queue. */
int vf3_guest_bus_sq_flush(void *context, uint32_t address);

#endif
