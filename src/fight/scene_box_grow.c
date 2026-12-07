/* scene_box_grow.c - SH-4 0x0C03571C: the intro event-object growth helper.
 *
 * This intro-event grandchild (carried by target_extended_adapter) takes an
 * object (r4) and a value (r5), and returns one of -10 / 0 / a computed
 * result while reworking the object's fields and a region described by r10,
 * r11, r12, r13 (all saved and restored around the body).  The control flow,
 * decoded against the retained generated translation:
 *
 *   r14 = r4 ; push r13,r12,r11,r10,pr ; r12 = r5
 *   if (r14 == 0)                       -> return -10
 *   if (sext16 [r14+0x48] == 0)         -> return -10
 *   r3 = [r14] ; if ([r3+40] != 0)      -> return 0
 *   r10 = [r14+20] ; r11 = 1 ; r4 = [r14+8] ; r3 = [r14+16]
 *   r10 += r4 ; r4 += r3
 *   if (r10 >= r4) { [r14+24] = r13 ; goto <0x7a8> }
 *   r3 = r12 + r10
 *   if (r3 > r4) r12 = r4 - r10
 *   { [r14+24] = r13; }                 // both arms write it
 *   if (r12 == 0) goto <0x7a8>
 *   r3 = [r14] ; [r3+36] = r11 ; r2 = [r14] ; r5 = r12 ; r7 = 0
 *   r3 = [r2+20] ; r1 = [r3+4] ; r4 = r10 ; jsr @r1  (pr = 0x0c03577e)
 *   r4 = r0
 *   if (r4 == 0) { r2 = [r14] ; [r2+36] = r13 ; goto <0x7a8> }
 *   r2 = [r14] ; [r2+40] = r14 ; r3 = 2 ; [r14+60] = r4
 *   [r14+0x4c] = r3 (16-bit) ; r0 = 0x46 ; [r14+0x46] = r11 (16-bit)
 *   [r14+0x44] = r11 (16-bit) ; [r14+24] = r13 ; [r14]+36 = r13 ; r0 = r12
 *   goto return
 *   <0x7a8>: r0 = 0x4c ; [r14+0x4c] = r11 (16-bit) ; r0 = r13
 *   return: pop pr,r10,r11,r12,r13 ; r14 = pop (rts delay) ; return to pr
 *
 * The single matrix call (a jsr @r1 through the pointer chain at the object's
 * +0 and +20/+4) goes through the router exactly as the generated translation
 * routed it, so a replay seeds the object's pointer chain and stubs the router.
 */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))
#define WRITE(a, v, n) vf3_matrix_write(ram, (a), (v), (n))

static void set_t(vf3_matrix_state *s, int value)
{ R(17) = (R(17) & ~1u) | (value != 0); }

/* A jsr @rN: park rN's target as pr, run it through the router, and require
 * control to come back at the jsr's return address. */
static int call(vf3_matrix_state *s, const vf3_ram_map *ram,
                uint32_t target, uint32_t return_pc)
{
    R(16) = return_pc;
    return vf3_matrix_family(target, s, ram) &&
           (s->pc & 0x1fffffffu) == (return_pc & 0x1fffffffu);
}

int vf3_scene_box_grow_c(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    /* mov r4,r14 ; push r13 ; tst r14,r14 ; push r12,r11,r10 ; push pr */
    R(14) = R(4);
    WRITE(R(15) - 4u, R(13), 4); R(15) -= 4u;
    set_t(s, R(14) == 0);
    WRITE(R(15) - 4u, R(12), 4); R(15) -= 4u;
    WRITE(R(15) - 4u, R(11), 4); R(15) -= 4u;
    WRITE(R(15) - 4u, R(10), 4); R(15) -= 4u;
    WRITE(R(15) - 4u, R(16), 4); R(15) -= 4u;
    R(12) = R(5);                 /* the bt/s delay slot sets r12 = r5 */

    if (R(17) & 1u) {             /* r14 == 0 -> -10 */
        R(0) = 0xfffffff6u;
        goto ret;
    }

    /* r14 != 0: r0 = 0x48 ; r2 = sext16 [r14+0x48] ; tst r2 ; bf 0x68 */
    R(0) = 0x48u;
    R(2) = (uint32_t)(int32_t)(int16_t)READ(R(14) + R(0), 2);
    set_t(s, R(2) == 0);
    if (R(17) & 1u) {             /* r2 == 0 -> -10 */
        R(0) = 0xfffffff6u;
        goto ret;
    }

    /* r2 != 0: r2 = [r14] ; r3 = [r2+40] ; tst r3 ; bt */
    R(2) = READ(R(14), 4);
    R(3) = READ(R(2) + 40u, 4);
    set_t(s, R(3) == 0);
    if (!(R(17) & 1u)) {          /* [r3] -> [r2+40] != 0 -> return 0 */
        R(0) = 0;
        goto ret;
    }

    /* r3 == 0 (the region computation) */
    R(10) = READ(R(14) + 20u, 4);
    R(11) = 1;
    R(4) = READ(R(14) + 8u, 4);
    R(3) = READ(R(14) + 16u, 4);
    R(10) += R(4);
    R(4) += R(3);
    set_t(s, (int32_t)R(10) >= (int32_t)R(4));
    R(13) = 0;                    /* the branch's delay slot */
    if (R(17) & 1u) {
        WRITE(R(14) + 24u, R(13), 4);   /* 0x768 write then 0x7a8 */
        goto a7a8;
    }
    /* r10 < r4: r3 = r12 + r10 */
    R(3) = R(12);
    R(3) += R(10);
    set_t(s, (int32_t)R(3) > (int32_t)R(4));
    if (R(17) & 1u) {             /* r3 > r4: r12 = r4 - r10 */
        R(12) = R(4);
        R(12) -= R(10);
    }
    /* both arms write [r14+24] = r13 */
    WRITE(R(14) + 24u, R(13), 4);
    set_t(s, R(12) == 0);
    if (R(17) & 1u) goto a7a8;    /* r12 == 0 -> <0x7a8> */
    goto a76c;

a76c:
    R(3) = READ(R(14), 4);
    WRITE(R(3) + 36u, R(11), 4);
    R(2) = READ(R(14), 4);
    R(5) = R(12);
    R(7) = 0;
    R(3) = READ(R(2) + 20u, 4);
    R(1) = READ(R(3) + 4u, 4);
    R(4) = R(10);                       /* the jsr's delay slot */
    if (!call(s, ram, R(1), 0x0c03577eu)) return 0;
    R(4) = R(0);                        /* mov r0,r4 */
    set_t(s, R(4) == 0);
    if (R(17) & 1u) {                   /* r4 == 0 -> <0x7a4> */
        R(2) = READ(R(14), 4);
        WRITE(R(2) + 36u, R(13), 4);
        goto a7a8;
    }
    /* r4 != 0: the object's fields get reworked */
    R(2) = READ(R(14), 4);
    WRITE(R(2) + 40u, R(14), 4);
    R(3) = 2;
    WRITE(R(14) + 60u, R(4), 4);
    R(0) = 0x4cu;
    WRITE(R(14) + 28u, R(12), 4);
    WRITE(R(14) + R(0), R(3), 2);       /* [r14+0x4c] = 2 (16-bit) */
    R(0) = 0x46u;
    WRITE(R(14) + R(0), R(11), 2);      /* [r14+0x46] = r11 (16-bit) */
    R(0) = 0x44u;
    WRITE(R(14) + R(0), R(11), 2);      /* [r14+0x44] = r11 (16-bit) */
    WRITE(R(14) + 24u, R(13), 4);
    R(3) = READ(R(14), 4);
    WRITE(R(3) + 36u, R(13), 4);
    R(0) = R(12);                       /* the bra's delay slot */
    goto ret;

a7a8:
    R(0) = 0x4cu;
    WRITE(R(14) + R(0), R(11), 2);      /* [r14+0x4c] = r11 (16-bit) */
    R(0) = R(13);
    goto ret;

ret:
    /* lds.l @r15+,pr ; r10/r11/r12/r13 pops ; rts (r14 pop, delay) */
    R(16) = READ(R(15), 4); R(15) += 4u;
    R(10) = READ(R(15), 4); R(15) += 4u;
    R(11) = READ(R(15), 4); R(15) += 4u;
    R(12) = READ(R(15), 4); R(15) += 4u;
    R(13) = READ(R(15), 4); R(15) += 4u;
    {
        const uint32_t target = R(16);
        R(14) = READ(R(15), 4); R(15) += 4u;    /* rts: pop r14 in the delay */
        s->pc = target;
        return ram->oob == 0;
    }
}

#undef R
#undef READ
#undef WRITE
