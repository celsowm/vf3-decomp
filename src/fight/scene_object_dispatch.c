/* Retail virtual-method trampoline at 0x0c035c60.
 *
 * The routine loads the active scene object, returns zero when no object is
 * installed, or tail-dispatches through the method pointer at object+56. The
 * method table and active object remain guest-owned RAM state.
 */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))
#define WRITE(a, v, n) vf3_matrix_write(ram, (a), (v), (n))

int vf3_scene_object_method_dispatch_c(vf3_matrix_state *s,
                                       const vf3_ram_map *ram,
                                       uint32_t method_offset)
{
    R(15) -= 4;
    WRITE(R(15), R(14), 4);

    R(3) = READ(0x0c035d60u, 4);
    R(14) = READ(R(3), 4);
    R(17) = (R(17) & ~1u) | (R(14) == 0);
    if (R(17) & 1u) {
        R(14) = READ(R(15), 4);
        R(15) += 4;
        R(0) = 0;
        s->pc = R(16);
        return ram->oob == 0;
    }

    R(0) = READ(R(14) + method_offset, 4);
    R(14) = READ(R(15), 4);
    R(15) += 4;
    return vf3_matrix_family(R(0), s, ram);
}

int vf3_scene_object_dispatch_c(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    return vf3_scene_object_method_dispatch_c(s, ram, 56);
}

#undef R
#undef READ
#undef WRITE
