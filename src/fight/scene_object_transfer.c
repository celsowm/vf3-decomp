/* Retail scene-object transfer method at 0x0c0357bc. */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))
#define WRITE(a, v, n) vf3_matrix_write(ram, (a), (v), (n))

static void push(vf3_matrix_state *s, const vf3_ram_map *ram, uint32_t value)
{
    R(15) -= 4;
    WRITE(R(15), value, 4);
}

static uint32_t pop(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    const uint32_t value = READ(R(15), 4);
    R(15) += 4;
    return value;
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

int vf3_scene_object_transfer_c(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    push(s, ram, R(14));
    R(14) = R(4);
    push(s, ram, R(13));
    push(s, ram, R(12));
    push(s, ram, R(11));
    push(s, ram, R(10));
    push(s, ram, R(16));
    R(13) = R(5);

    if (!R(14)) {
        R(0) = (uint32_t)-10;
        goto finish;
    }
    R(0) = 72;
    R(2) = READ(R(0) + R(14), 2);
    set_t(s, R(2) != 0);
    if (!(R(17) & 1u)) {
        R(0) = (uint32_t)-10;
        goto finish;
    }

    R(2) = READ(R(14), 4);
    R(3) = READ(R(2) + 40u, 4);
    set_t(s, R(3) == 0);
    if (!(R(17) & 1u)) {
        R(0) = 0;
        goto finish;
    }

    R(3) = 31;
    set_t(s, (R(6) & R(3)) == 0);
    if (!(R(17) & 1u)) {
        R(0) = (uint32_t)-14;
        goto finish;
    }

    R(10) = READ(R(14) + 20u, 4);
    R(11) = 1;
    R(4) = READ(R(14) + 8u, 4);
    R(3) = READ(R(14) + 16u, 4);
    R(10) += R(4);
    R(4) += R(3);
    set_t(s, (int32_t)R(10) >= (int32_t)R(4));
    R(12) = 0; /* branch delay slot at 0x035802 */
    if (R(17) & 1u) {
        WRITE(R(14) + 24u, R(12), 4);
        goto return_count;
    }

    R(3) = R(13) + R(10);
    set_t(s, (int32_t)R(3) > (int32_t)R(4));
    if (!(R(17) & 1u)) {
        R(13) = R(4);
        R(13) -= R(10);
    }

    set_t(s, R(13) == 0);
    if (R(17) & 1u) {
        R(0) = 76;
        WRITE(R(14) + 24u, R(12), 4);
        WRITE(R(14) + R(0), R(11), 2); /* branch delay store at 0x03581c */
        R(0) = R(13);                  /* branch delay return at 0x035858 */
        goto epilogue;
    }

    R(2) = READ(R(14), 4);
    WRITE(R(2) + 36u, R(11), 4);
    R(2) = READ(R(14), 4);
    R(0) = 74;
    R(7) = READ(R(14) + R(0), 2);
    R(5) = R(13);
    R(3) = READ(R(2) + 20u, 4);
    R(1) = READ(R(3) + 4u, 4);
    R(4) = R(10); /* jsr delay slot at 0x035832 */
    if (!call(s, ram, R(1), 0x0c035834u)) return 0;

    R(4) = R(0);
    set_t(s, R(4) == 0);
    if (R(17) & 1u) {
        R(2) = READ(R(14), 4);
        WRITE(R(2) + 36u, R(12), 4);
        goto return_count;
    }

    R(2) = READ(R(14), 4);
    WRITE(R(2) + 40u, R(14), 4);
    R(3) = 2;
    WRITE(R(14) + 60u, R(4), 4);
    R(0) = 76;
    WRITE(R(14) + 28u, R(13), 4);
    WRITE(R(14) + R(0), R(3), 2);
    R(0) = 70;
    WRITE(R(14) + R(0), R(11), 2);
    R(0) = 68;
    WRITE(R(14) + R(0), R(11), 2);
    WRITE(R(14) + 24u, R(12), 4);
    R(3) = READ(R(14), 4);
    WRITE(R(3) + 36u, R(12), 4);
    R(0) = R(13); /* branch delay slot at 0x035858 */
    goto epilogue;

return_count:
    R(0) = 76;
    WRITE(R(14) + R(0), R(11), 2);
    R(0) = R(12); /* branch delay slot at 0x035862 */
    goto epilogue;

finish:
    /* The common early-return branch reaches 0x035864 without another store. */
epilogue:
    R(16) = pop(s, ram);
    R(10) = pop(s, ram);
    R(11) = pop(s, ram);
    R(12) = pop(s, ram);
    R(13) = pop(s, ram);
    R(14) = pop(s, ram);
    s->pc = R(16);
    return ram->oob == 0;
}

#undef R
#undef READ
#undef WRITE
