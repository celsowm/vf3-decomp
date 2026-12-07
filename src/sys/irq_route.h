/* sys/irq_route.h - one interrupt delivered through the RAM executor.
 *
 * The ASIC's level-6 request reaches the SH-4 at VBR+0x600, and the boot's
 * VBR points at a vector the translated image does not own (0x8C00FA00 slides
 * to the SDK entry 0x8C004C66, which the startup writes into RAM).  The
 * executor (sys/ram_executor.h, implemented outside this tree) runs that code
 * from the port's own RAM; this file is the route between the port's live CPU
 * and it:
 *
 *   - vf3_irq_cpu_export / vf3_irq_cpu_import move the guest register file
 *     between vf3_matrix_state and vf3_ram_cpu without losing a word;
 *   - vf3_irq_deliver performs the entry (sys/sh4_irq.h), runs the vector's
 *     code on the guest bus (sys/guest_bus.h), and accepts the return only
 *     when the CPU is back at the saved SPC;
 *   - vf3_irq_charge takes the handler's own instructions out of the live
 *     slice, so a handler taken in the middle of a slice is time the slice
 *     really spent instead of a whole slice charged at the boundary.
 *
 * The register layout is the one fight/readable_fp.h names: v[0..15] are
 * r0-r15, v[16] PR, v[17] SR, v[18] FPSCR, v[19] MACL, v[20] MACH, v[21..36]
 * FR0-FR15, v[37..52] XF0-XF15 and v[53] FPUL.  The port's state carries no
 * SSR/SPC/SGR/VBR/DBR and no cycle counter; those belong to the entry
 * context and to the executor, and the import leaves them behind.
 */
#ifndef VF3_SYS_IRQ_ROUTE_H
#define VF3_SYS_IRQ_ROUTE_H

#include <stdint.h>

#include "fight/matrix_family.h"
#include "sys/asic_irq.h"
#include "sys/ram_executor.h"
#include "sys/sh4_irq.h"

/* 1ST_READ's init fixes VBR with `ldc r0,vbr`, r0 = 0x8C00F400 (0x8C01010E;
 * the generated `stc vbr,rN` sites carry the same value), so an interrupt
 * enters at VBR+0x600 = 0x8C00FA00.  The channel-2 DMA capture
 * extract/analysis/intro_dma2_irq_vector_ref/run.log records that VBR at the
 * measured interrupts (docs/re/dma2_irq_delivery.md). */
#define VF3_SH4_BOOT_VBR 0x8C00F400u
#define VF3_SH4_INTERRUPT_VECTOR 0x8C00FA00u

/* The executor's view of the caller's CPU.  vbr and the exception registers
 * come from the entry context; cycles is not part of the port's state. */
void vf3_irq_cpu_export(vf3_ram_cpu *out, const vf3_matrix_state *in,
                        const vf3_sh4_irq_context *ctx);

/* Write the executor's result back.  Returns 0 for a missing argument.  The
 * entry already required both register banks, so bank_known/gbr_known are
 * left as the caller had them: the port still cannot vouch for a GBR its
 * capture never carried. */
int vf3_irq_cpu_import(vf3_matrix_state *out, const vf3_ram_cpu *in);

/* The executor boundary, kept injectable so the route is proved without
 * dream-recomp: a host binds vf3_ram_execute, a test binds a stub.  The
 * argument list is the executor's own, with arg for the caller's context. */
typedef vf3_ram_stop (*vf3_irq_runner)(vf3_ram_cpu *cpu, const vf3_ram_bus *bus,
                                       uint32_t return_pc, uint64_t instruction_limit,
                                       int exception_frame, vf3_ram_report *report,
                                       void *arg);

typedef struct {
    vf3_sh4_irq_context context;   /* SPC, SSR, SGR and INTEVT of this entry */
    int entered;                   /* the CPU took the vector and the runner ran */
    vf3_ram_stop stop;             /* how the executor ended */
    uint64_t instructions;         /* the handler's own instruction count */
    uint32_t fault_address;        /* the executor's bus fault, if any */
    unsigned fault_width;
    vf3_ram_operation fault_operation;
} vf3_irq_delivery;

/* Enter the event the ASIC selects and run it to its return.
 *
 * resume_pc is the instruction boundary the guest would have continued at
 * (the PC after the status write that made the request eligible).  The
 * executor is told that same PC as its return sentinel, so the handler ends
 * either on the guest's own RTE or on a plain return to it; anything else is
 * a handler that did not finish, and its partial state is kept and reported.
 *
 * Returns 1 only when an entry was made and the CPU is back at resume_pc.
 * Returns 0 for no eligible event, a refused bank transition, a runner that
 * did not return to the saved PC, or a missing argument; delivery->stop then
 * names why the run ended.  The ASIC bit stays pending throughout: the
 * guest's acknowledgement through the system bus is what clears it. */
int vf3_irq_deliver(vf3_matrix_state *cpu, const vf3_ram_map *ram,
                    const vf3_asic_irq *asic, uint32_t vbr, uint32_t resume_pc,
                    uint64_t instruction_limit, vf3_irq_runner runner, void *arg,
                    vf3_irq_delivery *delivery);

/* Take the handler's instructions out of the live step countdown.  The
 * generated code stops when the countdown reaches zero, so a handler longer
 * than what the slice had left parks the slice at its next instruction - the
 * boundary the host already services - instead of wrapping the countdown.
 * An exhausted countdown (0xFFFFFFFF) is the boundary route's and is left
 * alone. */
void vf3_irq_charge(vf3_matrix_state *cpu, uint64_t instructions);

/* The host's poll policy, which is what the scheduler installs behind
 * vf3_sh4_irq_poll_hook: try to deliver, and decide whether the translated
 * body may continue.  The pieces are bound here rather than read from the
 * host's globals so the policy is proved by a test.
 *
 * `asic` is a snapshot of the machine's ASIC registers; the caller refreshes
 * it before every poll, because the handler's acknowledgement lands in the
 * machine, not in this copy.  `runner` is the executor binding (NULL until a
 * host links one, and then the hook is not installed at all). */
typedef struct {
    const vf3_ram_map *ram;      /* the tick's map (vf3_native_bus_map) */
    vf3_asic_irq asic;           /* the machine's ASIC registers, refreshed */
    uint32_t vbr;
    uint64_t instruction_limit;  /* must cover the handler */
    vf3_irq_runner runner;
    void *arg;
    vf3_irq_delivery last;       /* the last attempt, for the host's log */
    unsigned deliveries;         /* handlers that were entered */
} vf3_irq_host;

/* Returns 1 when the guest may continue at resume_pc (no event was eligible,
 * or the handler returned), 0 when the handler did not finish and the body
 * must stop at the write.  A delivery that was entered is charged to the
 * countdown whatever its outcome, because the handler's time was spent. */
int vf3_irq_host_poll(vf3_irq_host *host, vf3_matrix_state *cpu,
                      uint32_t resume_pc);

#endif
