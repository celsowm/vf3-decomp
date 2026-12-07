#include "sys/asic_irq.h"

enum {
    SB_ISTNRM = 0x005f6900u,
    SB_IML2NRM = 0x005f6910u,
    SB_IML4NRM = 0x005f6920u,
    SB_IML6NRM = 0x005f6930u,
    SH4_SR_BL = 0x10000000u
};

int vf3_asic_irq_read(const vf3_asic_irq *irq, uint32_t addr, uint32_t *value)
{
    switch (addr) {
    case SB_ISTNRM:  *value = irq->pending; return 1;
    case SB_IML2NRM: *value = irq->level2_mask; return 1;
    case SB_IML4NRM: *value = irq->level4_mask; return 1;
    case SB_IML6NRM: *value = irq->level6_mask; return 1;
    default: return 0;
    }
}

int vf3_asic_irq_write(vf3_asic_irq *irq, uint32_t addr, uint32_t value)
{
    switch (addr) {
    case SB_ISTNRM:  irq->pending &= ~value; return 1;
    case SB_IML2NRM: irq->level2_mask = value; return 1;
    case SB_IML4NRM: irq->level4_mask = value; return 1;
    case SB_IML6NRM: irq->level6_mask = value; return 1;
    default: return 0;
    }
}

uint32_t vf3_asic_irq_event(const vf3_asic_irq *irq, uint32_t sr)
{
    const unsigned imask = (sr >> 4) & 0xfu;
    if (sr & SH4_SR_BL) return 0;
    if (imask < 6u && (irq->pending & irq->level6_mask)) return 0x320u;
    if (imask < 4u && (irq->pending & irq->level4_mask)) return 0x360u;
    if (imask < 2u && (irq->pending & irq->level2_mask)) return 0x3a0u;
    return 0;
}
