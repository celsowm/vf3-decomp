#include "sys/sh4_irq.h"
#include "sys/sh4_sr.h"

enum {
    SH4_SR = 17,
    SH4_SP = 15,
    SH4_SR_PRIVILEGED = 0x40000000u,
    SH4_SR_EXCEPTION_MODE = 0x70000000u, /* MD, RB, BL */
    SH4_INTERRUPT_VECTOR_OFFSET = 0x600u
};

uint32_t vf3_sh4_intevt;

vf3_sh4_irq_result vf3_sh4_enter_asic_irq(vf3_matrix_state *cpu,
                                        vf3_sh4_irq_context *ctx,
                                        const vf3_asic_irq *asic,
                                        uint32_t resume_pc)
{
    const uint32_t sr = cpu->v[SH4_SR] & VF3_SH4_SR_BITS;
    const uint32_t sp = cpu->v[SH4_SP];
    const uint32_t event = vf3_asic_irq_event(asic, sr);
    if (!event) return VF3_SH4_IRQ_NONE;

    /* A refused bank transition leaves both the CPU and the exception
     * registers alone; the normal interrupt remains eligible for retry. */
    if (!vf3_sh4_ldc_sr(cpu, sr | SH4_SR_EXCEPTION_MODE))
        return VF3_SH4_IRQ_MISSING_BANK;

    ctx->spc = resume_pc;
    ctx->ssr = sr;
    ctx->sgr = sp;
    ctx->intevt = event;
    vf3_sh4_intevt = event;
    cpu->pc = ctx->vbr + SH4_INTERRUPT_VECTOR_OFFSET;
    return VF3_SH4_IRQ_ENTERED;
}

int (*vf3_sh4_irq_poll_hook)(vf3_matrix_state *cpu, uint32_t resume_pc);

int vf3_sh4_irq_poll(vf3_matrix_state *cpu, uint32_t resume_pc)
{
    /* A handler runs in the executor, not through the translated code, so a
     * poll raised while one is being delivered cannot be a second entry: it
     * is the guest's own SR write and its own interrupt controller's
     * business.  Ignore it rather than deliver on top of the frame. */
    static int delivering;
    if (delivering || !vf3_sh4_irq_poll_hook) return 1;
    delivering = 1;
    const int entered = vf3_sh4_irq_poll_hook(cpu, resume_pc);
    delivering = 0;
    return entered;
}

int vf3_sh4_rte(vf3_matrix_state *cpu, const vf3_sh4_irq_context *ctx,
                vf3_sh4_rte_slot slot, void *arg)
{
    const uint32_t prior_sr = cpu->v[SH4_SR];
    const uint32_t restored_sr = ctx->ssr & VF3_SH4_SR_BITS;
    const uint32_t resume_pc = ctx->spc;
    if (!(prior_sr & SH4_SR_PRIVILEGED) || !slot ||
        (!cpu->bank_known && vf3_sh4_sr_bank_changes(prior_sr, restored_sr)))
        return 0;

    cpu->v[SH4_SR] = restored_sr;
    if (!slot(cpu, arg) || !vf3_sh4_commit_sr(cpu, prior_sr, cpu->v[SH4_SR])) {
        cpu->v[SH4_SR] = prior_sr;
        return 0;
    }
    cpu->pc = resume_pc;
    return 1;
}
