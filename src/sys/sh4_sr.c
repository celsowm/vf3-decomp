#include "sys/sh4_sr.h"

#define SH4_SR_MD 0x40000000u
#define SH4_SR_RB 0x20000000u

int vf3_sh4_sr_bank_changes(uint32_t before, uint32_t after)
{
    const uint32_t bank_bits = SH4_SR_MD | SH4_SR_RB;
    return ((before & bank_bits) == bank_bits) != ((after & bank_bits) == bank_bits);
}

int vf3_sh4_commit_sr(vf3_matrix_state *s, uint32_t bank_sr, uint32_t value)
{
    if (vf3_sh4_sr_bank_changes(bank_sr, value)) {
        if (!s->bank_known) return 0;
        for (unsigned i = 0; i < 8; ++i) {
            const uint32_t active = s->v[i];
            s->v[i] = s->bank[i];
            s->bank[i] = active;
        }
    }
    s->v[17] = value & VF3_SH4_SR_BITS;
    return 1;
}

int vf3_sh4_ldc_sr(vf3_matrix_state *s, uint32_t value)
{
    return vf3_sh4_commit_sr(s, s->v[17], value);
}

int vf3_sh4_ldcl_sr(vf3_matrix_state *s, const vf3_ram_map *ram, unsigned reg)
{
    const uint32_t address = s->v[reg];
    const uint32_t value = vf3_matrix_read(ram, address, 4);
    if (!s->bank_known && vf3_sh4_sr_bank_changes(s->v[17], value)) return 0;
    /* The increment belongs to the bank used for the memory access. */
    s->v[reg] = address + 4u;
    return vf3_sh4_ldc_sr(s, value);
}
