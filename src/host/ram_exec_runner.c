/* host/ram_exec_runner.c - the dream-recomp runner, bound as a vf3_irq_runner.
 *
 * Compiled only under VF3_EXECUTOR (the option that links the RAM executor
 * and dream-recomp archives into the host).  vf3_ram_execute has the
 * executor's own argument list; vf3_irq_runner adds a trailing void *arg that
 * the host does not use, so the shim drops it. */
#include "sys/irq_route.h"
#include "sys/ram_executor.h"

static vf3_ram_stop executor_runner(vf3_ram_cpu *cpu, const vf3_ram_bus *bus,
                                    uint32_t return_pc, uint64_t limit,
                                    int exception_frame, vf3_ram_report *report,
                                    void *arg)
{
    (void)arg;
    return vf3_ram_execute(cpu, bus, return_pc, limit, exception_frame, report);
}

vf3_irq_runner vf3_executor_irq_runner(void)
{
    return executor_runner;
}
