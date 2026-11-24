/* byte_sink.c - SH-4 0x8C04B952, the output-descriptor byte run, natively.
 *
 * r4 = source bytes, r5 = count, r6 = descriptor.  The descriptor carries
 * +0 mode, +4 destination/context, +8 running total and +12 per-byte sink.
 * Mode 1 copies the whole run with one callback (0x8C043018) and advances the
 * destination and total by the count.  Any other mode with a positive count
 * calls the per-byte sink with a sign-extended byte, advancing the total, and
 * stops early on a -1 answer.  The five saved registers and pr are part of the
 * guest's RAM traffic.  Both callees are explicit callbacks.
 *
 * See docs/re/native_byte_sink.md. */
#include "byte_sink.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_COPY 0x0c04b9e0u
#define CONT_COPY 0x8c04b972u
#define CONT_SINK 0x8c04b98eu
#define MODE_BLOCK 1u
#define STOP 0xffffffffu

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_byte_sink(vf3_native_aim *a,
                         vf3_native_byte_sink_block block,
                         vf3_native_byte_sink_byte sink)
{
    const uint32_t sp = R(15), pr0 = a->pr;
    const uint32_t desc = R(6);
    const uint32_t src = R(4);
    const uint32_t count = R(5);

    WR(sp - 4u, R(14));
    WR(sp - 8u, R(13));
    WR(sp - 12u, R(12));
    WR(sp - 16u, R(11));
    WR(sp - 20u, pr0);
    R(14) = desc;
    R(11) = src;
    R(15) = sp - 20u;
    R(13) = count;

    R(0) = RD(desc);
    set_t(a, R(0) == MODE_BLOCK);
    if (R(0) == MODE_BLOCK) {
        R(2) = RD(G_COPY);
        R(6) = R(13);
        R(5) = R(11);
        R(4) = RD(desc + 4u);              /* the jsr delay slot */
        a->pr = CONT_COPY;
        if (!block || !block(a, R(4), R(5), R(6))) return 0;
        R(3) = RD(desc + 4u);
        R(3) += R(13);
        WR(desc + 4u, R(3));
        R(2) = RD(desc + 8u);
        R(2) += R(13);
        WR(desc + 8u, R(2));
        goto epilogue;
    }

    set_t(a, (int32_t)R(13) > 0);
    R(12) = 0u;                            /* the branch's delay slot */
    if ((int32_t)R(13) <= 0) goto epilogue;

    for (;;) {
        R(0) = RD(desc + 12u);             /* the sink routine */
        R(5) = RD(desc + 4u);              /* the context */
        R(4) = (uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, R(11));
        R(11) += 1u;                       /* the jsr delay slot */
        a->pr = CONT_SINK;
        if (!sink || !sink(a, (int32_t)R(4), R(5))) return 0;
        set_t(a, R(0) == STOP);
        if (R(0) == STOP) break;
        R(2) = RD(desc + 8u);
        R(12) += 1u;
        R(2) += 1u;
        set_t(a, (int32_t)R(12) >= (int32_t)R(13));
        WR(desc + 8u, R(2));               /* the branch's delay slot */
        if ((int32_t)R(12) >= (int32_t)R(13)) break;
    }

epilogue:
    a->pr = RD(R(15)); R(15) += 4u;
    R(11) = RD(R(15)); R(15) += 4u;
    R(12) = RD(R(15)); R(15) += 4u;
    R(13) = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
