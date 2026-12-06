/* Retail call-through thunk at 0x0c04308c. */
#include "fight/matrix_family.h"

int vf3_scene_dispatch_vector_c(vf3_matrix_state *s,
                                const vf3_ram_map *ram)
{
    s->v[6] = 0;
    s->v[7] = 0;
    s->v[0] = vf3_matrix_read(ram, 0x8c0000bcu, 4);

    const uint32_t return_pc = s->v[16];
    return vf3_matrix_family(s->v[0], s, ram) &&
           (s->pc & 0x1fffffffu) == (return_pc & 0x1fffffffu) &&
           ram->oob == 0;
}
