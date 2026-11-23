/* vtable_trampoline.c - 0x8C035CBA: forward to slot +0x44 of the object whose
 * pointer lives behind the literal-pool slot at 0x0C035D60.
 *
 *     push r14; r3 = [pool]; r14 = [r3];
 *     T = (r14 == 0);
 *     if (r14 == 0) { pop pr; pop r14; rts }
 *     else { r0 = 0x44; r1 = [r14 + 0x44]; pop r14; jmp @r1 }
 *
 * The jump is a tail transfer: the operation named in the vtable slot runs
 * with this routine's own pr and returns straight to the caller's caller.
 * The readable port therefore calls the chain through vf3_guest_tail_call.
 *
 * Two details were wrong in the earlier version of this port (see
 * docs/re/matrix_op_dispatch.md): it read the global 0x0C0EA314 directly
 * instead of the pool slot (they carry the same value in the image but not in
 * a relocated fixture), and it claimed the r14 restore happened in the jump's
 * delay slot without doing it.  tests/vtable_trampoline_replay.c now proves
 * both against the retained generated translation.
 */
#include "fight/readable.h"
#include "fight/readable_fp.h"
#include "fight/family_hooks.h"
#include "fight/vec3_inline.h"
#include "fight/fr_ops.h"

#define SET_T(c) (R(VF3_REG_SR) = (R(VF3_REG_SR) & ~1u) | ((c) ? 1u : 0u))

/* The literal pool slot holds the address of the word that holds the object. */
#define G_CURRENT_NODE 0x0c035d60u

int vf3_vtable_trampoline_entry(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    const uint32_t sp0 = R(15), pr0 = R(VF3_REG_PR);
    w32(ram, sp0 - 4u, R(14));
    R(15) = sp0 - 4u;

    R(3) = m32(ram, G_CURRENT_NODE);
    const uint32_t obj = m32(ram, R(3));
    SET_T(obj == 0);

    /* both arms pop the saved r14: on the tail path it is the delay slot of
     * the jump, on the return path it is the word before pr. */
    if (obj == 0) {
        /* the rts takes pc from pr; its delay slot only pops r14 */
        R(14) = m32(ram, R(15)); R(15) += 4u;
        s->pc = R(16);
        return ram->oob == 0;
    }

    R(0) = 0x44u;
    const uint32_t target = m32(ram, obj + 0x44u);
    R(1) = target;
    R(14) = m32(ram, R(15)); R(15) += 4u;
    if (!vf3_guest_tail_call(s, ram, target, pr0)) return 0;
    R(15) = sp0;
    return ram->oob == 0;
}
