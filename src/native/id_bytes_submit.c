/* id_bytes_submit.c - SH-4 0x8C0A045C, stamp four id bytes and submit, natively.
 *
 * r4 = value, r5 = key.  A word stamper (0x8C0C66C8) answers a word that is
 * written big-endian into bytes +0x8C..+0x8F of the block at 0x0C29BCC4;
 * three byte stampers (0x8C0C66B8) then overwrite +0x8C/+0x8D/+0x8E with
 * answers for key/key+1/key+2 and +0x8F is cleared.  The four saved registers
 * and pr are pushed, the frame value is recovered, and the routine tail-
 * transfers to 0x8C0C11F4 with r4 = ((value + 12) << 7) | 28,
 * r5 = block + 0x8C and r6 = 1.  All callees are explicit callbacks.
 *
 * See docs/re/native_id_bytes_submit.md. */
#include "id_bytes_submit.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR8(addr, val) vf3_aim_set_u8(a, (addr), (uint8_t)(val))

#define G_BLOCK 0x0c0a05d8u
#define G_WORD_FN 0x0c0a05dcu
#define G_BYTE_FN 0x0c0a05e0u
#define G_TAIL_FN 0x0c0a05e4u
#define STAMP0 0x0c0a05ceu
#define STAMP1 0x0c0a05d0u
#define STAMP2 0x0c0a05d2u
#define STAMP3 0x0c0a05d4u
#define CONT_WORD 0x0c0a0472u
#define CONT_BYTE1 0x0c0a0498u
#define CONT_BYTE2 0x0c0a04a4u
#define CONT_BYTE3 0x0c0a04b0u
#define REQUEST_FLAGS 28u
#define SHIFT 7u

static uint32_t stamp(vf3_native_aim *a, uint32_t slot)
{
    return (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, slot);
}

int vf3_native_id_bytes_submit(vf3_native_aim *a,
                               vf3_native_id_word word,
                               vf3_native_id_byte byte,
                               vf3_native_id_tail tail)
{
    const uint32_t sp = R(15), pr0 = a->pr;
    const uint32_t value = R(4), key = R(5), f = sp - 20u;

    vf3_aim_set_u32(a, sp - 4u, R(14));
    vf3_aim_set_u32(a, sp - 8u, R(13));
    vf3_aim_set_u32(a, sp - 12u, R(12));
    vf3_aim_set_u32(a, sp - 16u, pr0);
    R(13) = key;
    R(15) = f;
    vf3_aim_set_u32(a, f, value);

    R(14) = RD(G_BLOCK);
    R(3) = RD(G_WORD_FN);
    a->pr = CONT_WORD;
    R(4) = key;                            /* the jsr delay slot */
    if (!word || !word(a)) return 0;

    R(2) = R(0);
    R(4) = R(0);
    R(0) = stamp(a, STAMP0);
    R(2) >>= 16; R(2) >>= 8;
    R(3) = R(4);
    WR8(R(14) + R(0), R(2));
    R(0) += 1u;
    R(3) >>= 16;
    R(2) = R(4);
    WR8(R(14) + R(0), R(3));
    R(0) += 1u;
    R(2) >>= 8;
    WR8(R(14) + R(0), R(2));
    R(0) += 1u;
    WR8(R(14) + R(0), R(4));

    R(12) = RD(G_BYTE_FN);
    a->pr = CONT_BYTE1;
    R(4) = key;
    if (!byte || !byte(a, key)) return 0;
    R(1) = stamp(a, STAMP0);
    R(4) = key;
    R(1) += R(14);
    WR8(R(1), R(0));

    a->pr = CONT_BYTE2;
    R(4) = key + 1u;
    if (!byte || !byte(a, key + 1u)) return 0;
    R(1) = stamp(a, STAMP1);
    R(4) = key;
    R(1) += R(14);
    WR8(R(1), R(0));

    a->pr = CONT_BYTE3;
    R(4) = key + 2u;
    if (!byte || !byte(a, key + 2u)) return 0;
    R(1) = stamp(a, STAMP2);
    R(3) = 0u;
    R(2) = REQUEST_FLAGS;
    R(1) += R(14);
    WR8(R(1), R(0));
    R(6) = 1u;
    R(0) = stamp(a, STAMP3);
    WR8(R(14) + R(0), R(3));

    R(5) = stamp(a, STAMP0);
    R(4) = vf3_aim_u32(a, R(15)); R(15) += 4u;
    a->pr = vf3_aim_u32(a, R(15)); R(15) += 4u;
    R(4) += 12u;
    R(1) = RD(G_TAIL_FN);
    R(3) = 7u;
    R(4) = R(4) << (R(3) & 31u);
    R(12) = vf3_aim_u32(a, R(15)); R(15) += 4u;
    R(4) |= R(2);
    R(5) += R(14);
    R(13) = vf3_aim_u32(a, R(15)); R(15) += 4u;
    R(14) = vf3_aim_u32(a, R(15)); R(15) += 4u;
    a->pr = pr0;
    if (!tail || !tail(a)) return 0;
    return 1;
}
