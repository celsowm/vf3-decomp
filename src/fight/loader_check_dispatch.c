/* SH-4 0x8C034A20 increments the loader's counter and checks its busy word.
 * The branch to 0x8C035238 shares the caller's PR. */
#include "fight/readable.h"

#define R(n) s->v[(n)]
#define COUNTER_POOL 0x0c034a5cu
#define OBJECT_POOL 0x0c034a48u
#define DISPATCH_TARGET 0x0c035238u

int vf3_loader_check_dispatch_entry(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    R(3) = vf3_mem_u32(ram, COUNTER_POOL);
    R(2) = vf3_mem_u32(ram, R(3)) + 1u;
    vf3_mem_set_u32(ram, R(3), R(2));

    R(3) = vf3_mem_u32(ram, OBJECT_POOL);
    R(0) = vf3_mem_u32(ram, R(3));
    R(0) = vf3_mem_u32(ram, R(0) + 36u);
    const int ready = R(0) == 1u;
    R(17) = (R(17) & ~1u) | ready;
    if (ready) {
        s->pc = R(16);
        return ram->oob == 0;
    }

    return vf3_matrix_family(DISPATCH_TARGET, s, ram);
}
