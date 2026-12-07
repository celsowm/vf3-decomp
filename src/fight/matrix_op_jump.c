/* matrix_op_jump.c - SH-4 0x0C0371E6: jump to the matrix operation the
 * literal pool names.
 *
 * This intro-event grandchild is the simplest matrix-op router in the family:
 * it reads the operation's entry straight out of the literal pool and tail
 * transfers to it, with no r14 save and no intermediate node indirection
 * (unlike 0x0C035CE8's node-word dispatch in matrix_op_dispatch.c).
 *
 *   r3 = pool[0x0c037234]      ; the matrix operation's entry point
 *   jmp @r3                     ; tail merge: the op runs in the caller's
 *                               ;   frame and returns to the caller's caller
 *
 * The pool word at 0x0c037234 is read at run time and, in the image, holds one
 * of the engine's matrix operations (the 18 the generated translation's switch
 * names, e.g. 0x0c03b450).  The readable port hands the target to the same
 * router the generated translation used, so a replay has to supply the pool
 * slot.
 */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))

int vf3_matrix_op_jump_c(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    /* mov.l @(disp,pc),r3  ->  r3 = pool[0x0c037234] */
    R(3) = READ(0x0c037234u, 4);
    /* jmp @r3  ->  tail merge into the matrix operation */
    return vf3_matrix_family(R(3), s, ram);
}

#undef R
#undef READ
