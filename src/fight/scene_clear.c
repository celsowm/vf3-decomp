/* Retail event scene child at 0x0c035bc6: the two-global clear helper.
 *
 * The intro event tree reaches this entry as call5 of 0x0c096864
 * (scene_sr_tail.c, pool[0x0c0968c4]).  It reads a global pointer from the
 * literal pool, tests the word it names, and only then drives two helpers and
 * clears the two globals:
 *
 *   r2 = pool[0x0c035d64]        ; a global address
 *   push pr
 *   r3 = *r2
 *   if (r3 == 0) goto end;       ; bt 0x0c035bec: nothing more happens
 *   r1 = pool[0x0c035d60]; r3 = *r1; r0 = [r3 + 20]
 *   jsr 0x0c035bda (r0)          ; the first helper (a function pointer)
 *   r3 = pool[0x0c035d74]; r4 = pool[0x0c035d68]
 *   jsr 0x0c035be2 (r3)          ; the second helper
 *   r2 = pool[0x0c035d64]; r4 = 0
 *   *r2 = 0                      ; clear the first global (word)
 *   r3 = pool[0x0c035d60]; *r3 = 0  ; clear the second global (word)
 * end:
 *   pr = pop; return to pr       ; rts
 *
 * The two helper targets and both pool slots are read at run time, so a replay
 * has to supply them.  The helpers are matrix-family entries, so they go
 * through the router exactly as the generated adapter routed them.
 */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))
#define WRITE(a, v, n) vf3_matrix_write(ram, (a), (v), (n))

static void set_t(vf3_matrix_state *s, int value)
{ R(17) = (R(17) & ~1u) | (value != 0); }

/* A jsr @rN: park rN's target as pr (R(16)), run it through the router, and
 * require control to come back at the jsr's return address. */
static int call(vf3_matrix_state *s, const vf3_ram_map *ram,
                uint32_t target, uint32_t return_pc)
{
    R(16) = return_pc;
    return vf3_matrix_family(target, s, ram) &&
           (s->pc & 0x1fffffffu) == (return_pc & 0x1fffffffu);
}

int vf3_scene_clear_c(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    /* mov.l @(disp,pc),r2  ->  r2 = pool[0x0c035d64] */
    R(2) = READ(0x0c035d64u, 4);
    /* sts.l pr,@-r15 */
    WRITE(R(15) - 4u, R(16), 4); R(15) -= 4u;
    /* mov.l @r2,r3 ; tst r3,r3 ; bt 0x0c035bec  ->  branch when r3 == 0 */
    R(3) = READ(R(2), 4);
    set_t(s, R(3) == 0);
    if (!(R(17) & 1u)) {                 /* the r3 != 0 body */
        /* mov.l @(disp,pc),r1 ; mov.l @r1,r3 ; mov.l @(20,r3),r0 ; jsr @r0 */
        R(1) = READ(0x0c035d60u, 4);
        R(3) = READ(R(1), 4);
        R(0) = READ(R(3) + 20u, 4);
        if (!call(s, ram, R(0), 0x0c035bdau)) return 0;
        /* mov.l @(disp,pc),r3 ; mov.l @(disp,pc),r4 ; jsr @r3 */
        R(3) = READ(0x0c035d74u, 4);
        R(4) = READ(0x0c035d68u, 4);
        if (!call(s, ram, R(3), 0x0c035be2u)) return 0;
        /* mov.l @(disp,pc),r2 ; mov #0,r4 ; mov.l r4,@r2 ; mov.l @(disp,pc),r3 ;
         * mov.l r4,@r3 */
        R(2) = READ(0x0c035d64u, 4);
        R(4) = 0;
        WRITE(R(2), R(4), 4);
        R(3) = READ(0x0c035d60u, 4);
        WRITE(R(3), R(4), 4);
    }
    /* lds.l @r15+,pr ; rts */
    R(16) = READ(R(15), 4); R(15) += 4u;
    s->pc = R(16);
    return 1;
}

#undef R
#undef READ
#undef WRITE
