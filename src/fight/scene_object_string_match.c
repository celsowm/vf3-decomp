/* Retail ASCII case-insensitive string match helpers at 0x0c04356e/592. */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))

static uint32_t fold_compare_byte(vf3_matrix_state *s,
                                 const vf3_ram_map *ram,
                                 unsigned pointer_reg)
{
    uint32_t value = (uint32_t)(int32_t)(int8_t)READ(R(pointer_reg), 1);
    ++R(pointer_reg);
    R(6) = value;
    R(7) = 0x61u;
    R(0) = (uint32_t)(int32_t)(int8_t)R(6);
    R(17) = (R(17) & ~1u) | ((int32_t)R(0) >= (int32_t)R(7));
    if (R(17) & 1u) {
        R(2) = 0x7au;
        R(17) = (R(17) & ~1u) | ((int32_t)R(0) > (int32_t)R(2));
        if (!(R(17) & 1u)) R(6) -= 0x20u;
    }
    return (uint32_t)(int32_t)(int8_t)R(6);
}

static int prefix_match(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    R(3) = (uint32_t)(int32_t)(int8_t)READ(R(4), 1);
    R(17) = (R(17) & ~1u) | ((R(3) & R(3)) == 0);
    if (R(17) & 1u) {
        R(1) = (uint32_t)(int32_t)(int8_t)READ(R(5), 1);
        R(17) = (R(17) & ~1u) | ((R(1) & R(1)) == 0);
        R(0) = (R(17) & 1u) ? 1u : 0u;
        s->pc = R(16);
        return ram->oob == 0;
    }
    for (;;) {
        R(2) = (uint32_t)(int32_t)(int8_t)READ(R(5), 1);
        ++R(5);
        R(3) = (uint32_t)(int32_t)(int8_t)READ(R(4), 1);
        ++R(4);
        R(17) = (R(17) & ~1u) | (R(3) == R(2));
        if (!(R(17) & 1u)) {
            R(0) = 0;
            s->pc = R(16);
            return ram->oob == 0;
        }
        R(2) = (uint32_t)(int32_t)(int8_t)READ(R(4), 1);
        R(17) = (R(17) & ~1u) | ((R(2) & R(2)) == 0);
        if (!(R(17) & 1u)) continue;
        R(1) = (uint32_t)(int32_t)(int8_t)READ(R(5), 1);
        R(17) = (R(17) & ~1u) | ((R(1) & R(1)) == 0);
        R(0) = (R(17) & 1u) ? 1u : 0u;
        s->pc = R(16);
        return ram->oob == 0;
    }
}

static int string_match(vf3_matrix_state *s, const vf3_ram_map *ram,
                        uint32_t entry)
{
    if (entry == 0x0c04356eu) return prefix_match(s, ram);
    {
        R(2) = (uint32_t)(int32_t)(int8_t)READ(R(4), 1);
        R(17) = (R(17) & ~1u) | ((R(2) & R(2)) == 0);
        if (R(17) & 1u) {
            R(1) = (uint32_t)(int32_t)(int8_t)READ(R(5), 1);
            R(17) = (R(17) & ~1u) | ((R(1) & R(1)) == 0);
            R(0) = (R(17) & 1u) ? 1u : 0u;
            s->pc = R(16);
            return ram->oob == 0;
        }
    }

    for (;;) {
        R(1) = fold_compare_byte(s, ram, 4);
        R(6) = (uint32_t)(int32_t)(int8_t)READ(R(5), 1);
        ++R(5);
        R(0) = (uint32_t)(int32_t)(int8_t)R(6);
        R(17) = (R(17) & ~1u) | ((int32_t)R(0) >= 0x61);
        if (R(17) & 1u) {
            R(2) = 0x7au;
            R(17) = (R(17) & ~1u) | ((int32_t)R(0) > (int32_t)R(2));
            if (!(R(17) & 1u)) R(6) -= 0x20u;
        }
        R(7) = (uint32_t)(int32_t)(int8_t)R(6);
        R(1) = (uint32_t)(int32_t)(int8_t)R(1);
        R(17) = (R(17) & ~1u) | (R(1) == R(7));
        if (!(R(17) & 1u)) {
            R(0) = 0;
            s->pc = R(16);
            return ram->oob == 0;
        }
        R(2) = (uint32_t)(int32_t)(int8_t)READ(R(4), 1);
        R(17) = (R(17) & ~1u) | ((R(2) & R(2)) == 0);
        if (R(17) & 1u) {
            R(1) = (uint32_t)(int32_t)(int8_t)READ(R(5), 1);
            R(17) = (R(17) & ~1u) | ((R(1) & R(1)) == 0);
            R(0) = (R(17) & 1u) ? 1u : 0u;
            s->pc = R(16);
            return ram->oob == 0;
        }
    }
}

int vf3_scene_object_string_match_c(vf3_matrix_state *s,
                                    const vf3_ram_map *ram,
                                    uint32_t entry)
{
    return string_match(s, ram, entry);
}

#undef R
#undef READ
