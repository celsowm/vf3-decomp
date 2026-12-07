/* Retail event scene child at 0x0c096864: the callback's SR-tuning wrapper.
 *
 * The callback (0x0c0a7f5a) reaches this entry through its matrix router as
 * one of the children it calls while the DMA/event work runs.  The guest
 * saves r14 and pr, parks r4/r5 on the stack, and drives five helpers through
 * literal-pool pointers before it re-tunes SR and tail-jumps into a matrix
 * operation (the pointer in the pool at 0x0c0968c8):
 *
 *   r14 = helper(0x0c035ca4)(r4, r5)        ; result parked
 *   if (r14 != 0) {
 *       helper(0x0c035a4e)(r14);            ; jsr with mov r14,r4 in the delay slot
 *       helper(0x0c0355a0)(r14);            ; jsr with mov r14,r4 in the delay slot
 *   }
 *   SR = (SR & (int16)pool[0x0c0968b0]) | 0xE0
 *   helper(0x0c0371e6)();                   ; jsr, nop delay
 *   helper(0x0c035bc6)();                   ; jsr, nop delay
 *   SR = SR & (int16)pool[0x0c0968b0]
 *   r4 = [sp], r5 = [sp+4]; pr = pop; r14 = pop
 *   tail: jmp pool[0x0c0968c8]              ; a matrix operation, in the caller's frame
 *
 * The mask halfword lives at pool[0x0c0968b0] (0xff0f, sign extended: it
 * clears SR bits 4-7), and the pool slots are function pointers at
 * 0x0c0968b4/0xb8/0xbc/0xc0/0xc4/0xc8.  The five helpers and the tail target
 * are all matrix-family entries, so both the helpers and the tail transfer
 * go through the router (vf3_matrix_family), exactly the way the generated
 * adapter that used to own this entry routed them.  Each target is read into
 * the register the guest loaded it into, so the register file is left exactly
 * as the generated adapter leaves it (r1 keeps call5's pointer, r3 keeps the
 * tail's pointer).
 */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))
#define WRITE(a, v, n) vf3_matrix_write(ram, (a), (v), (n))

static void set_t(vf3_matrix_state *s, int value)
{ R(17) = (R(17) & ~1u) | (value != 0); }

/* A jsr @rN: park rN's target as pr's value (R(16)), run it through the
 * router, and require control to come back at the jsr's return address. */
static int call(vf3_matrix_state *s, const vf3_ram_map *ram,
                uint32_t target, uint32_t return_pc)
{
    R(16) = return_pc;
    return vf3_matrix_family(target, s, ram) &&
           (s->pc & 0x1fffffffu) == (return_pc & 0x1fffffffu);
}

int vf3_scene_priv_tail_c(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    /* mov.l r14,@-r15 ; sts.l pr,@-r15 ; add #-8,r15 */
    WRITE(R(15) - 4u, R(14), 4); R(15) -= 4u;
    WRITE(R(15) - 4u, R(16), 4); R(15) -= 4u;
    const uint32_t sp0 = R(15);
    R(15) -= 8u;

    /* mov.l r4,@r15 ; mov.l @(68,pc),r3 ; jsr @r3 with
     * mov.l r5,@(4,r15) in the delay slot (r3 = pool[0x0c0968b4]) */
    WRITE(R(15), R(4), 4);
    WRITE(R(15) + 4u, R(5), 4);
    R(3) = READ(0x0c0968b4u, 4);
    if (!call(s, ram, R(3), 0x0c096872u)) return 0;
    R(14) = R(0);                        /* mov r0,r14 */
    set_t(s, R(14) == 0);                /* tst r14,r14 */
    if (!(R(17) & 1u)) {                 /* bt +0x0e: the r14 != 0 path */
        {   /* mov.l @(60,pc),r3 ; jsr @r3 with mov r14,r4 in the delay slot */
            R(4) = R(14);
            R(3) = READ(0x0c0968b8u, 4);
            if (!call(s, ram, R(3), 0x0c09687eu)) return 0;
        }
        {   /* mov.l @(60,pc),r2 ; jsr @r2 with mov r14,r4 in the delay slot */
            R(4) = R(14);
            R(2) = READ(0x0c0968bcu, 4);
            if (!call(s, ram, R(2), 0x0c096884u)) return 0;
        }
    }
    /* stc sr,r0 ; mov.w @(38,pc),r3 ; and r3,r0 ; or #224,r0 ; ldc r0,sr */
    R(0) = R(17);
    R(3) = (uint32_t)(int32_t)(int16_t)READ(0x0c0968b0u, 2);
    R(0) &= R(3);
    R(0) |= 0xE0u;
    R(17) = R(0);
    {   /* mov.l @(48,pc),r2 ; jsr @r2 (nop delay) */
        R(2) = READ(0x0c0968c0u, 4);
        if (!call(s, ram, R(2), 0x0c096894u)) return 0;
    }
    {   /* mov.l @(44,pc),r1 ; jsr @r1 (nop delay) */
        R(1) = READ(0x0c0968c4u, 4);
        if (!call(s, ram, R(1), 0x0c09689au)) return 0;
    }
    /* stc sr,r0 ; mov.w @(16,pc),r2 ; and r2,r0 ; ldc r0,sr */
    R(0) = R(17);
    R(2) = (uint32_t)(int32_t)(int16_t)READ(0x0c0968b0u, 2);
    R(0) &= R(2);
    R(17) = R(0);

    /* Epilogue: mov.l @r15,r4 ; mov.l @(4,r15),r5 ; add #8,r15 ;
     * lds.l @r15+,pr ; mov.l @(28,pc),r3 ; jmp @r3 with
     * mov.l @r15+,r14 in the delay slot (r3 = pool[0x0c0968c8]). */
    R(4) = READ(R(15), 4);
    R(5) = READ(R(15) + 4u, 4);
    R(15) += 8u;
    R(16) = READ(R(15), 4); R(15) += 4u;
    R(3) = READ(0x0c0968c8u, 4);
    R(14) = READ(R(15), 4); R(15) += 4u;
    return vf3_matrix_family(R(3), s, ram);   /* the tail matrix operation */
}

#undef R
#undef READ
#undef WRITE
