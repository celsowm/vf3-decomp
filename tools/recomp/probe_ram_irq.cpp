// Synthetic Dreamcast RAM program. No disc or game code is used.
#include <cstdio>
#include <cstdint>
#include <cstring>

#include "dream/runtime/sh4/ops.h"
#include "dream/runtime/system.h"

#define CHECK(expr) do { \
    if (!(expr)) { std::fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

int main(int argc, char **argv)
{
    const bool check_slot_sr = argc == 2 && std::strcmp(argv[1], "--check-slot-sr") == 0;
    const bool check_slot_t = argc == 2 && std::strcmp(argv[1], "--check-slot-t") == 0;
    if (argc > 1 && !check_slot_sr && !check_slot_t) return 2;
    constexpr std::uint32_t vbr = 0x8c040000u;
    constexpr std::uint32_t vector = vbr + 0x600u;
    constexpr std::uint32_t resume = 0x8c010100u;
    constexpr std::uint32_t dma_bit = 1u << 19;
    constexpr std::uint32_t status = 0xa05f6900u;
    constexpr std::uint32_t level6_mask = 0xa05f6930u;
    dream::System system;
    auto& cpu = system.ctx;
    auto& ram = system.memory;
    system.install();

    // Load two literals, acknowledge the DMA, and write r2 in the RTE slot.
    // The strict case uses STC SR,R2 to see which SR the slot observed.
    const auto slot = static_cast<std::uint16_t>(check_slot_sr ? 0x0202 : check_slot_t ? 0x0018 : 0xe22a);
    const std::uint16_t ops[] = {0xd102, 0xd003, 0x2012, 0x002b, slot, 0x0009};
    for (unsigned i = 0; i < sizeof ops / sizeof ops[0]; ++i)
        ram.write16(vector + 2u * i, ops[i]);
    ram.write32(vector + 12u, dma_bit);
    ram.write32(vector + 16u, status);
    ram.write32(level6_mask, dma_bit);

    cpu.vbr = vbr;
    cpu.pc = resume;
    dream::sh4::write_sr(cpu, 0x400000e0u);
    cpu.r[2] = 0x1234u;
    cpu.r[15] = 0x8c030000u;
    system.holly.raise(dream::holly::Irq::Ch2Dma);

    CHECK(system.deliver_pending(cpu, ram) == 0);
    CHECK(system.holly.raised(dream::holly::Irq::Ch2Dma) && cpu.pc == resume);
    dream::sh4::write_sr(cpu, 0x40000000u);
    CHECK(system.deliver_pending(cpu, ram) == 1);
    CHECK(system.interpreter_runs == 1 && system.interpreted_instructions == 5);
    CHECK(ram.intevt == 0x320u && cpu.spc == resume && cpu.pc == resume);
    CHECK(cpu.ssr == 0x40000000u && cpu.sgr == 0x8c030000u);
    std::printf("after RTE: sr=%08x r2=%08x bank2=%08x pending=%d\n",
                dream::sh4::read_sr(cpu), cpu.r[2], cpu.r_bank[2],
                system.holly.raised(dream::holly::Irq::Ch2Dma));
    CHECK(dream::sh4::read_sr(cpu) == (0x40000000u | check_slot_t) && cpu.r[2] == 0x1234u);
    CHECK(cpu.r_bank[2] == (check_slot_sr ? 0x40000000u : check_slot_t ? 0u : 0x2au));
    CHECK(system.nesting == 0);
    CHECK(!system.holly.raised(dream::holly::Irq::Ch2Dma));
    dream::sh4::set_hooks(nullptr);
    std::puts("Dream-recomp RAM vector, DMA acknowledgement, and RTE: PASS");
}
