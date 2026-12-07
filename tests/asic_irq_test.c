#include <stdio.h>

#include "sys/asic_irq.h"

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

int main(void)
{
    const uint32_t dma_end = 0x00080000u;
    const uint32_t list_end = 0x00000080u;
    const uint32_t maple_end = 0x00001000u;
    vf3_asic_irq irq = {0};
    uint32_t value = 0;

    irq.pending = dma_end;
    CHECK(vf3_asic_irq_event(&irq, 0) == 0);
    CHECK(vf3_asic_irq_write(&irq, 0x005f6930u, 0x002807ecu));
    CHECK(vf3_asic_irq_read(&irq, 0x005f6930u, &value) && value == 0x002807ecu);
    CHECK(vf3_asic_irq_event(&irq, 0x600000e0u) == 0);
    CHECK(vf3_asic_irq_event(&irq, 0x60000060u) == 0);
    CHECK(vf3_asic_irq_event(&irq, 0x60000050u) == 0x320u);
    CHECK(vf3_asic_irq_event(&irq, 0x70000000u) == 0);
    CHECK(vf3_asic_irq_event(&irq, 0x60000000u) == 0x320u);

    CHECK(vf3_asic_irq_write(&irq, 0x005f6930u, dma_end));
    CHECK(vf3_asic_irq_write(&irq, 0x005f6920u, list_end));
    CHECK(vf3_asic_irq_write(&irq, 0x005f6910u, maple_end));
    CHECK(vf3_asic_irq_read(&irq, 0x005f6920u, &value) && value == list_end);
    CHECK(vf3_asic_irq_read(&irq, 0x005f6910u, &value) && value == maple_end);
    irq.pending |= list_end | maple_end;
    CHECK(vf3_asic_irq_event(&irq, 0) == 0x320u);
    CHECK(vf3_asic_irq_read(&irq, 0x005f6900u, &value) && value == (dma_end | list_end | maple_end));
    CHECK(vf3_asic_irq_write(&irq, 0x005f6900u, dma_end));
    CHECK(vf3_asic_irq_event(&irq, 0x40u) == 0);
    CHECK(vf3_asic_irq_event(&irq, 0x30u) == 0x360u);
    CHECK(vf3_asic_irq_write(&irq, 0x005f6900u, list_end));
    CHECK(vf3_asic_irq_event(&irq, 0x20u) == 0);
    CHECK(vf3_asic_irq_event(&irq, 0x10u) == 0x3a0u);
    CHECK(!vf3_asic_irq_write(&irq, 0x005f6914u, 0));
    CHECK(!vf3_asic_irq_read(&irq, 0x005f6914u, &value));
    CHECK(vf3_asic_irq_read(&irq, 0x005f6900u, &value) && value == maple_end);
    CHECK(vf3_asic_irq_write(&irq, 0x005f6900u, maple_end));
    CHECK(vf3_asic_irq_event(&irq, 0) == 0);
    puts("ASIC normal interrupt selection: PASS");
    return 0;
}
