/* Retail SH-4 cache range worker at 0x0c050ee6.
 *
 * The host keeps instruction/data memory coherent, so OC.BP has no cache
 * state to invalidate.  The range scans and their register effects still
 * follow the retail cache-tag loops; tag-array reads go through the machine's
 * device map. */
#include "fight/matrix_family.h"

#define R(n) s->v[(n)]
#define READ(a, n) vf3_matrix_read(ram, (a), (n))
#define WRITE(a, v, n) vf3_matrix_write(ram, (a), (v), (n))

static void set_t(vf3_matrix_state *s, int value)
{
    R(17) = (R(17) & ~1u) | (value != 0);
}

static void push(vf3_matrix_state *s, const vf3_ram_map *ram, unsigned reg)
{
    R(15) -= 4u;
    WRITE(R(15), R(reg), 4);
}

static void pop(vf3_matrix_state *s, const vf3_ram_map *ram, unsigned reg)
{
    R(reg) = READ(R(15), 4);
    R(15) += 4u;
}

static uint32_t cache_tag(vf3_matrix_state *s, const vf3_ram_map *ram,
                          uint32_t index)
{
    R(1) = index;
    R(1) |= 0xf4000000u;
    R(1) = READ(R(1), 4);
    R(1) &= 0x1ffffc00u;
    R(1) |= index;
    return R(1);
}

static int cache_line_in_range(vf3_matrix_state *s, uint32_t address)
{
    set_t(s, R(4) > address);
    if (R(17) & 1u) return 0;
    set_t(s, address > R(5));
    return !(R(17) & 1u);
}

static void scan_primary_tags(vf3_matrix_state *s, const vf3_ram_map *ram,
                              uint32_t first, uint32_t last,
                              uint32_t stop_index)
{
    R(0) = first;
    R(8) = 0xf4000000u;
    R(9) = 0x1ffffc00u;
    R(10) = 0x1fffu;
    R(2) = last;
    R(3) = stop_index;
    for (;;) {
        const uint32_t tag = cache_tag(s, ram, R(0));
        (void)cache_line_in_range(s, tag); /* OC.BP is coherent-host no-op. */
        set_t(s, R(6) == 0);
        if (!(R(17) & 1u)) {
            set_t(s, R(0) == R(3));
            if (R(17) & 1u) break;
        }
        R(0) += 32u;
        set_t(s, R(2) > R(0));
        if (!(R(17) & 1u)) break;
    }
}

static void scan_mapped_tags(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    push(s, ram, 11);
    push(s, ram, 10);
    push(s, ram, 9);
    push(s, ram, 8);
    R(0) = 0x2000u;
    R(8) = 0xf4000000u;
    R(9) = 0x1ffffc00u;
    R(10) = 0x1fffu;
    R(2) = 0x4000u;
    R(3) = 0x2fe0u;
    for (;;) {
        uint32_t tag = cache_tag(s, ram, R(0));
        R(11) = R(0) & R(10);
        tag |= R(11);
        tag |= R(12);
        R(1) = tag;
        (void)cache_line_in_range(s, tag);
        set_t(s, R(6) == 0);
        if (!(R(17) & 1u)) {
            set_t(s, R(0) == R(3));
            if (R(17) & 1u) break;
        }
        R(0) += 32u;
        set_t(s, R(2) > R(0));
        if (!(R(17) & 1u)) break;
    }
    pop(s, ram, 8);
    pop(s, ram, 9);
    pop(s, ram, 10);
    pop(s, ram, 11);
}

static void scan_secondary_tags(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    push(s, ram, 11);
    push(s, ram, 10);
    push(s, ram, 9);
    push(s, ram, 8);
    R(0) = 0x2000u;
    R(8) = 0xf4000000u;
    R(9) = 0x1ffffc00u;
    R(10) = 0x1fffu;
    R(2) = 0x4000u;
    R(3) = 0x2fe0u;
    for (;;) {
        const uint32_t tag = cache_tag(s, ram, R(0));
        (void)cache_line_in_range(s, tag);
        set_t(s, R(6) == 0);
        if (!(R(17) & 1u)) {
            set_t(s, R(0) == R(3));
            if (R(17) & 1u) break;
        }
        R(0) += 32u;
        set_t(s, R(2) > R(0));
        if (!(R(17) & 1u)) break;
    }
    pop(s, ram, 8);
    pop(s, ram, 9);
    pop(s, ram, 10);
    pop(s, ram, 11);
}

static void restore_frame_sr(vf3_matrix_state *s, const vf3_ram_map *ram,
                             uint32_t frame_sp)
{
    R(0) = READ(frame_sp + 2u, 2);
    R(0) &= 0xffffu;
    R(0) &= 15u;
    R(0) <<= 4;
    R(3) = R(17);
    R(2) = 0xffffff0fu;
    R(3) &= R(2);
    R(0) |= R(3);
    R(17) = R(0);
}

int vf3_cache_range_maintenance_c(vf3_matrix_state *s,
                                  const vf3_ram_map *ram)
{
    const uint32_t return_pc = R(16);
    const uint32_t initial_sp = R(15);

    R(0) = R(17);
    R(0) >>= 4;
    R(0) &= 15u;
    WRITE(R(15) + 2u, R(0), 2);
    R(0) = R(17);
    R(3) = 0xffffff0fu; /* MOV.W sign-extends the 0xff0f literal. */
    R(0) &= R(3);
    R(0) |= 0xf0u;
    R(17) = R(0);

    R(2) = READ(initial_sp + 32u, 4);
    R(3) = 0x1fffffe0u;
    R(2) &= R(3);
    WRITE(initial_sp + 24u, R(2), 4);
    R(1) = READ(initial_sp + 28u, 4);
    R(0) = READ(initial_sp + 32u, 4);
    R(0) += R(1);
    R(0) -= 1u;
    R(3) = 0x1fffffe0u;
    R(0) &= R(3);
    WRITE(initial_sp + 20u, R(0), 4);

    R(3) = 0xff00001cu;
    R(0) = READ(R(3), 4);
    R(0) >>= 5;
    R(0) &= 1u;
    WRITE(initial_sp + 8u, R(0), 4);
    R(0) = READ(R(3), 4);
    R(2) = 0xfffffff9u;
    R(0) = (uint32_t)((int32_t)R(0) >> 7);
    R(0) &= 1u;
    WRITE(initial_sp + 4u, R(0), 4);

    R(6) = READ(initial_sp + 8u, 4);
    R(5) = READ(initial_sp + 20u, 4);
    R(4) = READ(initial_sp + 24u, 4);

    push(s, ram, 10);
    push(s, ram, 9);
    push(s, ram, 8);
    scan_primary_tags(s, ram, 0u, 0x2000u, 0x0fe0u);
    pop(s, ram, 8);
    pop(s, ram, 9);
    pop(s, ram, 10);

    R(3) = READ(initial_sp + 4u, 4);
    set_t(s, R(3) == 0);
    if (R(17) & 1u) {
        R(6) = READ(initial_sp + 8u, 4);
        R(5) = READ(initial_sp + 20u, 4);
        R(4) = READ(initial_sp + 24u, 4);
        scan_secondary_tags(s, ram);
    } else {
        R(6) = READ(initial_sp + 8u, 4);
        R(5) = READ(initial_sp + 20u, 4);
        R(4) = READ(initial_sp + 24u, 4);
        scan_mapped_tags(s, ram);
    }

    restore_frame_sr(s, ram, initial_sp);
    R(15) = initial_sp + 36u;
    s->pc = return_pc;
    return ram->oob == 0;
}

int vf3_cache_range_writeback_c(vf3_matrix_state *s,
                                const vf3_ram_map *ram)
{
    const uint32_t return_pc = R(16);
    const uint32_t entry_sp = R(15);

    R(15) -= 36u;
    const uint32_t frame_sp = R(15);
    WRITE(R(15) + 32u, R(4), 4);
    WRITE(R(15) + 28u, R(5), 4);
    R(3) = READ(R(15) + 28u, 4);
    set_t(s, R(3) == 0);
    if (R(17) & 1u) {
        R(3) = 0x0c050e84u;
        R(15) = entry_sp;
        s->pc = return_pc;
        return ram->oob == 0;
    }

    R(3) = 0x30000u;
    R(2) = READ(R(15) + 28u, 4);
    set_t(s, R(2) >= R(3));
    if (!(R(17) & 1u)) {
        R(0) = READ(R(15) + 32u, 4);
        R(0) &= 31u;
        R(5) = READ(R(15) + 28u, 4);
        R(5) += R(0);
        R(2) = 0x1fffffe0u;
        R(4) = READ(R(15) + 32u, 4);
        R(4) &= R(2);

        R(5) += 31u;
        R(5) >>= 5;
        do {
            /* Retail OC.BI invalidates one 32-byte line.  The host memory
             * model is coherent, so the instruction has no data side effect. */
            --R(5);
            set_t(s, R(5) == 0);
            R(4) += 32u; /* BF/S delay slot, including the final iteration. */
        } while (!(R(17) & 1u));

        R(3) = 0x0c050e84u;
        R(15) = entry_sp;
        s->pc = return_pc;
        return ram->oob == 0;
    }

    /* The large-range worker is the same cache-tag walk used by 0x0c050ee6,
     * with OC.BI operations and its own SR frame. */
    R(0) = R(17);
    R(0) >>= 4;
    R(0) &= 15u;
    WRITE(R(15) + 2u, R(0), 2);
    R(0) = R(17);
    R(2) = 0xffffff0fu; /* MOV.W sign-extends the retail 0xff0f literal. */
    R(0) &= R(2);
    R(0) |= 0xf0u;
    R(17) = R(0);

    R(1) = READ(frame_sp + 32u, 4);
    R(3) = 0x1fffffe0u;
    R(1) &= R(3);
    WRITE(frame_sp + 24u, R(1), 4);
    R(2) = READ(frame_sp + 28u, 4);
    R(0) = READ(frame_sp + 32u, 4);
    R(0) += R(2);
    R(0) -= 1u;
    R(3) = 0x1fffffe0u;
    R(0) &= R(3);
    WRITE(frame_sp + 20u, R(0), 4);

    R(3) = 0xff00001cu;
    R(0) = READ(R(3), 4);
    R(0) >>= 5;
    R(0) &= 1u;
    WRITE(frame_sp + 8u, R(0), 4);
    R(0) = READ(R(3), 4);
    R(2) = 0xfffffff9u;
    R(0) = (uint32_t)((int32_t)R(0) >> 7);
    R(0) &= 1u;
    WRITE(frame_sp + 4u, R(0), 4);

    R(6) = READ(frame_sp + 8u, 4);
    R(5) = READ(frame_sp + 20u, 4);
    R(4) = READ(frame_sp + 24u, 4);
    push(s, ram, 10);
    push(s, ram, 9);
    push(s, ram, 8);
    scan_primary_tags(s, ram, 0u, 0x2000u, 0x0fe0u);
    pop(s, ram, 8);
    pop(s, ram, 9);
    pop(s, ram, 10);

    R(3) = READ(frame_sp + 4u, 4);
    set_t(s, R(3) == 0);
    if (R(17) & 1u) {
        R(6) = READ(frame_sp + 8u, 4);
        R(5) = READ(frame_sp + 20u, 4);
        R(4) = READ(frame_sp + 24u, 4);
        scan_secondary_tags(s, ram);
    } else {
        R(6) = READ(frame_sp + 8u, 4);
        R(5) = READ(frame_sp + 20u, 4);
        R(4) = READ(frame_sp + 24u, 4);
        scan_mapped_tags(s, ram);
    }

    restore_frame_sr(s, ram, frame_sp);
    R(15) = entry_sp;
    s->pc = return_pc;
    return ram->oob == 0;
}

#undef R
#undef READ
#undef WRITE
