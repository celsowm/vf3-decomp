/* Retail singleton setter at 0x0c034848. */
#include "fight/matrix_family.h"

int vf3_scene_object_current_set_c(vf3_matrix_state *s,
                                   const vf3_ram_map *ram)
{
    s->v[2] = vf3_matrix_read(ram, 0x0c034a48u, 4);
    s->v[3] = vf3_matrix_read(ram, s->v[2], 4);
    vf3_matrix_write(ram, s->v[3] + 28u, s->v[4], 4);
    s->v[0] = 1;
    s->pc = s->v[16];
    return ram->oob == 0;
}
