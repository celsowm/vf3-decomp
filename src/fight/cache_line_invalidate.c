/* Retail write-back/invalidate range helper at 0x0c050e8a. */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))
#define WRITE(a, v, n) vf3_matrix_write(ram, (a), (v), (n))

static int tail(vf3_matrix_state *s, const vf3_ram_map *ram,
                uint32_t return_pc)
{
    R(16) = return_pc;
    return vf3_matrix_family(0x0c050ee6u, s, ram) &&
           (s->pc & 0x1fffffffu) == (return_pc & 0x1fffffffu);
}

static int finish(vf3_matrix_state *s, const vf3_ram_map *ram,
                  uint32_t return_pc)
{
    R(16) = return_pc;
    return vf3_matrix_family(0x0c0510b0u, s, ram) &&
           (s->pc & 0x1fffffffu) == (return_pc & 0x1fffffffu);
}

static void set_t(vf3_matrix_state *s, int value)
{
    R(17) = (R(17) & ~1u) | (value != 0);
}

int vf3_cache_line_invalidate_c(vf3_matrix_state *s,
                                const vf3_ram_map *ram)
{
    const uint32_t return_pc = R(16);
    R(15) -= 36u;
    WRITE(R(15) + 32u, R(4), 4);
    WRITE(R(15) + 28u, R(5), 4);

    R(1) = READ(R(15) + 28u, 4);
    set_t(s, R(1) == 0);
    if (R(17) & 1u) return finish(s, ram, return_pc);

    R(1) = 0x10000u;
    R(0) = READ(R(15) + 28u, 4);
    set_t(s, R(0) >= R(1));
    if (R(17) & 1u)
        return tail(s, ram, return_pc); /* 0x0c050ee6 completes this frame */

    R(0) = READ(R(15) + 32u, 4);
    R(0) &= 31u;
    R(5) = READ(R(15) + 28u, 4);
    R(5) += R(0);
    R(3) = 0x1fffffe0u;
    R(4) = READ(R(15) + 32u, 4);
    R(4) &= R(3);

    do {
        R(5) += 31u;
        R(5) >>= 5;
        --R(5);             /* DEC R5 after OC.BP @R4 */
        set_t(s, R(5) == 0);
        if (R(17) & 1u) break;
        R(4) += 32u;        /* BF/S delay slot */
    } while (1);

    /* The dispatcher tail-jumps to the common stack/return epilogue. */
    R(3) = 0x0c0510b0u;
    return finish(s, ram, return_pc);
}

int vf3_cache_frame_epilogue_c(vf3_matrix_state *s,
                               const vf3_ram_map *ram)
{
    R(15) += 36u;
    s->pc = R(16);
    return ram->oob == 0;
}

#undef R
#undef READ
#undef WRITE
