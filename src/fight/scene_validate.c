/* scene_validate.c - SH-4 0x0C035A4E: the intro event-object guard.
 *
 * This intro-event grandchild validates the object (r4) the scene hands it and
 * returns one of several error codes, or runs the scene's two object
 * primitives and returns.  The guest saves r14 and pr, works on the object in
 * r14, and the control flow is a chain of tests:
 *
 *   push r14           ; r14 = r4 ; push pr
 *   if (r14 == 0)                      -> return -10
 *   r2 = sext16 [r14 + 0x48]
 *   if (r2 == 0)                       -> return -10
 *   r0 = sext16 [r14 + 0x4c]
 *   if (r0 != 2) { [r14 + 0x4c] = 0 ;  -> return 0 }
 *   r3 = [r14] ; r2 = [r3 + 40]
 *   if (r2 != r14)                     -> return -13
 *   r2 = [r14] ; r3 = [r2 + 20] ; r1 = [r3 + 20]
 *   jsr @r1  (r4 = [r14 + 60])         ; the first object primitive
 *   jsr @0x0c03550c  (r4 = r14)        ; the second, a static literal from
 *                                      ;   pool[0x0c035b7c], caller-clobbered r3
 *   restore pr ; return (restore r14)   ; -> return to the caller's pr
 *
 * The two helpers are matrix-family entries reached through the router exactly
 * as the generated translation routed them, so a replay seeds the object's
 * fields (the +0x48 / +0x4c halfwords, [r14]'s +40 and the pointer chain
 * behind [r14]+20 that names the first helper) and stubs the router.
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

/* lds.l @r15+,pr ; rts with a r14 pop in the delay slot: end the function and
 * return control to the caller's pr, leaving r0 as the return value. */
static int finish(vf3_matrix_state *s, const vf3_ram_map *ram, uint32_t r0)
{
    R(0) = r0;
    R(16) = READ(R(15), 4); R(15) += 4u;      /* lds.l @r15+,pr */
    {
        const uint32_t target = R(16);
        R(14) = READ(R(15), 4); R(15) += 4u;  /* rts: pop r14 in the delay */
        s->pc = target;
        return ram->oob == 0;
    }
}

int vf3_scene_validate_c(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    /* mov.l r14,@-r15 ; mov r4,r14 ; sts.l pr,@-r15 */
    WRITE(R(15) - 4u, R(14), 4); R(15) -= 4u;
    R(14) = R(4);
    WRITE(R(15) - 4u, R(16), 4); R(15) -= 4u;

    /* tst r14,r14 ; bt 0x60 : a null object -> -10 */
    set_t(s, R(14) == 0);
    if (R(17) & 1u) return finish(s, ram, 0xfffffff6u); /* -10 */

    /* r14 != 0: mov #0x48,r0 ; mov.w @(r0,r14),r2 ; tst r2,r2 */
    R(0) = 0x48u;
    R(2) = (uint32_t)(int32_t)(int16_t)READ(R(14) + R(0), 2);
    set_t(s, R(2) == 0);
    if (R(17) & 1u) return finish(s, ram, 0xfffffff6u); /* bf 0x68 -> r2==0 -> -10 */

    /* r2 != 0: mov #0x4c,r0 ; mov.w @(r0,r14),r0 ; cmp/eq #2,r0 */
    R(0) = 0x4cu;
    R(0) = (uint32_t)(int32_t)(int16_t)READ(R(14) + R(0), 2);
    set_t(s, R(0) == 2);
    if (!(R(17) & 1u)) {
        /* r0 != 2: lds.l @r15+,pr ; mov #0x4c,r0 ; mov #0,r2 ;
         * mov.w r2,@(r0,r14) ; mov r2,r0 ; rts */
        R(0) = 0x4cu;
        R(2) = 0;
        WRITE(R(14) + R(0), R(2), 2);
        return finish(s, ram, R(2));           /* r0 = 0 */
    }

    /* r0 == 2: r3=[r14] ; r2=[r3+40] ; cmp/eq r14,r2 */
    R(3) = READ(R(14), 4);
    R(2) = READ(R(3) + 40u, 4);
    set_t(s, R(2) == R(14));
    if (!(R(17) & 1u)) return finish(s, ram, 0xfffffff3u); /* bt 0x8e: mismatch -> -13 */

    /* r2=[r14] ; r3=[r2+20] ; r1=[r3+20] ; jsr @r1 (pr=0x0c035a98),
     * delay mov.l @(60,r14),r4 */
    R(2) = READ(R(14), 4);
    R(3) = READ(R(2) + 20u, 4);
    R(1) = READ(R(3) + 20u, 4);
    R(4) = READ(R(14) + 60u, 4);     /* the jsr's delay slot runs first */
    if (!call(s, ram, R(1), 0x0c035a98u)) return 0;

    /* jsr @0x0c03550c (the static literal pool[0x0c035b7c], pr=0x0c035a9c),
     * delay mov r14,r4.  The literal's r3 is caller-clobbered, so it is not
     * part of the observable contract. */
    R(4) = R(14);
    if (!call(s, ram, 0x0c03550cu, 0x0c035a9cu)) return 0;

    /* lds.l @r15+,pr ; rts (delay: pop r14) -> return the caller's pr */
    R(16) = READ(R(15), 4); R(15) += 4u;
    {
        const uint32_t target = R(16);
        R(14) = READ(R(15), 4); R(15) += 4u;
        s->pc = target;
        return ram->oob == 0;
    }
}

#undef R
#undef READ
#undef WRITE
