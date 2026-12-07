#include <stdio.h>

#include "fight/matrix_family.h"

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

int main(void)
{
    const uint32_t source = 0x0c200000u;
    uint8_t bytes[] = { 0x01, 0x00, 0x00, 0x60 };
    const vf3_ram_win win = { bytes, source, sizeof bytes };
    vf3_ram_map ram = { .wins = &win, .n = 1 };
    vf3_matrix_state s = {0};

    CHECK(vf3_sh4_ldc_sr(&s, 0x200000e1u));
    CHECK(s.v[17] == 0x200000e1u); /* RB alone does not select the privileged bank. */
    CHECK(!vf3_sh4_ldc_sr(&s, 0x600000e1u));
    CHECK(s.v[17] == 0x200000e1u);

    s.bank_known = 1;
    s.v[0] = source;
    s.bank[0] = 0x12345678u;
    s.budget = 2; /* The adapter charges one step at dispatch and one for LDC.L. */
    CHECK(!vf3_gap_b01_adapter(0x0c010e32u, &s, &ram));
    CHECK(s.failed_pc == 0x0c010e34u && s.budget == UINT32_MAX);
    CHECK(s.v[17] == 0x60000001u);
    CHECK(s.v[0] == 0x12345678u && s.bank[0] == source + 4u);
    CHECK(ram.oob == 0);

    s.v[0] = 0x6fff7c0du;
    s.failed_pc = 0;
    s.budget = 2; /* Dispatch plus LDC; stop before the following instruction. */
    CHECK(!vf3_tickgap_adapter(0x0c06317eu, &s, &ram));
    CHECK(s.failed_pc == 0x0c063180u && s.budget == UINT32_MAX);
    CHECK(s.v[17] == 0x60000001u && s.v[0] == 0x6fff7c0du);
    CHECK(s.bank[0] == source + 4u);

    CHECK(vf3_sh4_ldc_sr(&s, 0x00000001u));
    CHECK(s.v[17] == 1u && s.v[0] == source + 4u && s.bank[0] == 0x6fff7c0du);
    puts("SH-4 SR loads and bank transitions: PASS");
    return 0;
}
