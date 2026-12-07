/* Retail event-object child at 0x0c035ca4: a virtual dispatch leaf.
 *
 * The intro event tree reaches this entry as the first helper of 0x0c096864
 * (scene_sr_tail.c, pool[0x0c0968b4]).  It reads a global pointer out of the
 * literal pool at 0x0c035d60, dereferences it into r14, and tests it:
 *
 *   r3  = pool[0x0c035d60]            ; the address of a global
 *   r14 = *r3                         ; the object
 *   T   = (r14 == 0)                  ; tst r14,r14
 *   bt  0x0c035cb4                    ; if r14 == 0: return 0 (rts)
 *   r0  = [r14 + 48]                  ; the object's vtable slot
 *   r14 = pop                         ; (jmp @r0 delay slot)
 *   jmp @r0                           ; tail-transfer into the matrix op, in the
 *                                     ;   caller's frame
 *   0x0c035cb4 (r14 == 0):
 *   r0  = 0                           ; mov #0,r0
 *   r14 = pop                         ; (rts delay slot)
 *   rts                               ; return to the caller's pr
 *
 * So a null object returns 0 to the caller; a non-null object jumps to the
 * function pointer at its +48 and that op runs in the caller's frame.  The
 * pool word at 0x0c035d60 is read at run time (it holds a global address),
 * so a replay has to supply both the pool slot and the global it names.
 */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))
#define WRITE(a, v, n) vf3_matrix_write(ram, (a), (v), (n))

static void set_t(vf3_matrix_state *s, int value)
{ R(17) = (R(17) & ~1u) | (value != 0); }

int vf3_object_vtbl_dispatch_c(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    /* mov.l r14,@-r15 */
    WRITE(R(15) - 4u, R(14), 4); R(15) -= 4u;

    /* mov.l @(184,pc),r3  ->  r3 = pool[0x0c035d60] */
    R(3) = READ(0x0c035d60u, 4);
    /* mov.l @r3,r14 */
    R(14) = READ(R(3), 4);
    /* tst r14,r14 ; bt 0x0c035cb4  ->  branch when r14 == 0 */
    set_t(s, R(14) == 0);
    if (R(17) & 1u) {
        /* r14 == 0: mov #0,r0 ; mov.l @r15+,r14 (delay slot) ; rts */
        R(0) = 0;
        {
            const uint32_t target = R(16);       /* pr: the caller's resume */
            R(14) = READ(R(15), 4); R(15) += 4u;
            s->pc = target;
            return 1;
        }
    } else {
        /* r14 != 0: mov.l @(48,r14),r0 ; jmp @r0 with mov.l @r15+,r14 delay */
        R(0) = READ(R(14) + 48u, 4);
        {
            const uint32_t target = R(0);
            R(14) = READ(R(15), 4); R(15) += 4u;
            return vf3_matrix_family(target, s, ram);   /* the tail matrix op */
        }
    }
}

#undef R
#undef READ
#undef WRITE
