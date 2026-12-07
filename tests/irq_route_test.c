/* The interrupt route between the port's CPU and the executor
 * (src/sys/irq_route.c).
 *
 * The executor itself (dream-recomp's dev interpreter) is not part of this
 * build, so the route is proved with a stub runner that plays the guest's own
 * kernel: it records the state the executor is handed, then returns the way
 * the kernel's RTE does (SSR back into SR, the saved PC, the register bank
 * swapped).  The checks are the route's contract: the entry state, the value
 * of every register on both sides, the return, the failure arms, the
 * instruction charge.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/native_tick.h"
#include "sys/guest_bus.h"
#include "sys/irq_route.h"
#include "sys/sh4_sr.h"

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

enum stub_mode { STUB_STAYS, STUB_RTE, STUB_RETURN, STUB_WRONG_PC };

typedef struct {
    unsigned calls;
    uint32_t pc, sr, ssr, spc, sgr, vbr, fpscr;
    uint32_t r0, bank0, bank1;
    uint32_t return_pc;
    uint64_t limit;
    int exception_frame;
    int bus_attached;
    int bus_is_map;
    enum stub_mode mode;
    vf3_ram_stop stop;
    uint64_t instructions;
    uint32_t write_r0;
    uint32_t write_macl;
} stub;

static vf3_irq_host *boundary_host;
static unsigned boundary_polls;

static int boundary_hook(vf3_matrix_state *cpu, uint32_t resume_pc)
{
    ++boundary_polls;
    return vf3_irq_host_poll(boundary_host, cpu, resume_pc);
}

static vf3_ram_stop stub_run(vf3_ram_cpu *cpu, const vf3_ram_bus *bus,
                             uint32_t return_pc, uint64_t instruction_limit,
                             int exception_frame, vf3_ram_report *report, void *arg)
{
    stub *s = arg;
    ++s->calls;
    s->pc = cpu->pc;
    s->sr = cpu->sr;
    s->ssr = cpu->ssr;
    s->spc = cpu->spc;
    s->sgr = cpu->sgr;
    s->vbr = cpu->vbr;
    s->fpscr = cpu->fpscr;
    s->r0 = cpu->r[0];
    s->bank0 = cpu->bank[0];
    s->bank1 = cpu->bank[1];
    s->return_pc = return_pc;
    s->limit = instruction_limit;
    s->exception_frame = exception_frame;
    s->bus_attached = bus && bus->read && bus->write && bus->sq_write &&
                      bus->sq_flush;
    s->bus_is_map = bus && bus->read == vf3_guest_bus_read &&
                    bus->write == vf3_guest_bus_write;

    report->instructions = s->instructions;
    report->fault_address = 0x1F000028u;
    report->fault_width = 3;
    report->fault_operation = VF3_RAM_READ;

    if (s->mode == STUB_RTE) {
        /* the kernel's RTE: SSR into SR, the saved PC, and the bank swap only
         * when the restored status selects the other bank (sys/sh4_sr.c) */
        const int swap = vf3_sh4_sr_bank_changes(cpu->sr, cpu->ssr);
        cpu->sr = cpu->ssr;
        cpu->pc = cpu->spc;
        if (swap) {
            for (unsigned i = 0; i < 8; ++i) {
                const uint32_t active = cpu->r[i];
                cpu->r[i] = cpu->bank[i];
                cpu->bank[i] = active;
            }
        }
    } else if (s->mode == STUB_RETURN) {
        cpu->pc = cpu->spc;
    } else if (s->mode == STUB_WRONG_PC) {
        cpu->pc = cpu->spc + 2u;
    }
    if (s->write_r0) cpu->r[0] = s->write_r0;
    if (s->write_macl) cpu->macl = s->write_macl;
    return s->stop;
}

int main(void)
{
    /* ---------------------------------------------------------------- layout */
    vf3_matrix_state in;
    memset(&in, 0, sizeof in);
    for (unsigned i = 0; i < 54; ++i) in.v[i] = 0x10000000u + i;
    for (unsigned i = 0; i < 8; ++i) in.bank[i] = 0xB0000000u + i;
    in.pc = 0x0C063180u;
    in.gbr = 0x0C0EA000u;
    in.gbr_known = 1;

    vf3_sh4_irq_context ctx;
    memset(&ctx, 0, sizeof ctx);
    ctx.vbr = 0x8C00F400u;
    ctx.spc = 0x0C063180u;
    ctx.ssr = 0x600000E0u;
    ctx.sgr = 0x0C31F020u;
    ctx.intevt = 0x320u;

    vf3_ram_cpu exec;
    vf3_irq_cpu_export(&exec, &in, &ctx);
    for (unsigned i = 0; i < 16; ++i) CHECK(exec.r[i] == 0x10000000u + i);
    for (unsigned i = 0; i < 8; ++i) CHECK(exec.bank[i] == 0xB0000000u + i);
    for (unsigned i = 0; i < 16; ++i) CHECK(exec.fr[i] == 0x10000000u + 21u + i);
    for (unsigned i = 0; i < 16; ++i) CHECK(exec.xf[i] == 0x10000000u + 37u + i);
    CHECK(exec.pc == 0x0C063180u);
    CHECK(exec.pr == 0x10000010u);
    CHECK(exec.sr == 0x10000011u);
    CHECK(exec.fpscr == 0x10000012u);
    CHECK(exec.macl == 0x10000013u && exec.mach == 0x10000014u);
    CHECK(exec.fpul == 0x10000035u);
    CHECK(exec.gbr == 0x0C0EA000u);
    CHECK(exec.vbr == 0x8C00F400u);
    CHECK(exec.ssr == 0x600000E0u && exec.spc == 0x0C063180u && exec.sgr == 0x0C31F020u);
    CHECK(exec.cycles == 0u);

    vf3_matrix_state back;
    memset(&back, 0xA5, sizeof back);
    back.bank_known = 0;
    back.gbr_known = 0;
    CHECK(vf3_irq_cpu_import(&back, &exec));
    for (unsigned i = 0; i < 54; ++i) CHECK(back.v[i] == in.v[i]);
    for (unsigned i = 0; i < 8; ++i) CHECK(back.bank[i] == in.bank[i]);
    CHECK(back.pc == in.pc && back.gbr == in.gbr);
    /* the flags are the caller's: the entry already required the bank, and a
     * GBR the capture never carried stays unvouched for */
    CHECK(back.bank_known == 0 && back.gbr_known == 0);
    CHECK(!vf3_irq_cpu_import(NULL, &exec) && !vf3_irq_cpu_import(&back, NULL));
    vf3_irq_cpu_export(&exec, NULL, NULL);
    CHECK(exec.pc == 0 && exec.vbr == 0);

    /* ------------------------------------------------------------ the delivery */
    uint8_t *ram = calloc(1, VF3_NATIVE_RAM_LEN);
    CHECK(ram != NULL);
    vf3_ram_win window;
    vf3_ram_map map;
    vf3_native_bus_map(&map, &window, ram);

    const uint32_t dma_end = 0x00080000u;
    vf3_asic_irq asic;
    memset(&asic, 0, sizeof asic);
    asic.pending = dma_end;
    vf3_sh4_intevt = 0;

    /* Masked: the request stays pending and the CPU is untouched. */
    vf3_matrix_state cpu;
    memset(&cpu, 0, sizeof cpu);
    cpu.pc = 0x0C063180u;
    cpu.v[15] = 0x0C31F020u;
    cpu.v[19] = 0x12345678u;
    cpu.bank_known = 1;
    cpu.budget = 1000u;
    asic.pending = dma_end;
    stub s;
    memset(&s, 0, sizeof s);
    s.stop = VF3_RAM_RTE;
    s.instructions = 37;
    s.mode = STUB_RTE;
    vf3_irq_delivery d;
    vf3_irq_host host;
    CHECK(!vf3_irq_deliver(&cpu, &map, &asic, VF3_SH4_BOOT_VBR, cpu.pc, 4096, stub_run, &s, &d));
    CHECK(s.calls == 0 && cpu.pc == 0x0C063180u && cpu.v[0] == 0 && vf3_sh4_intevt == 0);

    /* User mode, both banks known: the entry switches the bank, hands the
     * executor the exception frame, and the RTE brings everything back. */
    asic.level6_mask = dma_end;
    /* MD=0, RB=0, IMASK=5: the level-6 request clears an IMASK below its own
     * priority (the reference's own entry shows SR 0x60000000, IMASK 0). */
    cpu.v[17] = 0x00000050u;
    cpu.v[0] = 0xAAAAAAAAu;
    cpu.bank[0] = 0xBBBBBBBBu;
    cpu.v[18] = 0x00040001u;
    cpu.gbr = 0x0C0EA000u;
    cpu.gbr_known = 1;
    s.write_r0 = 0;
    CHECK(vf3_irq_deliver(&cpu, &map, &asic, VF3_SH4_BOOT_VBR, 0x0C063180u, 4096,
                          stub_run, &s, &d));
    CHECK(s.calls == 1);
    CHECK(s.pc == VF3_SH4_INTERRUPT_VECTOR);
    CHECK(s.sr == 0x70000050u);       /* the exception bank */
    CHECK(s.ssr == 0x00000050u && s.spc == 0x0C063180u && s.sgr == 0x0C31F020u);
    CHECK(s.vbr == VF3_SH4_BOOT_VBR && s.fpscr == 0x00040001u);
    CHECK(s.r0 == 0xBBBBBBBBu && s.bank0 == 0xAAAAAAAAu);   /* the swap travelled */
    CHECK(s.return_pc == 0x0C063180u && s.limit == 4096u && s.exception_frame == 1);
    CHECK(s.bus_attached && s.bus_is_map);
    CHECK(d.context.intevt == 0x320u && d.context.spc == 0x0C063180u);
    CHECK(vf3_sh4_intevt == 0x320u);
    CHECK(d.stop == VF3_RAM_RTE && d.instructions == 37);
    CHECK(cpu.pc == 0x0C063180u && cpu.v[0] == 0xAAAAAAAAu && cpu.bank[0] == 0xBBBBBBBBu);
    CHECK(cpu.v[17] == 0x00000050u && cpu.v[19] == 0x12345678u);
    CHECK(cpu.v[18] == 0x00040001u && cpu.gbr == 0x0C0EA000u);
    /* the handler's own time leaves the slice */
    vf3_irq_charge(&cpu, d.instructions);
    CHECK(cpu.budget == 1000u - 37u);

    /* Kernel mode already (the measured interrupt: SSR 0x60000000, IMASK 0):
     * no bank changes, and a bank the capture never established is fine. */
    cpu.v[17] = 0x60000000u;
    cpu.bank_known = 0;
    cpu.v[0] = 0x11111111u;
    cpu.bank[0] = 0x22222222u;
    s.mode = STUB_RTE;
    CHECK(vf3_irq_deliver(&cpu, &map, &asic, 0x8C00F400u, 0x0C063180u, 64,
                          stub_run, &s, &d));
    CHECK(s.calls == 2 && s.sr == 0x70000000u);
    CHECK(s.r0 == 0x11111111u && s.bank0 == 0x22222222u);
    CHECK(cpu.pc == 0x0C063180u && cpu.v[0] == 0x11111111u && cpu.v[17] == 0x60000000u);

    /* A plain return to the resumed PC is the same return contract. */
    cpu.v[17] = 0x60000000u;
    s.mode = STUB_RETURN;
    s.stop = VF3_RAM_RETURNED;
    CHECK(vf3_irq_deliver(&cpu, &map, &asic, 0x8C00F400u, 0x0C063180u, 64,
                          stub_run, &s, &d));
    CHECK(d.stop == VF3_RAM_RETURNED && cpu.pc == 0x0C063180u);

    /* A handler that did not finish keeps the partial state and is refused. */
    cpu.v[17] = 0x60000000u;
    cpu.v[0] = 0x11111111u;
    cpu.bank[0] = 0x22222222u;
    s.mode = STUB_STAYS;
    s.stop = VF3_RAM_LIMIT;
    s.write_r0 = 0x0BADF00Du;
    CHECK(!vf3_irq_deliver(&cpu, &map, &asic, 0x8C00F400u, 0x0C063180u, 64,
                           stub_run, &s, &d));
    CHECK(d.stop == VF3_RAM_LIMIT && d.instructions == 37);
    CHECK(cpu.v[0] == 0x0BADF00Du);
    CHECK(d.fault_address == 0x1F000028u && d.fault_width == 3 &&
          d.fault_operation == VF3_RAM_READ);
    /* an unfinished handler leaves the CPU in the exception mode it entered,
     * BL set, so nothing else is taken until the handler returns */
    CHECK(cpu.v[17] == 0x70000000u && cpu.pc == VF3_SH4_INTERRUPT_VECTOR);

    /* An RTE that does not land on the saved PC is not this entry's return. */
    cpu.v[17] = 0x60000000u;
    cpu.pc = 0x0C063180u;
    cpu.v[0] = 0x11111111u;
    cpu.bank[0] = 0x22222222u;
    s.write_r0 = 0;
    s.mode = STUB_WRONG_PC;
    s.stop = VF3_RAM_RTE;
    CHECK(!vf3_irq_deliver(&cpu, &map, &asic, 0x8C00F400u, 0x0C063180u, 64,
                           stub_run, &s, &d));
    CHECK(d.stop == VF3_RAM_RTE && cpu.pc == 0x0C063182u);

    /* No event, no CPU state, no bank: each refusal leaves everything alone. */
    cpu.pc = 0x0C063180u;
    asic.pending = 0;
    CHECK(!vf3_irq_deliver(&cpu, &map, &asic, 0x8C00F400u, cpu.pc, 64, stub_run, &s, &d));
    asic.pending = dma_end;
    cpu.v[17] = 0x00000040u;          /* eligible request, but the bank is unknown */
    cpu.bank_known = 0;
    vf3_sh4_intevt = 0;
    CHECK(!vf3_irq_deliver(&cpu, &map, &asic, 0x8C00F400u, cpu.pc, 64, stub_run, &s, &d));
    CHECK(cpu.pc == 0x0C063180u && cpu.v[0] == 0x11111111u && cpu.bank[0] == 0x22222222u);
    CHECK(vf3_sh4_intevt == 0);
    CHECK(!vf3_irq_deliver(NULL, &map, &asic, 0x8C00F400u, 0, 64, stub_run, &s, &d));
    CHECK(!vf3_irq_deliver(&cpu, &map, &asic, 0x8C00F400u, 0, 64, NULL, &s, &d));
    CHECK(!vf3_irq_deliver(&cpu, &map, &asic, 0x8C00F400u, 0, 64, stub_run, &s, NULL));

    /* Without a map the bus has no operations, which the executor refuses. */
    cpu.bank_known = 1;
    s.mode = STUB_RTE;
    CHECK(vf3_irq_deliver(&cpu, NULL, &asic, 0x8C00F400u, 0x0C063180u, 64,
                          stub_run, &s, &d));
    CHECK(!s.bus_attached);

    /* ------------------------------------------------------------ the charge */
    cpu.budget = 1000u;
    vf3_irq_charge(&cpu, 40u);
    CHECK(cpu.budget == 960u);
    vf3_irq_charge(&cpu, 960u);
    CHECK(cpu.budget == 0u);
    cpu.budget = 100u;
    vf3_irq_charge(&cpu, 101u);
    CHECK(cpu.budget == 0u);            /* a handler longer than the slice parks it */
    cpu.budget = 0xFFFFFFFFu;
    vf3_irq_charge(&cpu, 5u);
    CHECK(cpu.budget == 0xFFFFFFFFu);   /* the boundary route's countdown */
    cpu.budget = 7u;
    vf3_irq_charge(&cpu, 0u);
    CHECK(cpu.budget == 7u);
    vf3_irq_charge(NULL, 5u);

    /* ------------------------------------- the boundary, end to end */
    /* A real generated body: tickgap's `ldc r0,sr` at 0x0c06317e (the site the
     * capture shows) must commit the status, let the host deliver, and resume
     * at 0x0c063180 with the handler's state and time in the guest.  The
     * machine's ASIC registers are the source of the host's snapshot, so the
     * raise and the mask write go through the port's own device model. */
    vf3_native_raise_asic(dma_end);
    CHECK(vf3_guest_bus_write(&map, 0x005F6930u, 4, dma_end));   /* SB_IML6NRM */
    memset(&host, 0, sizeof host);
    host.ram = &map;
    host.vbr = VF3_SH4_BOOT_VBR;
    host.instruction_limit = 4096;
    host.runner = stub_run;
    host.arg = &s;
    vf3_native_asic_snapshot(&host.asic);
    CHECK(host.asic.pending == dma_end && host.asic.level6_mask == dma_end);
    CHECK(vf3_irq_host_poll(NULL, &cpu, 0) == 1);
    {
        vf3_irq_host bare;
        memset(&bare, 0, sizeof bare);
        CHECK(vf3_irq_host_poll(&bare, &cpu, 0) == 1);           /* nothing bound */
    }
    boundary_host = &host;
    vf3_sh4_irq_poll_hook = boundary_hook;

    /* Delivered: the handler runs, its time leaves the slice, and the body
     * continues at 0x0c063180 through the rest of its epilogue. */
    vf3_matrix_state b;
    memset(&b, 0, sizeof b);
    b.bank_known = 1;
    b.budget = 1000u;
    b.v[0] = 0x60000000u;      /* the restored SR: IMASK 0, as the capture shows */
    b.v[14] = 0xDEADBEEFu;
    b.v[15] = 0x0C200400u;
    b.v[16] = 0x0C063192u;     /* PR: where the body returns */
    b.v[17] = 0x600000E0u;     /* IMASK 14 when the DMA raises its bit */
    b.v[19] = 0x11111111u;     /* MACL: the body never touches it */
    s.write_r0 = 0;
    s.write_macl = 0x0BADF00Du;
    s.mode = STUB_RTE;
    s.stop = VF3_RAM_RTE;
    s.instructions = 250;
    boundary_polls = 0;
    const unsigned calls_before = s.calls;
    CHECK(vf3_tickgap_adapter(0x0c06317eu, &b, &map));
    CHECK(boundary_polls == 1 && s.calls == calls_before + 1u);
    CHECK(host.deliveries == 1 && host.last.entered &&
          host.last.stop == VF3_RAM_RTE);
    CHECK(s.pc == VF3_SH4_INTERRUPT_VECTOR && s.ssr == 0x60000000u);
    CHECK(s.spc == 0x0C063180u);
    CHECK(b.v[17] == 0x60000000u);              /* the RTE restored it */
    CHECK(b.v[19] == 0x0BADF00Du);              /* the handler's own write */
    CHECK(b.pc == 0x0C063192u && b.v[15] == 0x0C20041Cu);
    CHECK(b.budget == 1000u - 11u - 250u);      /* eleven body steps, then the handler */
    CHECK(map.oob == 0);

    /* Masked: the write lowers nothing, no entry happens, and the body runs on
     * with the request still pending. */
    vf3_matrix_state m;
    memset(&m, 0, sizeof m);
    m.bank_known = 1;
    m.budget = 1000u;
    m.v[0] = 0x600000E0u;
    m.v[14] = 0xDEADBEEFu;
    m.v[15] = 0x0C200400u;
    m.v[16] = 0x0C063192u;
    m.v[17] = 0x600000E0u;
    boundary_polls = 0;
    CHECK(vf3_tickgap_adapter(0x0c06317eu, &m, &map));
    CHECK(boundary_polls == 1 && host.deliveries == 1);
    CHECK(!host.last.entered && m.v[17] == 0x600000E0u);
    CHECK(m.pc == 0x0C063192u && m.budget == 1000u - 11u);
    CHECK(vf3_native_asic_pending() == dma_end);   /* nothing acknowledged it */

    /* A handler that did not finish stops the body at the write. */
    vf3_matrix_state h;
    memset(&h, 0, sizeof h);
    h.bank_known = 1;
    h.budget = 1000u;
    h.v[0] = 0x60000000u;
    h.v[14] = 0xDEADBEEFu;
    h.v[15] = 0x0C200400u;
    h.v[16] = 0x0C063192u;
    h.v[17] = 0x600000E0u;
    h.v[19] = 0x11111111u;
    s.write_macl = 0x0BADF00Du;
    s.mode = STUB_STAYS;
    s.stop = VF3_RAM_LIMIT;
    boundary_polls = 0;
    CHECK(!vf3_tickgap_adapter(0x0c06317eu, &h, &map));
    CHECK(boundary_polls == 1 && host.deliveries == 2);
    CHECK(host.last.entered && host.last.stop == VF3_RAM_LIMIT);
    CHECK(h.failed_pc == 0x0c06317eu);
    CHECK(h.v[17] == 0x70000000u && h.pc == VF3_SH4_INTERRUPT_VECTOR);
    CHECK(h.v[19] == 0x0BADF00Du);
    CHECK(h.budget == 1000u - 2u - 250u);
    vf3_sh4_irq_poll_hook = NULL;
    boundary_host = NULL;

    free(ram);
    puts("interrupt route to the RAM executor: PASS");
    return 0;
}
