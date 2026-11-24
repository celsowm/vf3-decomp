/* task_sched.c - SH-4 0x8C09616A, the per-frame task scheduler, natively.
 *
 * It walks 27 task records, calling each enabled handler with r4 = the task
 * and stepping by the record's own stride.  The remaining count lives in RAM.
 * Every handler is an explicit callback; r14/r13/r12 and pr are saved.
 *
 * See docs/re/native_task_sched.md. */
#include "task_sched.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_COUNT 0x0c0961f0u
#define G_TABLE 0x0c0961e0u
#define SLOTS 27u

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_task_sched(vf3_native_aim *a, vf3_native_task_handler handler)
{
    const uint32_t sp = R(15), pr0 = a->pr;
    uint32_t count_ptr, task, remaining;

    WR(sp - 4u, R(14)); WR(sp - 8u, R(13));
    WR(sp - 12u, R(12)); WR(sp - 16u, pr0);
    R(15) = sp - 16u;

    R(3) = SLOTS;
    R(12) = RD(G_COUNT);
    R(13) = RD(G_TABLE);
    WR(R(12), R(3));
    R(14) = R(13);

    do {
        R(0) = RD(R(14));
        set_t(a, (R(0) & 1u) == 0u);
        if ((R(0) & 1u) != 0u) {
            R(4) = R(14);
            R(3) = RD(R(14) + 12u);
            a->pr = 0x0c096188u;
            R(4) = R(14);
            if (!handler || !handler(a)) return 0;
        }
        R(3) = RD(R(12));
        R(2) = RD(R(14) + 8u);
        R(3) -= 1u;
        R(13) += R(2);
        R(1) = R(3);
        R(2) = 0u;
        WR(R(12), R(3));
        set_t(a, R(1) > R(2));
        R(14) = R(13);
        remaining = R(1);
    } while (remaining > 0u);

    a->pr = RD(R(15)); R(15) += 4u;
    R(12) = RD(R(15)); R(15) += 4u;
    R(13) = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
