/* Retail virtual buffer-preparation method at 0x0c0431da. */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))
#define WRITE(a, v, n) vf3_matrix_write(ram, (a), (v), (n))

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
           (s->pc & 0x1fffffffu) == (return_pc & 0x1fffffffu);
}

static void set_t(vf3_matrix_state *s, int value)
{
    R(17) = (R(17) & ~1u) | (value != 0);
}

int vf3_scene_object_buffer_prepare_c(vf3_matrix_state *s,
                                      const vf3_ram_map *ram)
{
    push(s, ram, R(14));
    R(3) = 0;
    push(s, ram, R(13));
    R(0) = R(7);
    push(s, ram, R(12));
    R(12) = R(5) << 11;
    push(s, ram, R(11));
    R(14) = R(6);
    push(s, ram, R(16));
    R(15) -= 16;
    R(13) = R(15);
    WRITE(R(13), R(4), 4);
    WRITE(R(13) + 4u, R(5), 4);
    R(4) = R(13);
    WRITE(R(13) + 12u, R(3), 4);
    R(4) += 8u; /* bf/s delay slot at 0x043202 */

    set_t(s, R(0) == 1u);
    if (R(17) & 1u) {
        R(5) = R(12);
        R(11) = 17;
        WRITE(R(4), R(14), 4);
        R(4) = R(14); /* jsr delay slot at 0x04320e */
        if (!call(s, ram, 0x0c050e8au, 0x0c043210u)) return 0;
    } else {
        set_t(s, R(7) == 0);
        if (!(R(17) & 1u)) {
            R(0) = (uint32_t)-18;
            goto epilogue;
        }
        R(2) = 0xa0000000u | R(14);
        R(11) = 16;
        WRITE(R(4), R(2), 4);
    }

    R(2) = 0x0c04308cu;
    R(5) = R(13);
    R(4) = R(11); /* jsr delay slot at 0x04322c */
    if (!call(s, ram, R(2), 0x0c04322eu)) return 0;
    R(13) = R(0);
    set_t(s, R(13) == 0);
    if (R(17) & 1u) goto return_resolved;

    R(3) = (uint32_t)-28;
    R(0) = R(14);
    R(0) = (uint32_t)((int32_t)R(0) >> 28);
    R(0) &= 15u;
    set_t(s, R(0) == 10u);
    if (R(17) & 1u) goto return_resolved;

    R(3) = 31;
    set_t(s, (R(14) & R(3)) == 0);
    if (!(R(17) & 1u)) {
        R(3) = 0x0c050c60u;
        R(5) = R(12);
        R(4) = R(14); /* jsr delay slot at 0x04324c */
        if (!call(s, ram, R(3), 0x0c04324eu)) return 0;
    } else {
        R(3) = 0x0c050e8au;
        R(5) = R(12);
        R(4) = R(14); /* jsr delay slot at 0x043258 */
        if (!call(s, ram, R(3), 0x0c04325au)) return 0;
    }

return_resolved:
    R(0) = R(13);
epilogue:
    R(15) += 16;
    R(16) = pop(s, ram);
    R(11) = pop(s, ram);
    R(12) = pop(s, ram);
    R(13) = pop(s, ram);
    s->pc = R(16);
    R(14) = pop(s, ram); /* rts delay slot */
    return ram->oob == 0;
}

#undef R
#undef READ
#undef WRITE
