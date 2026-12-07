/* host/irq_host.h - the SDL3 host's binding of the interrupt delivery route.
 *
 * The route itself (sys/irq_route.c) stays free of dream-recomp: a host that
 * links the RAM executor hands it a vf3_irq_runner; until then the runner is
 * NULL and the poll hook is not installed, so the host keeps dispatching the
 * ASIC handler directly (frame_events' irq_through_vector is off).  This file
 * is the glue that owns the map, the ASIC snapshot and the poll-hook install,
 * and it is pure C so it builds in the plain tree too.
 *
 * Arming the vector route:
 *
 *   vf3_irq_host_state st;
 *   vf3_irq_host_arm(&st, ram, VF3_SH4_BOOT_VBR, limit, runner, NULL);
 *   g_events.irq_through_vector = 1;
 *
 * which installs vf3_sh4_irq_poll_hook.  The hook refreshes the ASIC snapshot
 * from the machine before each poll (the handler's acknowledgement lands in
 * the machine, not in the host's copy), and stops installing itself when the
 * runner is NULL so a build without the executor boots exactly as before.
 */
#ifndef VF3_HOST_IRQ_HOST_H
#define VF3_HOST_IRQ_HOST_H

#include <stdint.h>

#include "sys/irq_route.h"

/* The handler at 0x0C06423A is a few hundred instructions; the limit just has
 * to cover it without swallowing the rest of a slice (a handler parked at its
 * limit is reported and the body stops at the write, which the boundary
 * services). */
#define VF3_IRQ_HOST_INSTRUCTION_LIMIT 100000u

typedef struct {
    vf3_irq_host host;       /* the route's state (runner, counters, last) */
    vf3_ram_map map;         /* the tick's map, built by vf3_native_bus_map */
    vf3_ram_win window;      /* the map's RAM mirror window storage */
} vf3_irq_host_state;

/* Arm the vector route over `ram` and install the poll hook.  `vbr` is the
 * boot's VBR (VF3_SH4_BOOT_VBR); `limit` must cover the handler's
 * instructions.  With `runner` NULL the hook is cleared and dispatch is left
 * to frame_events, so the plain host is unchanged. */
void vf3_irq_host_arm(vf3_irq_host_state *st, uint8_t *ram, uint32_t vbr,
                      uint64_t limit, vf3_irq_runner runner, void *arg);

/* Disconnect the poll hook. */
void vf3_irq_host_disarm(vf3_irq_host_state *st);

/* The dream-recomp runner (host/ram_exec_runner.c, built under VF3_EXECUTOR):
 * a vf3_irq_runner that calls the port's vf3_ram_execute and drops the arg. */
vf3_irq_runner vf3_executor_irq_runner(void);

#endif
