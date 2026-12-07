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

/* The CCN's INTEVT register (0x1F000028, uncached 0xFF000028): the exception
 * code of the entry the CPU took, written at entry exactly as the reference's
 * Do_Interrupt does (CCN_INTEVT = intEvn).  The guest's kernel reads it to
 * find the handler, so it has to answer through the device model.  The port
 * runs one CPU, so the register is one word, like the reference's. */
extern uint32_t vf3_sh4_intevt;

/* Call at an instruction boundary with the next guest PC. The ASIC request
 * remains pending until the guest acknowledges it through the system bus. */
vf3_sh4_irq_result vf3_sh4_enter_asic_irq(vf3_matrix_state *cpu,
                                        vf3_sh4_irq_context *ctx,
                                        const vf3_asic_irq *asic,
                                        uint32_t resume_pc);

/* The boundary after a status write.  The reference re-evaluates interrupts
 * on every SR write (UpdateSR, after the new SR and bank are in place), so the
 * generated `ldc Rn,SR` calls the poll with the PC the guest continues at.
 * The host installs the hook; it owns the ASIC state, the RAM and the
 * executor.  Returns 1 to let the guest continue, 0 to stop the translated
 * body at the write (a handler that did not finish).  A poll raised while a
 * handler is being delivered is ignored: the handler's own SR writes are the
 * guest's business, not a second entry.  The reference's SR write site
 * 0x0C06317E restores the caller's SR and continues at 0x0C063180. */
extern int (*vf3_sh4_irq_poll_hook)(vf3_matrix_state *cpu, uint32_t resume_pc);
int vf3_sh4_irq_poll(vf3_matrix_state *cpu, uint32_t resume_pc);

/* Execute a slot already fetched under the old SR. The executor sees the
 * restored status flags and the pre-RTE GPR bank, and must not dispatch
 * interrupts or perform a bank transition itself. Zero aborts the return. */
typedef int (*vf3_sh4_rte_slot)(vf3_matrix_state *cpu, void *arg);
int vf3_sh4_rte(vf3_matrix_state *cpu, const vf3_sh4_irq_context *ctx,
                vf3_sh4_rte_slot slot, void *arg);

#endif
