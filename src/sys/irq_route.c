/* sys/irq_route.c - the interrupt route between the port's CPU and the
 * executor.  See sys/irq_route.h for the contract; the decode is the port's
 * own bus (vf3_guest_bus_attach) and the entry is sys/sh4_irq.c. */
#include "sys/irq_route.h"

#include <string.h>

#include "fight/readable_fp.h"     /* VF3_REG_*: the one register-layout enum */
#include "sys/guest_bus.h"

/* The executor's register file and the port's are two views of the same SH-4:
 * sixteen GPRs, the inactive bank, FR and XF, and the control words. */
void vf3_irq_cpu_export(vf3_ram_cpu *out, const vf3_matrix_state *in,
                        const vf3_sh4_irq_context *ctx)
{
    if (!out) return;
    memset(out, 0, sizeof *out);
    if (!in) return;

    for (unsigned i = 0; i < 16; ++i) out->r[i] = in->v[i];
    for (unsigned i = 0; i < 8; ++i) out->bank[i] = in->bank[i];
    for (unsigned i = 0; i < 16; ++i) {
        out->fr[i] = in->v[VF3_REG_FR0 + i];
        out->xf[i] = in->v[VF3_REG_XF0 + i];
    }
    out->pc = in->pc;
    out->pr = in->v[VF3_REG_PR];
    out->sr = in->v[VF3_REG_SR];
    out->fpscr = in->v[VF3_REG_FPSCR];
    out->macl = in->v[VF3_REG_MACL];
    out->mach = in->v[VF3_REG_MACH];
    out->fpul = in->v[VF3_REG_FPUL];
    out->gbr = in->gbr;
    if (ctx) {
        out->vbr = ctx->vbr;
        out->ssr = ctx->ssr;
        out->spc = ctx->spc;
        out->sgr = ctx->sgr;
    }
}

int vf3_irq_cpu_import(vf3_matrix_state *out, const vf3_ram_cpu *in)
{
    if (!out || !in) return 0;

    for (unsigned i = 0; i < 16; ++i) out->v[i] = in->r[i];
    for (unsigned i = 0; i < 8; ++i) out->bank[i] = in->bank[i];
    for (unsigned i = 0; i < 16; ++i) {
        out->v[VF3_REG_FR0 + i] = in->fr[i];
        out->v[VF3_REG_XF0 + i] = in->xf[i];
    }
    out->pc = in->pc;
    out->v[VF3_REG_PR] = in->pr;
    out->v[VF3_REG_SR] = in->sr;
    out->v[VF3_REG_FPSCR] = in->fpscr;
    out->v[VF3_REG_MACL] = in->macl;
    out->v[VF3_REG_MACH] = in->mach;
    out->v[VF3_REG_FPUL] = in->fpul;
    out->gbr = in->gbr;
    return 1;
}

int vf3_irq_deliver(vf3_matrix_state *cpu, const vf3_ram_map *ram,
                    const vf3_asic_irq *asic, uint32_t vbr, uint32_t resume_pc,
                    uint64_t instruction_limit, vf3_irq_runner runner, void *arg,
                    vf3_irq_delivery *delivery)
{
    if (!cpu || !runner || !delivery) return 0;
    memset(delivery, 0, sizeof *delivery);
    delivery->context.vbr = vbr;

    if (vf3_sh4_enter_asic_irq(cpu, &delivery->context, asic, resume_pc) !=
        VF3_SH4_IRQ_ENTERED)
        return 0;
    delivery->entered = 1;

    vf3_ram_cpu exec;
    vf3_irq_cpu_export(&exec, cpu, &delivery->context);

    vf3_ram_bus bus;
    vf3_guest_bus_attach(&bus, (vf3_ram_map *)ram);

    vf3_ram_report report;
    memset(&report, 0, sizeof report);
    /* The handler ends on the guest's own RTE (the exception frame is what
     * makes a successful RTE the end of the run); a return to the resumed PC
     * is the same contract, because that is the address the guest would have
     * continued at. */
    delivery->stop = runner(&exec, &bus, resume_pc, instruction_limit, 1, &report, arg);
    delivery->instructions = report.instructions;
    delivery->fault_address = report.fault_address;
    delivery->fault_width = report.fault_width;
    delivery->fault_operation = report.fault_operation;

    vf3_irq_cpu_import(cpu, &exec);

    const int returned = delivery->stop == VF3_RAM_RTE ||
                         delivery->stop == VF3_RAM_RETURNED;
    return returned && cpu->pc == delivery->context.spc;
}

void vf3_irq_charge(vf3_matrix_state *cpu, uint64_t instructions)
{
    if (!cpu || !instructions) return;
    /* 0xFFFFFFFF is the countdown at its exhausted value; the slice hook that
     * refills it also owns the time the handler took. */
    if (cpu->budget == 0xFFFFFFFFu) return;
    cpu->budget = instructions >= cpu->budget ? 0u : cpu->budget - (unsigned)instructions;
}

int vf3_irq_host_poll(vf3_irq_host *host, vf3_matrix_state *cpu,
                      uint32_t resume_pc)
{
    /* Nothing bound: there is no way to run the vector, so the guest runs and
     * the request stays pending (the ASIC bit is the guest's to acknowledge). */
    if (!host || !cpu || !host->runner || !host->ram) return 1;

    vf3_irq_delivery d;
    const int accepted = vf3_irq_deliver(cpu, host->ram, &host->asic, host->vbr,
                                        resume_pc, host->instruction_limit,
                                        host->runner, host->arg, &d);
    host->last = d;
    if (!d.entered) return 1;   /* no eligible event, or no bank: keep going */
    ++host->deliveries;
    vf3_irq_charge(cpu, d.instructions);
    return accepted;
}
