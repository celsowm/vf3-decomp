/* The SDL3 host's glue for the vector IRQ delivery route (src/host/irq_host.c).
 *
 * The route itself (sys/irq_route.c) is proved by tests/irq_route_test.c with
 * a stub runner; this test proves the new seam around it: arming a
 * vf3_irq_host_state builds the tick's map, installing the poll hook only when
 * a runner is bound, the poll shim refreshing the ASIC snapshot before it
 * asks the route, and disarm clearing the hook again.  The executor itself is
 * not in this build, so the delivery is a stub that plays the kernel's RTE,
 * and which is asked only for the glue's sake - the question here is whether
 * the hook points at the right thing and reaches the bound runner.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/matrix_family.h"
#include "fight/native_tick.h"
#include "host/irq_host.h"
#include "sys/guest_bus.h"
#include "sys/sh4_irq.h"
#include "sys/sh4_sr.h"

#define CHECK(expr) do { \
    if (!(expr)) { fprintf(stderr, "%d: %s\n", __LINE__, #expr); return 1; } \
} while (0)

#define ASIC_DMA_END 0x00080000u
#define SB_IML6NRM   0x005F6930u

typedef struct {
    unsigned calls;
    uint32_t pc, ssr, spc;
    vf3_ram_stop stop;
} stub;

static vf3_ram_stop stub_run(vf3_ram_cpu *cpu, const vf3_ram_bus *bus,
                             uint32_t return_pc, uint64_t instruction_limit,
                             int exception_frame, vf3_ram_report *report, void *arg)
{
    stub *s = arg;
    (void)bus; (void)return_pc; (void)instruction_limit; (void)exception_frame;
    ++s->calls;
    s->pc = cpu->pc;
    s->ssr = cpu->ssr;
    s->spc = cpu->spc;
    report->instructions = 250;
    if (s->stop == VF3_RAM_RTE) {
        const int swap = vf3_sh4_sr_bank_changes(cpu->sr, cpu->ssr);
        cpu->sr = cpu->ssr;
        cpu->pc = cpu->spc;
        if (swap) {
            for (unsigned i = 0; i < 8; ++i) {
                const uint32_t active = cpu->r[i];
                cpu->r[i] = cpu->bank[i];
                cpu->bank[i] = active;
            }
        }
    } else {
        cpu->pc = cpu->spc;
    }
    return s->stop;
}

int main(void)
{
    static uint8_t ram[0x1000000];
    memset(ram, 0, sizeof ram);
    /* The map lives in the host state; the guest kernel writes a marker into
     * RAM so the test can tell the map sees the same buffer the host hands it. */
    vf3_irq_host_state st;
    stub s;
    memset(&s, 0, sizeof s);
    s.stop = VF3_RAM_RTE;

    /* A NULL runner must not arm a route or touch the global hook. */
    vf3_sh4_irq_poll_hook = NULL;
    vf3_irq_host_arm(&st, ram, VF3_SH4_BOOT_VBR, 100, NULL, &s);
    CHECK(vf3_sh4_irq_poll_hook == NULL);
    CHECK(st.host.runner == NULL);

    /* Arming with a runner installs the shim as the poll hook. */
    vf3_irq_host_arm(&st, ram, VF3_SH4_BOOT_VBR, 4096, stub_run, &s);
    CHECK(vf3_sh4_irq_poll_hook != NULL);
    CHECK(st.host.ram == &st.map);
    CHECK(st.host.runner == stub_run);

    /* The map built by vf3_native_bus_map reaches the same RAM buffer. */
    CHECK(vf3_guest_bus_write(&st.map, 0x0C123456u, 4, 0xCAFEBABEu));
    CHECK(*(uint32_t *)(ram + (0x0C123456u - 0x0C000000u)) == 0xCAFEBABEu);

    /* A poll through the installed hook: raise a pending level-6 event and put
     * the host's snapshot on it, then let the guest's status restore (IMASK 0)
     * release it.  The shim refreshes the ASIC snapshot from the machine, so the
     * host's own asic copy does not have to be pre-seeded. */
    vf3_native_raise_asic(ASIC_DMA_END);
    CHECK(vf3_guest_bus_write(&st.map, SB_IML6NRM, 4, ASIC_DMA_END));

    vf3_matrix_state b;
    memset(&b, 0, sizeof b);
    b.bank_known = 1;
    b.budget = 1000u;
    b.v[0] = 0x60000000u;
    b.v[14] = 0xDEADBEEFu;
    b.v[15] = 0x0C200400u;
    b.v[16] = 0x0C063192u;
    b.v[17] = 0x60000000u;     /* the committed restored SR: IMASK 0 */
    b.pc = 0x0C063180u;

    const unsigned calls_before = s.calls;
    CHECK(vf3_sh4_irq_poll_hook(&b, 0x0C063180u) == 1);
    CHECK(s.calls == calls_before + 1u);      /* the bound runner was asked */
    CHECK(s.pc == VF3_SH4_INTERRUPT_VECTOR);  /* it entered at VBR+0x600 */
    CHECK(s.ssr == 0x60000000u);
    CHECK(s.spc == 0x0C063180u);
    CHECK(st.host.deliveries == 1u);
    CHECK(st.host.last.entered && st.host.last.stop == VF3_RAM_RTE);
    /* The delivery commits the status and the handler's time to the guest. */
    CHECK(b.v[17] == 0x60000000u);
    CHECK(b.pc == 0x0C063180u);               /* resume_pc: the body continues there */
    CHECK(b.budget == 1000u - 250u);          /* the handler's instructions */

    /* A second poll after the guest's acknowledgement (SB_ISTNRM, write-one-to-
     * clear) sees nothing pending and asks no runner. */
    CHECK(vf3_guest_bus_write(&st.map, 0x005F6900u, 4, ASIC_DMA_END));
    CHECK(vf3_native_asic_pending() == 0);
    const unsigned calls2 = s.calls;
    CHECK(vf3_sh4_irq_poll_hook(&b, 0x0C063180u) == 1);
    CHECK(s.calls == calls2 && st.host.deliveries == 1u);

    /* Disarming clears the hook and the route. */
    vf3_irq_host_disarm(&st);
    CHECK(vf3_sh4_irq_poll_hook == NULL);
    CHECK(st.host.runner == NULL);

    printf("vf3irqhost: ok\n");
    return 0;
}
