#ifndef VF3_ASIC_IRQ_H
#define VF3_ASIC_IRQ_H

#include <stdint.h>

/* Holly normal interrupts. External and error sources have separate registers. */
typedef struct {
    uint32_t pending;
    uint32_t level2_mask;
    uint32_t level4_mask;
    uint32_t level6_mask;
} vf3_asic_irq;

/* Addresses are physical system-bus addresses. Return zero for another device. */
int vf3_asic_irq_read(const vf3_asic_irq *irq, uint32_t addr, uint32_t *value);
int vf3_asic_irq_write(vf3_asic_irq *irq, uint32_t addr, uint32_t value);

/* Return the eligible SH-4 INTEVT code, or zero. Only a guest acknowledgement
 * clears the pending bit; accepting an interrupt does not consume it. */
uint32_t vf3_asic_irq_event(const vf3_asic_irq *irq, uint32_t sr);

#endif
