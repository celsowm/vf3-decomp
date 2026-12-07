/* host/irq_host.c - the SDL3 host's binding of the IRQ delivery route.
 * See host/irq_host.h for the contract. */
#include "host/irq_host.h"

#include <string.h>

#include "fight/matrix_family.h"
#include "fight/native_tick.h"
#include "sys/sh4_irq.h"

/* The one poll hook is global (the port runs one CPU), so it follows the
 * state vf3_irq_host_arm was last called with. */
static vf3_irq_host_state *g_armed;

/* Refresh the ASIC snapshot (the handler's acknowledgement lands in the
 * machine, not in this copy) and ask the route whether the guest may continue
 * at resume_pc. */
static int host_poll_shim(vf3_matrix_state *cpu, uint32_t resume_pc)
{
    vf3_irq_host_state *st = g_armed;
    if (!st || !st->host.runner) return 1;
    vf3_native_asic_snapshot(&st->host.asic);
    return vf3_irq_host_poll(&st->host, cpu, resume_pc);
}

void vf3_irq_host_arm(vf3_irq_host_state *st, uint8_t *ram, uint32_t vbr,
                      uint64_t limit, vf3_irq_runner runner, void *arg)
{
    if (st) {
        memset(st, 0, sizeof *st);
        vf3_native_bus_map(&st->map, &st->window, ram);
        st->host.ram = &st->map;
        st->host.vbr = vbr;
        st->host.instruction_limit = limit;
        st->host.runner = runner;
        st->host.arg = arg;
        st->host.deliveries = 0;
    }
    g_armed = (st && runner) ? st : NULL;
    vf3_sh4_irq_poll_hook = g_armed ? host_poll_shim : NULL;
}

void vf3_irq_host_disarm(vf3_irq_host_state *st)
{
    if (st && st == g_armed) g_armed = NULL;
    if (st) st->host.runner = NULL;
    if (g_armed == NULL) vf3_sh4_irq_poll_hook = NULL;
}
