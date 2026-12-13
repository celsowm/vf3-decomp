#ifndef VF3_ARM7_INTERNAL_H
#define VF3_ARM7_INTERNAL_H

#include "sys/arm7.h"

/* Internal interpreter, timing and tracing interfaces. */
#define VF3_ARM7_FLAG_T 0x00000020u
#define VF3_ARM7_BASE_CYCLES 6u

uint32_t vf3_arm7_fetch16(vf3_arm7 *cpu, uint32_t address);
uint32_t vf3_arm7_fetch32(vf3_arm7 *cpu, uint32_t address);
int vf3_arm7_take_exception(vf3_arm7 *cpu);
uint32_t vf3_arm7_execute_fetched(vf3_arm7 *cpu, uint32_t insn);
void vf3_arm7_trace_instruction(const vf3_arm7 *cpu);

#endif
