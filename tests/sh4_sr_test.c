#include <stdio.h>

#include "fight/matrix_family.h"
#include "sys/sh4_irq.h"

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

static int polls;
static uint32_t poll_pc;
static int poll_nested;
static int poll_result;

static int recording_hook(vf3_matrix_state *cpu, uint32_t resume_pc)
{
    ++polls;
    poll_pc = resume_pc;
    poll_nested = vf3_sh4_irq_poll(cpu, resume_pc);   /* the guard's verdict */
    return poll_result;
}

int main(void)
{
    const uint32_t source = 0x0c200000u;
    uint8_t bytes[] = { 0x01, 0x00, 0x00, 0x60 };
    const vf3_ram_win win = { bytes, source, sizeof bytes };
    vf3_ram_map ram = { .wins = &win, .n = 1 };
    vf3_matrix_state s = {0};

    CHECK(vf3_sh4_ldc_sr(&s, 0x200000e1u));
    CHECK(s.v[17] == 0x200000e1u); /* RB alone does not select the privileged bank. */
    CHECK(vf3_sh4_ldc_sr(&s, 0x0000001fu));   /* only the writable SR bits survive */
    CHECK(s.v[17] == 0x00000013u);
    CHECK(!vf3_sh4_ldc_sr(&s, 0x600000e1u));
    CHECK(s.v[17] == 0x00000013u);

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

    /* The reference re-evaluates interrupts after a status write (UpdateSR,
     * with the new SR and bank in place): the write that names its
     * continuation polls, the one that cannot stays local. */
    polls = 0;
    poll_pc = 0;
    poll_nested = -1;
    poll_result = 1;
    vf3_sh4_irq_poll_hook = NULL;
    CHECK(vf3_sh4_irq_poll(&s, 0x0c063180u) == 1);   /* no host: the guest runs */
    CHECK(polls == 0);
    vf3_sh4_irq_poll_hook = recording_hook;
    s.bank_known = 1;
    CHECK(vf3_sh4_ldc_sr(&s, 0x00000001u));
    CHECK(polls == 0);                               /* no continuation, no poll */
    CHECK(vf3_sh4_ldc_sr_at(&s, 0x00000001u, 0x0c063180u));
    CHECK(polls == 1 && poll_pc == 0x0c063180u);
    CHECK(poll_nested == 1);                         /* a poll inside a poll is skipped */
    CHECK(vf3_sh4_ldc_sr_at(&s, 0x60000001u, 0x0c063180u));
    CHECK(polls == 2 && s.v[17] == 0x60000001u);
    s.bank_known = 0;                                /* the write itself is refused */
    CHECK(!vf3_sh4_ldc_sr_at(&s, 0x00000001u, 0x0c063180u));
    CHECK(polls == 2 && s.v[17] == 0x60000001u);
    poll_result = 0;                                 /* the host stopped the handler */
    s.bank_known = 1;
    CHECK(!vf3_sh4_ldc_sr_at(&s, 0x00000001u, 0x0c063180u));
    CHECK(polls == 3 && s.v[17] == 0x00000001u);     /* the write still committed */

    /* The memory form names its own continuation: `ldc.l @Rn+,SR` has no
     * delay slot, so the next PC is where the guest continues.  The address
     * increment happens even when the poll stops the guest. */
    poll_result = 1;
    polls = 0;
    s.v[0] = source;
    CHECK(vf3_sh4_ldcl_sr_at(&s, &ram, 0, 0x0c010e34u));
    CHECK(polls == 1 && poll_pc == 0x0c010e34u);
    /* the load from the user bank selects the privileged one: the increment
     * stays in the bank the access used, so the swap carries it across */
    CHECK(s.v[0] == 0x6fff7c0du && s.bank[0] == source + 4u);
    CHECK(s.v[17] == 0x60000001u);
    poll_result = 0;
    polls = 0;
    s.v[0] = source;
    CHECK(!vf3_sh4_ldcl_sr_at(&s, &ram, 0, 0x0c100baau));
    CHECK(polls == 1 && poll_pc == 0x0c100baau);
    CHECK(s.v[0] == source + 4u && s.v[17] == 0x60000001u);
    polls = 0;
    s.v[0] = source;
    CHECK(vf3_sh4_ldcl_sr(&s, &ram, 0));             /* the local form does not poll */
    CHECK(polls == 0 && s.v[0] == source + 4u);

    /* The generated site carries its own continuation. */
    poll_result = 1;
    polls = 0;
    s.v[0] = source;
    s.failed_pc = 0;
    s.budget = 2;   /* dispatch plus the memory load; the next step is refused */
    CHECK(!vf3_gap_b01_adapter(0x0c010e32u, &s, &ram));
    CHECK(polls == 1 && poll_pc == 0x0c010e34u);
    CHECK(s.failed_pc == 0x0c010e34u && ram.oob == 0);
    vf3_sh4_irq_poll_hook = NULL;

    puts("SH-4 SR loads and bank transitions: PASS");
    return 0;
}
