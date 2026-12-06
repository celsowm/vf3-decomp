/* Readable mirror of the retail scene-object record enumerator at 0x0c04379c. */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))
#define WRITE(a, v, n) vf3_matrix_write(ram, (a), (v), (n))

static int enumerate_call(vf3_matrix_state *s, const vf3_ram_map *ram,
                          uint32_t target, uint32_t return_pc)
{
    R(16) = return_pc;
    R(4) = R(11);
    return vf3_matrix_family(target, s, ram);
}

int vf3_scene_object_enumerate_c(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    R(15) -= 4; WRITE(R(15), R(14), 4);
    R(14) = R(5);
    R(15) -= 4; WRITE(R(15), R(13), 4);
    R(14) += 16;
    R(15) -= 4; WRITE(R(15), R(12), 4);
    R(15) -= 4; WRITE(R(15), R(11), 4);
    R(11) = R(4);
    R(15) -= 4; WRITE(R(15), R(10), 4);
    R(15) -= 4; WRITE(R(15), R(9), 4);
    R(15) -= 4; WRITE(R(15), R(16), 4);
    R(15) -= 4;
    WRITE(R(15), R(6), 4);
    R(10) = READ(R(5), 4);

    if (!enumerate_call(s, ram, 0x0c04360au, 0x0c0437bau)) return 0;
    R(17) = (R(17) & ~1u) | ((int32_t)R(10) > 0);
    R(9) = R(0);
    R(13) = 0;
    if (R(17) & 1u) {
        do {
            R(0) = (uint32_t)(int32_t)(int8_t)READ(R(14) + 9, 1);
            R(3) = R(9) & 0xffu;
            R(0) &= 0xffu;
            R(17) = (R(17) & ~1u) | (R(0) == R(3));
            if (R(17) & 1u) {
                R(0) = READ(R(15), 4);
                R(12) = R(13);
                R(12) += 1;
                if (R(0) == 1u) {
                    R(5) = R(14) + 10;
                    if (!enumerate_call(s, ram, 0x0c04356eu,
                                        0x0c0437deu)) return 0;
                } else {
                    R(5) = R(14) + 10;
                    if (!enumerate_call(s, ram, 0x0c043592u,
                                        0x0c0437eeu)) return 0;
                }
                R(17) = (R(17) & ~1u) | (R(0) == 1u);
                if (R(17) & 1u) {
                    R(0) = R(12);
                    goto done;
                }
            }
            ++R(13);
            R(14) += 0x2c;
        } while ((int32_t)R(13) < (int32_t)R(10));
    }
    R(0) = 0;

done:
    R(15) += 4;
    R(16) = READ(R(15), 4); R(15) += 4;
    R(9) = READ(R(15), 4); R(15) += 4;
    R(10) = READ(R(15), 4); R(15) += 4;
    R(11) = READ(R(15), 4); R(15) += 4;
    R(12) = READ(R(15), 4); R(15) += 4;
    R(13) = READ(R(15), 4); R(15) += 4;
    R(14) = READ(R(15), 4); R(15) += 4;
    s->pc = R(16);
    return ram->oob == 0;
}

#undef R
#undef READ
#undef WRITE
