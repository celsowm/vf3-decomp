#include <stdio.h>

#include "sys/sh4_irq.h"

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

static int return_slot(vf3_matrix_state *cpu, void *arg)
{
    unsigned *calls = arg;
    ++*calls;
    if (cpu->v[17] != 0 || cpu->v[0] != 0x55667788u) return 0;
    cpu->v[0] = 0x46570001u;
    cpu->v[17] |= 1u;
    return 1;
}

int main(void)
{
    const uint32_t dma_end = 0x00080000u;
    const uint32_t resume = 0x8c123456u;
    vf3_asic_irq asic = { .pending = dma_end, .level6_mask = dma_end };
    vf3_sh4_irq_context ctx = { .vbr = 0x8c002000u, .spc = 0xdead0000u };
    vf3_matrix_state cpu = {0};
    cpu.pc = resume;
    cpu.v[15] = 0x8c100000u;
    cpu.v[16] = 0x8c120000u;
    cpu.v[17] = 0x600000e1u;

    CHECK(vf3_sh4_enter_asic_irq(&cpu, &ctx, &asic, resume) == VF3_SH4_IRQ_NONE);
    CHECK(cpu.pc == resume && ctx.spc == 0xdead0000u && asic.pending == dma_end);

    CHECK(vf3_sh4_ldc_sr(&cpu, 0x60000001u));
    CHECK(vf3_sh4_enter_asic_irq(&cpu, &ctx, &asic, resume) == VF3_SH4_IRQ_ENTERED);
    CHECK(ctx.spc == resume && ctx.ssr == 0x60000001u && ctx.sgr == 0x8c100000u);
    CHECK(ctx.intevt == 0x320u && cpu.pc == 0x8c002600u && cpu.v[17] == 0x70000001u);
    CHECK(cpu.v[16] == 0x8c120000u && asic.pending == dma_end);
    CHECK(vf3_sh4_intevt == 0x320u);   /* the CCN register the kernel reads */
    CHECK(vf3_sh4_enter_asic_irq(&cpu, &ctx, &asic, cpu.pc) == VF3_SH4_IRQ_NONE);
    CHECK(ctx.spc == resume && asic.pending == dma_end);
    CHECK(vf3_asic_irq_write(&asic, 0x005f6900u, dma_end) && asic.pending == 0);

    vf3_matrix_state user = {0};
    vf3_sh4_irq_context other = { .vbr = 0xac004000u };
    user.v[0] = 0x11223344u;
    user.bank[0] = 0x55667788u;
    asic.pending = dma_end;
    vf3_sh4_intevt = 0;
    CHECK(vf3_sh4_enter_asic_irq(&user, &other, &asic, 0x0c008012u) == VF3_SH4_IRQ_MISSING_BANK);
    CHECK(user.pc == 0 && user.v[17] == 0 && user.v[0] == 0x11223344u && other.intevt == 0);
    CHECK(vf3_sh4_intevt == 0);        /* a refused entry writes no register */
    user.bank_known = 1;
    CHECK(vf3_sh4_enter_asic_irq(&user, &other, &asic, 0x0c008012u) == VF3_SH4_IRQ_ENTERED);
    CHECK(user.v[0] == 0x55667788u && user.bank[0] == 0x11223344u);
    CHECK(user.pc == 0xac004600u && other.spc == 0x0c008012u);
    CHECK(other.ssr == 0 && other.intevt == 0x320u && ctx.spc == resume);

    unsigned slot_calls = 0;
    user.bank_known = 0;
    CHECK(!vf3_sh4_rte(&user, &other, return_slot, &slot_calls));
    CHECK(slot_calls == 0 && user.pc == 0xac004600u && user.v[17] == 0x70000000u);
    user.bank_known = 1;
    CHECK(vf3_sh4_rte(&user, &other, return_slot, &slot_calls));
    CHECK(slot_calls == 1 && user.pc == 0x0c008012u && user.v[17] == 1u);
    CHECK(user.v[0] == 0x11223344u && user.bank[0] == 0x46570001u);
    CHECK(!vf3_sh4_rte(&user, &other, return_slot, &slot_calls) && slot_calls == 1);

    /* Without a guest acknowledgement, the interrupt is still eligible
     * when execution returns. The saved PC must point past the RTE slot. */
    CHECK(vf3_sh4_enter_asic_irq(&user, &other, &asic, user.pc) == VF3_SH4_IRQ_ENTERED);
    CHECK(other.spc == 0x0c008012u && other.ssr == 1u && asic.pending == dma_end);
    puts("SH-4 ASIC interrupt entry and RTE: PASS");
    return 0;
}
