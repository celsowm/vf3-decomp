/* Retail event-object callback at 0x0c0a7f5a. */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))
#define WRITE(a, v, n) vf3_matrix_write(ram, (a), (v), (n))

static void push(vf3_matrix_state *s, const vf3_ram_map *ram, unsigned reg)
{
    R(15) -= 4u;
    WRITE(R(15), R(reg), 4);
}

static uint32_t pop(vf3_matrix_state *s, const vf3_ram_map *ram,
                    unsigned reg)
{
    R(reg) = READ(R(15), 4);
    R(15) += 4u;
    return R(reg);
}

static int call(vf3_matrix_state *s, const vf3_ram_map *ram,
                uint32_t target, uint32_t return_pc)
{
    R(16) = return_pc;
    return vf3_matrix_family(target, s, ram) &&
           (s->pc & 0x1fffffffu) == (return_pc & 0x1fffffffu);
}

static void set_t(vf3_matrix_state *s, int value)
{
    R(17) = (R(17) & ~1u) | (value != 0);
}

int vf3_scene_event_object_callback_c(vf3_matrix_state *s,
                                      const vf3_ram_map *ram)
{
    const uint32_t entry_sp = R(15);
    push(s, ram, 14);
    push(s, ram, 13);
    push(s, ram, 12);
    push(s, ram, 11);
    R(11) = R(4);
    push(s, ram, 10);
    R(4) = 0;
    push(s, ram, 16);
    R(14) = 0;
    R(15) -= 12u;
    WRITE(R(15) + 8u, R(5), 4);

    R(3) = 0x19au;
    set_t(s, (int32_t)R(11) >= (int32_t)R(3));
    if (R(17) & 1u) {
        /* IDs at or above the retail limit take the short sentinel path. */
        R(14) = 0xbf000002u;
        goto finish;
    }

dispatch_object:
    R(0) = 0x0c1068acu;
    R(3) = R(11);
    R(3) <<= 2;
    R(2) = READ(R(0) + R(3), 4);
    WRITE(R(15) + 4u, R(2), 4);
    R(3) = 0x0c035c60u;
    R(5) = 0;
    R(4) = READ(R(15) + 4u, 4); /* JSR delay slot. */
    if (!call(s, ram, R(3), 0x0c0a7f90u)) return 0;
    R(12) = 0x0c096864u;
    R(13) = R(0);
    set_t(s, R(13) == 0);
    if (R(17) & 1u) {
        R(3) = 0x0c1068acu;
        R(4) = R(11);
        R(14) = 0xffffffffu;
        R(4) <<= 2;
        R(5) = 112u;
        R(4) += R(3);
        if (!call(s, ram, R(12), 0x0c0a7fd6u)) return 0;
        goto finish;
    }

get_object_flag:
    R(2) = 0x0c0355cau;
    R(5) = R(15);
    R(4) = R(13); /* JSR delay slot. */
    if (!call(s, ram, R(2), 0x0c0a7fc8u)) return 0;
    R(3) = READ(R(15), 4);
    set_t(s, R(3) == 0);
    if (!(R(17) & 1u)) goto prepare_transfer;

    R(4) = 0;
    R(5) = 113u;
    if (!call(s, ram, R(12), 0x0c0a7fd6u)) return 0;
    goto finish;

prepare_transfer:
    R(2) = READ(R(15), 4);
    R(3) = 0x7ffu;
    R(1) = 0xfffff800u; /* MOV.W sign-extends the retail 0xf800 literal. */
    R(2) += R(3);
    R(2) &= R(1);
    R(5) = R(2);
    R(5) >>= 11;
    WRITE(R(15), R(2), 4);
    R(6) = READ(R(15) + 8u, 4);
    R(3) = 0x0c0357bcu;
    R(4) = R(13); /* JSR delay slot. */
    if (!call(s, ram, R(3), 0x0c0a7ff6u)) return 0;
    R(4) = R(0);
    set_t(s, (int32_t)R(4) > 0);
    if (!(R(17) & 1u)) {
        R(5) = 114u;
        if (!call(s, ram, R(12), 0x0c0a8000u)) return 0;
    }

    R(3) = 0x0c03550cu;
    R(4) = R(13); /* JSR delay slot. */
    if (!call(s, ram, R(3), 0x0c0a8006u)) return 0;
    R(14) = R(0);
    set_t(s, R(14) == 0);
    if (R(17) & 1u) goto cleanup_object;

    R(3) = 10u;
    set_t(s, (int32_t)R(10) >= (int32_t)R(3));
    if (!(R(17) & 1u)) {
        R(1) = 0x0c0355a0u;
        R(10) += 1u;
        R(4) = R(13); /* JSR delay slot. */
        if (!call(s, ram, R(1), 0x0c0a801au)) return 0;
        goto dispatch_object;
    }

    R(5) = 115u;
    R(4) = R(14);
    if (!call(s, ram, R(12), 0x0c0a8024u)) return 0;

cleanup_object:
    R(2) = 0x0c0355a0u;
    R(4) = R(13); /* JSR delay slot. */
    if (!call(s, ram, R(2), 0x0c0a802au)) return 0;

finish:
    R(15) += 12u;
    R(0) = R(14);
    R(16) = pop(s, ram, 16);
    (void)pop(s, ram, 10);
    (void)pop(s, ram, 11);
    (void)pop(s, ram, 12);
    (void)pop(s, ram, 13);
    s->pc = R(16);
    (void)pop(s, ram, 14); /* RTS delay slot. */
    return R(15) == entry_sp && ram->oob == 0;
}

#undef R
#undef READ
#undef WRITE
