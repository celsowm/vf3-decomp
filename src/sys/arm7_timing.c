/* ARM7 reference dynarec timing and dispatch. */
#include "sys/arm7_internal.h"

/* ------------------------------------------------- flycast's ARM7 dynarec --
 *
 * The reference's AICA ARM7 is not the arm-new.h interpreter.  The x64 build
 * compiles the firmware with the recompiler (core/build.h leaves FEAT_AREC at
 * DYNAREC_JIT, and tools/oracle/vf3armtrace.h records that "PC is assigned by
 * the x64 ARM compiler"), and its time model differs from the interpreter's
 * in three ways that matter to the audio:
 *
 *   - a block is charged once, when it is dispatched, with the sum of the
 *     *decoded* cost of the opcodes it fetched (arm7_rec.cpp compile():
 *     `cycles += last_op.cycles`, then arm7_rec_x64.cpp compile():
 *     `sub [CYCL_CNT], cycles`), and the timeslice and the FIQ are checked
 *     only at a block dispatch (arm7_rec_x64.cpp arm_dispatch);
 *   - an opcode's decoded cost is static: a condition-failed instruction
 *     still pays its class cost (a not-taken conditional branch costs 9, not
 *     6), and a single-register LDM/STM is rewritten to one LDR/STR and pays
 *     that rewrite's cost plus four;
 *   - the opcodes the recompiler cannot compile (MUL/MLA/SWP, BX, a
 *     multi-register LDM/STM, the conditional or flag-setting write of the
 *     PC, the coprocessor/SWI row) contribute nothing to the block and are
 *     billed by interpret() (arm-new.h) when they run.
 *
 * dynarec_op_cost() is decodeArmOp()'s `cycles` plus the two flags the block
 * builder acts on; dynarec_nop() is compile()'s NOP skip (a NOP still costs 6
 * and still counts toward the 32-opcode block limit).
 */

static int dynarec_nop(uint32_t insn)
{
    return insn == 0u || insn == 0x41474553u;
}

static uint32_t dynarec_op_cost(uint32_t insn, int *fallback, int *sets_pc)
{
    const unsigned cond = insn >> 28;
    const unsigned group = (insn >> 26) & 3u;
    const unsigned op_type = (insn >> 21) & 0xFu;
    const unsigned rd = (insn >> 12) & 0xFu;
    const unsigned rn = (insn >> 16) & 0xFu;
    const unsigned imm_op = (insn >> 25) & 1u;
    const unsigned shift_imm = (insn >> 7) & 0x1Fu;
    const unsigned shift_type = (insn >> 5) & 3u;
    const unsigned set_flags = (insn >> 20) & 1u;
    const int is_compare = op_type >= 8u && op_type <= 11u;
    uint32_t cycles = 6u;

    *fallback = 0;
    *sets_pc = 0;
    if (cond == 0xFu) {                 /* NV: the interpreter owns it */
        *fallback = 1;
        return 0u;
    }

    switch (group) {
    case 0:                             /* data processing, multiply, swap */
        if ((insn & 0x0FFFFFF0u) == 0x012FFF10u) {
            *fallback = 1;              /* BX is handled by the interpreter */
            *sets_pc = 1;
            return 0u;
        }
        if ((op_type & 4u) == 0u && imm_op == 0u &&
            (insn & (1u << 4)) != 0u && (insn & (1u << 7)) != 0u) {
            *fallback = 1;              /* MUL, MLA, and SWP */
            return 0u;
        }
        if (is_compare && set_flags == 0u) {
            /* MSR / MRS: the register form of MSR pays one extra tick */
            if ((insn & 0x0FBF0FFFu) == 0x010F0000u) return 6u;   /* MRS */
            if ((insn & 0x0FB0FFF0u) == 0x0120F000u) return 7u;   /* MSR reg */
            return 6u;                                            /* MSR imm */
        }
        if (imm_op == 0u && (insn & (1u << 4)) != 0u) cycles += 1u;
        if (rd == 15u && !is_compare) {
            const int plain_reg = imm_op == 0u &&
                                  (insn & (1u << 4)) == 0u &&
                                  shift_type == 0u && shift_imm == 0u;
            if (op_type == 0xDu && plain_reg && set_flags == 0u) {
                cycles += 3u;           /* MOV pc, rn -> B */
                *sets_pc = 1;
            } else if (cond != 0xEu || set_flags) {
                *fallback = 1;          /* conditional/flag-setting PC write */
                return 0u;
            } else {
                cycles += 1u;
                *sets_pc = 1;
            }
        }
        return cycles;

    case 1: {                           /* LDR / STR */
        const unsigned pre = (insn >> 24) & 1u;
        const unsigned wb = (insn >> 21) & 1u;
        const unsigned load = (insn >> 20) & 1u;
        const unsigned imm12 = insn & 0xFFFu;
        const unsigned write_back =
            (wb || !pre) && rd != rn && (imm_op != 0u || imm12 != 0u);
        if (load) {
            if (rd == 15u) {
                *sets_pc = 1;
                if (cond != 0xEu) {
                    *fallback = 1;
                    return 0u;
                }
                cycles += 1u;
            }
            cycles += 4u;
        } else {
            cycles += 3u;
        }
        if (rn == 15u && write_back) {
            *fallback = 1;
            *sets_pc = 1;
            return 0u;
        }
        if (imm_op && (insn & 0xFu) == 15u) {
            *fallback = 1;
            return 0u;
        }
        return cycles;
    }

    case 2:                             /* LDM/STM, B/BL */
        if (imm_op) {
            *sets_pc = 1;
            return 9u;                  /* B / BL: base 6 + 3 */
        }
        {
            const uint32_t list = insn & 0xFFFFu;
            unsigned count = 0, first = 0, i;
            for (i = 0; i < 16u; ++i)
                if (list & (1u << i)) { ++count; first = i; }
            if (!(insn & (1u << 22)) && count == 1u) {
                /* compile()'s rewrite: one LDR/STR, immediate offset 4, and
                 * the rewrite's own cost plus four */
                const unsigned pre = (insn >> 24) & 1u;
                const unsigned up = (insn >> 23) & 1u;
                const unsigned wb = (insn >> 21) & 1u;
                const unsigned load = (insn >> 20) & 1u;
                const uint32_t rewrite =
                    0x04000000u | (insn & 0xF0000000u) |
                    (pre << 24) | (up << 23) | ((wb & pre) << 21) |
                    (load << 20) | (rn << 16) | (first << 12) | 4u;
                int inner_fb = 0, inner_pc = 0;
                const uint32_t inner =
                    dynarec_op_cost(rewrite, &inner_fb, &inner_pc);
                if (inner_fb) *fallback = 1;
                if (inner_pc) *sets_pc = 1;
                return inner + 4u;
            }
            *fallback = 1;              /* interpret() bills it at runtime */
            if ((list & 0x8000u) && (insn & (1u << 20))) *sets_pc = 1;
            return 0u;
        }

    default:                            /* coprocessor / SWI */
        *fallback = 1;
        if (imm_op && (op_type & 8u)) *sets_pc = 1;
        return 0u;
    }
}

uint32_t vf3_arm7_step(vf3_arm7 *cpu)
{
    uint32_t spent;

    if (vf3_arm7_take_exception(cpu)) {
        /* flycast's CPUFiq() (arm7.cpp line 323) switches mode and vectors
         * without charging a tick; the handler's first fetched instruction
         * carries the cost. */
        ++cpu->instructions;
        return 0;
    }
    if (cpu->cpsr & VF3_ARM7_FLAG_T)
        spent = vf3_arm7_execute_fetched(cpu, vf3_arm7_fetch16(cpu, cpu->r[15]));
    else
        spent = vf3_arm7_execute_fetched(cpu, vf3_arm7_fetch32(cpu, cpu->r[15]));
    /* flycast's arm-new.h interpreter bills a base 6 cycles per retired
     * instruction (line 1321) on top of the per-class access cost. */
    spent += VF3_ARM7_BASE_CYCLES;
    cpu->cycles += spent;
    return spent;
}

uint32_t vf3_arm7_run(vf3_arm7 *cpu, uint32_t cycles)
{
    uint32_t spent_cycles = 0;

    /* flycast's recompiler loop (arm7_rec_x64.cpp arm_dispatch): add the
     * sample's budget, then dispatch whole blocks while the accumulator is
     * positive.  The timeslice and the FIQ are looked at only between blocks,
     * so a block may overshoot the budget by its own cost - and its cost is
     * charged once, before it runs.  The leftover phase carries into the next
     * sample. */
    cpu->arm7_clock_ticks -= (int32_t)cycles;
    while (cpu->arm7_clock_ticks < 0) {
        uint32_t block = 0;
        unsigned fetched = 0;

        if (cpu->halted) break;
        if (vf3_arm7_take_exception(cpu)) {
            /* CPUFiq() charges nothing; the vector's block is charged when it
             * is dispatched. */
            ++cpu->instructions;
            continue;
        }
        if (cpu->cpsr & VF3_ARM7_FLAG_T) {
            /* the recompiler is ARM-only: one instruction per dispatch, billed
             * by the interpreter model */
            block = VF3_ARM7_BASE_CYCLES +
                    vf3_arm7_execute_fetched(cpu, vf3_arm7_fetch16(cpu, cpu->r[15]));
        } else {
            do {
                int fallback = 0, sets_pc = 0;
                const uint32_t insn = vf3_arm7_fetch32(cpu, cpu->r[15]);
                const uint32_t static_cost =
                    dynarec_op_cost(insn, &fallback, &sets_pc);
                const uint32_t spent = vf3_arm7_execute_fetched(cpu, insn);
                block += static_cost;
                if (fallback)   /* interpret()'s own charge, base included */
                    block += VF3_ARM7_BASE_CYCLES + spent;
                ++fetched;
                if (sets_pc && !dynarec_nop(insn)) break;
            } while (fetched < 32u);
        }
        cpu->cycles += block;
        cpu->arm7_clock_ticks += (int32_t)block;
        spent_cycles += block;
    }
    return spent_cycles;
}

