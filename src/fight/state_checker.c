/* state_checker.c - SH-4 0x8C0355A0: checks a task/thread state structure
 * and conditionally calls a handler.
 *
 * The function:
 *   - Takes a state pointer in r4 (saved to r14)
 *   - Saves callee-saved r14 and pr (r16) to stack
 *   - If r14 == 0, returns immediately
 *   - Returns immediately when the busy halfword at +0x48 is zero
 *   - If the state halfword at +0x4c is 2, calls 0x0c035a4e
 *   - Clears the busy halfword and returns
 *   - Restores r14 and r16 from stack before return
 */
#include "fight/readable.h"

#define R(n) s->v[(n)]

static void set_t(vf3_matrix_state *s, int value)
{
    R(17) = (R(17) & ~1u) | (value != 0);
}

/* Entry point: r4 = state pointer */
int vf3_state_checker_entry(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    /* Save callee-saved r14 and pr (r16) to stack */
    R(15) -= 4u;
    vf3_mem_set_u32(ram, R(15), R(14));
    R(15) -= 4u;
    vf3_mem_set_u32(ram, R(15), R(16));

    /* r14 = r4 (state pointer) */
    R(14) = R(4);

    /* if (r14 == 0) goto epilogue */
    set_t(s, R(14) == 0);
    if (R(17) & 1u) {
        goto epilogue;
    }

    /* Read halfword at r14 + 0x48 */
    R(0) = 0x00000048u;
    R(2) = (uint32_t)(int32_t)(int16_t)vf3_mem_u16(ram, R(14) + R(0));

    set_t(s, R(2) == 0);
    if (R(17) & 1u) {
        goto epilogue;
    }

    /* Read halfword at r14 + 0x4c into r0. */
    R(0) = 0x0000004cu;
    R(0) = (uint32_t)(int32_t)(int16_t)vf3_mem_u16(ram, R(14) + R(0));

    set_t(s, R(0) == 0x00000002u);
    if (R(17) & 1u) {
        R(4) = R(14);
        if (!vf3_guest_call(s, ram, 0x0c035a4eu, 0x0c0355beu)) return 0;
    }

    /* Write 0 to r14 + 0x48 */
    R(0) = 0x00000048u;
    R(3) = 0x00000000u;
    vf3_mem_set_u16(ram, R(14) + R(0), (uint16_t)R(3));

epilogue:
    /* Restore r16 (pr) and r14 from stack */
    R(16) = vf3_mem_u32(ram, R(15));
    R(15) += 4u;
    R(14) = vf3_mem_u32(ram, R(15));
    R(15) += 4u;

    /* Return to caller */
    s->pc = R(16);
    return ram->oob == 0;
}
