/* Retail case-folded string hash at 0x0c04360a. */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]

int vf3_scene_object_string_hash_c(vf3_matrix_state *s,
                                   const vf3_ram_map *ram)
{
    R(6) = 0xdau;
    for (;;) {
        R(5) = (uint32_t)(int32_t)(int8_t)vf3_matrix_read(ram, R(4), 1);
        ++R(4);
        R(0) = 97u;
        R(7) = (uint32_t)(int32_t)(int8_t)R(5);
        R(17) = (R(17) & ~1u) |
                ((int32_t)R(7) >= (int32_t)R(0));
        if (R(17) & 1u) {
            R(2) = 122u;
            R(17) = (R(17) & ~1u) |
                    ((int32_t)R(7) > (int32_t)R(2));
            if (!(R(17) & 1u)) R(5) -= 0x20u;
        }
        R(7) = R(5) & 0xffu;
        R(6) += R(7);

        R(3) = (uint32_t)(int32_t)(int8_t)vf3_matrix_read(ram, R(4), 1);
        R(17) = (R(17) & ~1u) | ((R(3) & R(3)) == 0);
        if (!(R(3) & 0xffu)) {
            R(6) >>= 2;
            R(0) = R(6) & 0xffu;
            s->pc = R(16);
            return ram->oob == 0;
        }
    }
}

#undef R
