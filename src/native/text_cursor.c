/* text_cursor.c - SH-4 0x8C0C1754, the string/cursor walk, natively.
 *
 * r4 = text object, r5 = packed cursor (column in bits 1-6, row in bits
 * 7-12), r6 = string, r7 = control-character flag.  With the flag set,
 * backspace, tab, newline, carriage return and backslash are handled here;
 * every other character goes to the glyph routine (0x8C0C13C4) as an explicit
 * callback.  The eight saved registers and pr are pushed and popped.  The
 * return packs the final cursor in r0.
 *
 * See docs/re/native_text_cursor.md. */
#include "text_cursor.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))

#define CONT_GLYPH 0x0c0c17f8u
#define MASK 0x3fu
#define BACKSPACE 8u
#define TAB 9u
#define NEWLINE 10u
#define RETURN 13u
#define BACKSLASH 92u

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_text_cursor(vf3_native_aim *a, vf3_native_text_glyph glyph)
{
    const uint32_t sp = R(15), pr0 = a->pr;
    const uint32_t obj = R(4), flag = R(7), f = sp - 32u;
    const uint32_t saved[8] = { R(14), R(13), R(12), R(11),
                                R(10), R(9), R(8), pr0 };

    for (unsigned i = 0; i < 8; ++i)
        vf3_aim_set_u32(a, sp - 4u * (i + 1u), saved[i]);
    R(15) = f;

    R(0) = R(5);
    set_t(a, (R(0) & 1u) != 0u);
    R(0) >>= 1;
    R(14) = MASK;
    R(14) &= R(0);                         /* the home column */
    R(3) = 0xfffffff9u;
    R(5) = (uint32_t)((int32_t)R(5) >> 7);  /* the row */
    R(13) = MASK;
    R(13) &= R(5);
    R(0) = 0x24u;
    R(8) = R(14);
    R(11) = obj;
    R(12) = R(6);                          /* the string */
    R(9) = flag;
    vf3_aim_set_u16(a, obj + 0x24u, (uint16_t)flag);

    for (;;) {
        R(2) = (uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, R(12));
        set_t(a, R(2) == 0u);
        if (R(2) == 0u) break;

        R(10) = (uint32_t)(int32_t)(int8_t)vf3_aim_u8(a, R(12));
        R(12) += 1u;
        set_t(a, R(9) == 0u);
        R(10) &= 0xffu;                    /* the branch's delay slot */
        if (R(9) == 0u) goto draw;

        R(0) = R(10);
        if (R(0) == BACKSPACE) {
            set_t(a, 1);
            R(14) = R(8);
            continue;
        }
        if (R(0) == TAB) {
            set_t(a, 1);
            R(2) = R(14);
            R(4) = 0xfffffff8u;
            R(2) &= R(4);
            R(14) = R(2);
            R(14) += 8u;
            continue;
        }
        if (R(0) == NEWLINE || R(0) == RETURN || R(0) == BACKSLASH) {
            set_t(a, R(0) == BACKSLASH);
            R(13) += 1u;
            R(14) = R(8);
            continue;
        }

    draw:
        R(0) = 0x20u;
        R(6) = R(10);
        R(3) = 7u;
        R(7) = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, R(11) + R(0));
        R(13) = (uint32_t)(int32_t)(int16_t)R(13);
        R(5) = (uint32_t)(int32_t)(int16_t)R(14);
        set_t(a, (R(5) >> 31) != 0u);
        R(5) <<= 1;
        R(13) = (uint32_t)((int32_t)R(13) << (R(3) & 31u));
        R(7) &= 0xffffu;
        R(5) |= R(13);
        a->pr = CONT_GLYPH;
        R(4) = R(11);                      /* the jsr delay slot */
        if (!glyph || !glyph(a)) return 0;

        R(3) = 0xfffffff9u;
        R(5) = R(0);
        R(5) = (uint32_t)((int32_t)R(5) >> 7);
        R(13) = MASK;
        set_t(a, (R(0) & 1u) != 0u);
        R(0) >>= 1;
        R(14) = MASK;
        R(13) &= R(5);
        R(14) &= R(0);
    }

    a->pr = RD(R(15)); R(15) += 4u;
    R(13) = (uint32_t)(int32_t)(int16_t)R(13);
    R(5) = (uint32_t)(int32_t)(int16_t)R(14);
    R(8) = RD(R(15)); R(15) += 4u;
    R(9) = RD(R(15)); R(15) += 4u;
    R(3) = 7u;
    R(13) = (uint32_t)((int32_t)R(13) << (R(3) & 31u));
    R(10) = RD(R(15)); R(15) += 4u;
    set_t(a, (R(5) >> 31) != 0u);
    R(5) <<= 1;
    R(5) |= R(13);
    R(11) = RD(R(15)); R(15) += 4u;
    R(0) = R(5);
    R(12) = RD(R(15)); R(15) += 4u;
    R(13) = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
