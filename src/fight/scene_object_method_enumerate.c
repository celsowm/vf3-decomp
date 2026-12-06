/* Retail scene-object method at 0x0c03513a. */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))
#define WRITE(a, v, n) vf3_matrix_write(ram, (a), (v), (n))

static void set_t(vf3_matrix_state *s, int value)
{
    R(17) = (R(17) & ~1u) | (value != 0);
}

static void push(vf3_matrix_state *s, const vf3_ram_map *ram, uint32_t value)
{
    R(15) -= 4;
    WRITE(R(15), value, 4);
}

static uint32_t pop(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    const uint32_t value = READ(R(15), 4);
    R(15) += 4;
    return value;
}

static int call(vf3_matrix_state *s, const vf3_ram_map *ram,
                uint32_t target, uint32_t return_pc)
{
    R(16) = return_pc;
    return vf3_matrix_family(target, s, ram) &&
           (s->pc & 0x1FFFFFFFu) == (return_pc & 0x1FFFFFFFu);
}

int vf3_scene_object_method_enumerate_c(vf3_matrix_state *s,
                                        const vf3_ram_map *ram)
{
    const uint32_t method24 = 0x0c035b32u;
    push(s, ram, R(14));
    push(s, ram, R(13));
    R(13) = R(5);
    push(s, ram, R(12));
    set_t(s, R(13) == 0);
    push(s, ram, R(11));
    push(s, ram, R(10));
    push(s, ram, R(16));
    R(6) = 0;

    if (R(17) & 1u) {
        R(3) = READ(0x0c0351C8u, 4);
        R(13) = READ(R(3), 4);
        R(13) = READ(R(13) + 24u, 4);
    }

    R(2) = READ(0x0c0351CCu, 4);
    R(5) = R(13);
    if (!call(s, ram, R(2), 0x0c03515Au)) return 0;

    R(12) = READ(0x0c0351D0u, 4);
    R(5) = R(0);
    set_t(s, R(5) == 0);
    if (R(17) & 1u) {
        R(4) = (uint32_t)-8;
        if (!call(s, ram, method24, 0x0c0351B0u)) return 0;
        goto finish;
    }

    R(2) = READ(0x0c0351C8u, 4);
    R(7) = R(5) - 1u;
    R(11) = 0x96u;
    R(3) = 44u;
    R(6) = READ(R(2), 4);
    R(1) = READ(R(6), 4);
    R(4) = 0;
    R(10) = READ(0x0c0351D4u, 4);
    R(14) = READ(R(6) + 48u, 4);
    set_t(s, (int32_t)R(1) > 0);
    R(19) = (R(5) - 1u) * R(3); /* MUL.L writes MACL; LDS MACL,R7 is the delay slot. */
    R(7) = R(19);
    if (!(R(17) & 1u)) {
        R(4) = (uint32_t)-9;
        if (!call(s, ram, method24, 0x0c0351B0u)) return 0;
        goto finish;
    }

    for (;;) {
        R(0) = 72;
        R(3) = READ(R(14) + R(0), 2);
        set_t(s, R(3) == 0);
        if (R(17) & 1u) {
            R(13) += 16u + R(7);
            R(6) = READ(R(13), 4);
            R(7) = READ(R(13) + 4u, 4);
            R(6) += R(11);
            R(4) = R(14);
            if (!call(s, ram, 0x0c035BF2u, 0x0c035198u)) return 0;
            R(4) = 0;
            if (!call(s, ram, method24, 0x0c0351A0u)) return 0;
            /* The retail BRA at 0x03519c skips mov #0,r0 at 0x0351b0;
             * its delay slot returns the current object pointer in R0. */
            R(0) = R(14);
            goto epilogue;
        }

        R(3) = READ(R(6), 4);
        ++R(4);
        set_t(s, R(4) >= R(3));
        R(14) += 80u; /* bf/s delay slot */
        if (!(R(17) & 1u)) continue;
        R(4) = (uint32_t)-9;
        if (!call(s, ram, method24, 0x0c0351B0u)) return 0;
        break;
    }

finish:
    R(0) = 0;
epilogue:
    R(16) = pop(s, ram);
    R(10) = pop(s, ram);
    R(11) = pop(s, ram);
    R(12) = pop(s, ram);
    R(13) = pop(s, ram);
    R(14) = pop(s, ram);
    s->pc = R(16);
    return ram->oob == 0;
}

#undef R
#undef READ
#undef WRITE
