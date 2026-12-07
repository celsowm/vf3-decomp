/* ram_executor.h - the RAM executor boundary (dream-recomp's dev interpreter).
 *
 * The port's bus adapter (sys/guest_bus.h) speaks this interface: its
 * callbacks ARE the vf3_ram_bus operations.  The implementation lives outside
 * this tree (tools/recomp/ram_executor.cpp, linked against a patched
 * dream-recomp) and is not part of vf3core.  The header is C so the port can
 * name the types without depending on the runtime's headers.
 *
 * The executor runs untranslated SH-4 instructions out of the caller's own
 * RAM (the interrupt vector at VBR+0x600 has no adapter in the translated
 * image).  The caller owns the CPU state and the bus; the executor neither
 * allocates nor copies a second guest image.
 */
#ifndef VF3_RAM_EXECUTOR_H
#define VF3_RAM_EXECUTOR_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    uint32_t r[16], bank[8], fr[16], xf[16]; /* FP words hold raw bits. */
    uint32_t pc, pr, gbr, vbr, sr, ssr, spc, sgr, dbr, mach, macl, fpul, fpscr;
    uint64_t cycles;
} vf3_ram_cpu;

typedef struct {
    void *context;
    int (*read)(void *context, uint32_t addr, unsigned width, uint64_t *value);
    int (*write)(void *context, uint32_t addr, unsigned width, uint64_t value);
    int (*sq_write)(void *context, uint32_t addr, uint32_t value);
    int (*sq_flush)(void *context, uint32_t addr);
} vf3_ram_bus;

typedef enum {
    VF3_RAM_RETURNED, VF3_RAM_RTE, VF3_RAM_LIMIT, VF3_RAM_BUS_FAULT,
    VF3_RAM_CPU_FAULT, VF3_RAM_BAD_ARGUMENT, VF3_RAM_RUNTIME_BUSY
} vf3_ram_stop;

typedef enum {
    VF3_RAM_READ, VF3_RAM_WRITE, VF3_RAM_SQ_WRITE, VF3_RAM_SQ_FLUSH
} vf3_ram_operation;

typedef struct {
    uint64_t instructions;
    uint32_t fault_address;
    unsigned fault_width;
    vf3_ram_operation fault_operation;
} vf3_ram_report;

/* Uses the caller's bus for instruction fetch and data. Callbacks return 1
 * on success and 0 on fault. Absent store queue callbacks fault on use.
 * Already-executed instructions and writes are retained on a fault. The
 * budget is checked between instructions, with a delay slot kept with its
 * branch. When exception_frame is nonzero, successful RTE ends the run.
 * The caller must have exclusive access to dream-recomp's runtime hooks. */
vf3_ram_stop vf3_ram_execute(vf3_ram_cpu *cpu, const vf3_ram_bus *bus,
                             uint32_t return_pc, uint64_t instruction_limit,
                             int exception_frame, vf3_ram_report *report);

#ifdef __cplusplus
}
#endif
#endif
