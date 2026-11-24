/* queue_flush.c - SH-4 0x8C03FFD0, the queue prime and staged submit, natively.
 *
 * The entry primes the queue (0x8C03D260) and falls into the shared body at
 * 0x8C040010: a negative first word or a zero pointer at +24 means nothing is
 * staged and it returns.  Otherwise two store-queue control addresses get 12,
 * three staging steps run, a job record is filled from the index/table pair
 * and submitted, and the routine tail-transfers to the closing pass.  Every
 * callee is an explicit callback.  The control "device" addresses are read
 * from the literal pool, as in the guest.
 *
 * See docs/re/native_queue_flush.md. */
#include "queue_flush.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_PRIME 0x0c040080u
#define G_CTRL0 0x0c040088u
#define G_CTRL1 0x0c04008cu
#define G_STEP1 0x0c040090u
#define G_STEP2 0x0c040098u
#define G_STEP2_ARG 0x0c040094u
#define G_STEP3 0x0c0400a0u
#define G_STEP3_ARG 0x0c04009cu
#define G_JOB 0x0c0400a4u
#define G_JOB_INDEX 0x0c0400a8u
#define G_JOB_TABLE 0x0c0400acu
#define G_SUBMIT_DST 0x0c0400b0u
#define G_SUBMIT_VALUE 0x0c0400b4u
#define G_SUBMIT_FN 0x0c0400b8u
#define G_TAIL 0x0c0400bcu
#define CTRL_VALUE 12u

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_queue_flush(vf3_native_aim *a,
                           vf3_native_queue_flush_cb prime,
                           vf3_native_queue_flush_cb step1,
                           vf3_native_queue_flush_cb step2,
                           vf3_native_queue_flush_cb step3,
                           vf3_native_queue_flush_cb submit,
                           vf3_native_queue_flush_cb tail)
{
    const uint32_t sp = R(15), pr0 = a->pr;
    const uint32_t obj = R(4), key = R(5), f = sp - 8u;

    WR(sp - 4u, pr0);
    R(15) = f;
    WR(f, obj);
    R(3) = RD(G_PRIME);
    a->pr = 0x0c03ffdeu;
    if (!prime || !prime(a)) return 0;
    R(4) = RD(R(15)); R(15) += 4u;
    a->pr = RD(R(15)); R(15) += 4u;

    /* the shared body at 0x8C040010 resets r15 to its own frame */
    R(15) = f;
    WR(sp - 4u, R(14));
    R(14) = R(4);
    R(3) = RD(R(14));
    WR(sp - 8u, a->pr);
    set_t(a, (int32_t)R(3) >= 0);
    if ((int32_t)R(3) < 0) goto leave;

    R(1) = RD(R(14) + 24u);
    set_t(a, R(1) == 0u);
    if (R(1) == 0u) goto leave;

    WR(RD(G_CTRL0), CTRL_VALUE);
    WR(RD(G_CTRL1), CTRL_VALUE);

    a->pr = 0x0c040032u;
    R(4) = 0u;
    if (!step1 || !step1(a)) return 0;
    R(3) = RD(G_STEP2);
    R(4) = RD(G_STEP2_ARG);
    a->pr = 0x0c04003au;
    if (!step2 || !step2(a)) return 0;
    R(2) = RD(G_STEP3);
    R(4) = RD(G_STEP3_ARG);
    a->pr = 0x0c040042u;
    if (!step3 || !step3(a)) return 0;

    R(1) = RD(G_JOB_INDEX);
    R(0) = RD(G_JOB_TABLE);
    R(2) = RD(R(1));
    R(3) = RD(G_JOB);
    R(2) <<= 2;
    R(2) = RD(R(2) + R(0));
    WR(R(3), R(2));
    R(2) = 0u;
    R(3) += 4u;
    WR(R(3), R(2));
    R(2) = RD(G_SUBMIT_VALUE);
    R(1) = RD(G_SUBMIT_DST);
    WR(R(1), R(2));
    R(2) = RD(G_SUBMIT_FN);
    R(5) = RD(G_JOB);
    a->pr = 0x0c040064u;
    R(4) = R(14);
    if (!submit || !submit(a)) return 0;

    a->pr = RD(R(15)); R(15) += 4u;
    R(3) = RD(G_TAIL);
    R(4) = 1u;
    R(14) = RD(R(15)); R(15) += 4u;
    a->pr = pr0;
    if (!tail || !tail(a)) return 0;
    return 1;

leave:
    a->pr = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
