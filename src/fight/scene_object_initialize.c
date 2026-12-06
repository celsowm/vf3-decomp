/* Retail scene-object initialization method beginning at 0x0c0350de. */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))
#define WRITE(a, v, n) vf3_matrix_write(ram, (a), (v), (n))

int vf3_scene_object_initialize_c(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    R(0) = 72;
    R(3) = (uint32_t)(int32_t)(int16_t)READ(R(4) + R(0), 2);
    R(17) = (R(17) & ~1u) | ((R(3) & R(3)) == 0);
    if (!(R(17) & 1u)) {
        R(0) = 0;
        s->pc = R(16);
        return ram->oob == 0;
    }

    R(2) = READ(0x0c0351c8u, 4);
    R(1) = R(7);
    R(3) = READ(R(2), 4);
    WRITE(R(4), R(3), 4);
    WRITE(R(4) + 4, R(5), 4);
    WRITE(R(4) + 8, R(6), 4);
    R(3) = (uint32_t)(int32_t)(int16_t)READ(0x0c0351c6u, 2);
    R(1) += R(3);
    R(17) = (R(17) & ~1u) | ((int32_t)R(1) >= 0);
    WRITE(R(4) + 12, R(7), 4);
    if (!(R(17) & 1u)) {
        R(0) = (uint32_t)(int32_t)(int16_t)READ(0x0c0351c6u, 2);
        R(1) += R(0);
    }
    R(0) = 0xfffffff5u;
    R(1) = (uint32_t)((int32_t)R(1) >> 11);
    WRITE(R(4) + 16, R(1), 4);
    R(1) = 1;
    R(0) = 72;
    R(5) = 0;
    WRITE(R(4) + 20, R(5), 4);
    WRITE(R(4) + R(0), R(1), 2);
    R(0) = 74;
    R(1) = READ(0x0c0351c8u, 4);
    R(2) = READ(R(1), 4);
    R(3) = READ(R(2) + 8, 4);
    WRITE(R(4) + R(0), R(3), 2);
    R(0) = 76;
    WRITE(R(4) + 36, R(5), 4);
    WRITE(R(4) + 44, R(5), 4);
    WRITE(R(4) + 52, R(5), 4);
    WRITE(R(4) + R(0), R(5), 2);
    R(0) = 70;
    WRITE(R(4) + 60, R(5), 4);
    WRITE(R(4) + 28, R(5), 4);
    WRITE(R(4) + R(0), R(5), 2);
    R(0) = 68;
    WRITE(R(4) + R(0), R(5), 2);
    R(0) = R(4);
    s->pc = R(16);
    return ram->oob == 0;
}

#undef R
#undef READ
#undef WRITE
