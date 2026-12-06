/* Retail scene-object flag/value accessor at 0x0c0355ca. */
#include "fight/matrix_family.h"

int vf3_scene_object_flag_value_c(vf3_matrix_state *s,
                                  const vf3_ram_map *ram)
{
    uint32_t object = s->v[4];
    if (!object) {
        s->v[17] |= 1u;
        s->v[0] = 0;
        s->pc = s->v[16];
        return ram->oob == 0;
    }

    s->v[0] = 72;
    s->v[3] = vf3_matrix_read(ram, object + s->v[0], 2);
    s->v[17] = (s->v[17] & ~1u) | (s->v[3] == 0);
    if (s->v[17] & 1u) {
        s->v[0] = 0;
        s->pc = s->v[16];
        return ram->oob == 0;
    }

    s->v[3] = vf3_matrix_read(ram, object + 12u, 4);
    s->v[0] = 1;
    vf3_matrix_write(ram, s->v[5], s->v[3], 4);
    s->pc = s->v[16];
    return ram->oob == 0;
}
