#include "ram_executor.h"

#include <stdio.h>

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

enum { BASE = 0x0c100000, RAM_BYTES = 64 };

static int read_bus(void *context, uint32_t addr, unsigned width, uint64_t *value)
{
    const uint32_t offset = addr - BASE;
    const uint8_t *ram = context;
    if (width > 8 || offset >= RAM_BYTES || width > RAM_BYTES - offset) return 0;
    *value = 0;
    for (unsigned i = 0; i < width; ++i) *value |= (uint64_t)ram[offset + i] << (i * 8u);
    return 1;
}

static int write_bus(void *context, uint32_t addr, unsigned width, uint64_t value)
{
    const uint32_t offset = addr - BASE;
    uint8_t *ram = context;
    if (width > 8 || offset >= RAM_BYTES || width > RAM_BYTES - offset) return 0;
    for (unsigned i = 0; i < width; ++i) ram[offset + i] = (uint8_t)(value >> (i * 8u));
    return 1;
}

int main(void)
{
    const uint32_t return_pc = BASE + 0x30u;
    /* mov #7,r0; mov.l r0,@r1; rts; add #3,r0; rte; stc sr,r2 */
    uint8_t ram[RAM_BYTES] = {0x07,0xe0, 0x02,0x21, 0x0b,0x00, 0x03,0x70, 0x2b,0x00, 0x02,0x02};
    const vf3_ram_bus bus = { .context = ram, .read = read_bus, .write = write_bus };
    vf3_ram_cpu cpu = { .pc = BASE, .pr = return_pc, .r = {0, BASE + 0x20u}, .cycles = 100 };
    vf3_ram_report report;

    CHECK(vf3_ram_execute(&cpu, &bus, return_pc, 1, 0, &report) == VF3_RAM_LIMIT);
    CHECK(cpu.pc == BASE + 2u && cpu.r[0] == 7 && cpu.cycles == 101);
    CHECK(report.instructions == 1 && ram[0x20] == 0);
    CHECK(vf3_ram_execute(&cpu, &bus, return_pc, 8, 0, &report) == VF3_RAM_RETURNED);
    CHECK(cpu.pc == return_pc && cpu.r[0] == 10 && report.instructions == 3);
    CHECK(ram[0x20] == 7 && ram[0x21] == 0);

    cpu.pc = BASE;
    cpu.r[1] = BASE + RAM_BYTES;
    CHECK(vf3_ram_execute(&cpu, &bus, return_pc, 8, 0, &report) == VF3_RAM_BUS_FAULT);
    CHECK(report.fault_address == cpu.r[1] && report.fault_width == 4);
    CHECK(report.fault_operation == VF3_RAM_WRITE && cpu.r[0] == 7);

    cpu.pc = BASE + 8u;
    cpu.spc = return_pc;
    cpu.ssr = 0x40000000u;
    cpu.sr = 0x70000000u;
    cpu.bank[2] = 0x42u;
    CHECK(vf3_ram_execute(&cpu, &bus, return_pc, 8, 1, &report) == VF3_RAM_RTE);
    CHECK(cpu.pc == return_pc && cpu.sr == 0x40000000u && cpu.r[2] == 0x42u);
    CHECK(cpu.bank[2] == 0x40000000u && report.instructions == 2);

    puts("C RAM executor: fetch, writeback, resume, fault and RTE PASS");
    return 0;
}
