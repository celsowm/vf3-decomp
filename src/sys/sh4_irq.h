#ifndef VF3_SH4_IRQ_H
#define VF3_SH4_IRQ_H

#include "fight/matrix_family.h"
#include "sys/asic_irq.h"

typedef struct {
    uint32_t vbr;
    uint32_t spc;
    uint32_t ssr;
    uint32_t sgr;
    uint32_t intevt;
} vf3_sh4_irq_context;

typedef enum {
    VF3_SH4_IRQ_MISSING_BANK = -1,
    VF3_SH4_IRQ_NONE = 0,
    VF3_SH4_IRQ_ENTERED = 1
} vf3_sh4_irq_result;

/* Call at an instruction boundary with the next guest PC. The ASIC request
 * remains pending until the guest acknowledges it through the system bus. */
vf3_sh4_irq_result vf3_sh4_enter_asic_irq(vf3_matrix_state *cpu,
                                        vf3_sh4_irq_context *ctx,
                                        const vf3_asic_irq *asic,
                                        uint32_t resume_pc);

/* Execute a slot already fetched under the old SR. The executor sees the
 * restored status flags and the pre-RTE GPR bank, and must not dispatch
 * interrupts or perform a bank transition itself. Zero aborts the return. */
typedef int (*vf3_sh4_rte_slot)(vf3_matrix_state *cpu, void *arg);
int vf3_sh4_rte(vf3_matrix_state *cpu, const vf3_sh4_irq_context *ctx,
                vf3_sh4_rte_slot slot, void *arg);

#endif
