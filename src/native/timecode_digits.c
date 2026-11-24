/* timecode_digits.c - SH-4 0x8C0A04DC, the timecode digit splitter, natively.
 *
 * The clock source (0x8C0C66C8) answers 1/64 s units.  The fraction and the
 * whole seconds are split with four calls to the division helper (0x8C042C20)
 * into six decimal digits, which are pushed on the stack for the frame call
 * (0x8C0C1208).  r14/r13/r12, pr and MACL are saved and restored; MACL rides
 * in a->macl.  All three callees are explicit callbacks.
 *
 * See docs/re/native_timecode_digits.md. */
#include "timecode_digits.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_TIME 0x0c0a05dcu
#define G_DIV 0x0c0a05e8u
#define G_FORMAT 0x0c0a05ecu
#define G_FRAME_FN 0x0c0a05f0u
#define CONT_TIME 0x0c0a04f2u
#define CONT_DIV1 0x0c0a050eu
#define CONT_DIV2 0x0c0a0528u
#define CONT_DIV3 0x0c0a053au
#define CONT_DIV4 0x0c0a0550u
#define CONT_FRAME 0x0c0a057eu

static void call_time(vf3_native_aim *a, vf3_native_timecode_time time)
{
    a->pr = CONT_TIME;
    if (!time || !time(a)) return;
}

static void call_div(vf3_native_aim *a, vf3_native_timecode_div div, uint32_t cont)
{
    a->pr = cont;
    if (!div || !div(a)) return;
}

int vf3_native_timecode_digits(vf3_native_aim *a,
                               vf3_native_timecode_time time,
                               vf3_native_timecode_div div,
                               vf3_native_timecode_frame frame)
{
    const uint32_t sp0 = R(15), pr0 = a->pr;
    const uint32_t x = R(4), key = R(5);
    const uint32_t save14 = R(14), save13 = R(13), save12 = R(12);
    const uint32_t macl0 = a->macl;
    uint32_t f = sp0 - 28u;

    WR(sp0 - 4u, save14); WR(sp0 - 8u, save13);
    WR(sp0 - 12u, save12); WR(sp0 - 16u, pr0);
    WR(sp0 - 20u, macl0);
    R(15) = f;
    WR(f, x); WR(f + 4u, key);

    /* clock source */
    R(4) = key;
    R(3) = RD(G_TIME);
    call_time(a, time);

    R(14) = 63u;
    R(4) = R(0);
    R(14) &= R(4);
    R(2) = 100u;
    a->macl = R(2) * R(14);
    R(3) = 0xfffffffau;
    R(5) = 10u;
    R(7) = 60u;
    R(14) = a->macl;
    R(14) = (uint32_t)((int32_t)R(14) >> 6);

    /* centis / 10 */
    R(3) = RD(G_DIV);
    R(1) = R(14);
    R(0) = R(5);
    call_div(a, div, CONT_DIV1);
    R(1) = R(0) << 2;
    R(3) = R(0);
    R(1) += R(3);
    R(12) = R(0);
    R(4) = (uint32_t)((int32_t)R(4) >> 6);
    R(1) <<= 1;
    R(14) -= R(1);

    /* whole seconds / 60 */
    R(1) = R(4);
    R(0) = R(7);
    call_div(a, div, CONT_DIV2);
    R(6) = R(0);
    R(13) = R(4);
    a->macl = R(7) * R(6);
    R(7) = a->macl;
    R(13) -= R(7);

    /* seconds / 10 */
    R(1) = R(13);
    R(0) = R(5);
    call_div(a, div, CONT_DIV3);
    R(1) = R(0) << 2;
    R(3) = R(0);
    R(1) += R(3);
    R(1) <<= 1;
    R(13) -= R(1);
    R(7) = R(0);

    /* minutes / 10 */
    R(1) = R(6);
    R(0) = R(5);
    call_div(a, div, CONT_DIV4);

    R(1) = R(0);
    R(4) = RD(f);
    R(1) <<= 2;
    f -= 4u; WR(f, R(14));
    R(3) = R(0);
    f -= 4u; WR(f, R(12));
    R(1) += R(3);
    f -= 4u; WR(f, R(13));
    R(3) = 7u;
    f -= 4u; WR(f, R(7));
    R(4) += 12u;
    R(5) = R(0);
    a->sr = (a->sr & ~1u) | ((R(1) >> 31) != 0);  /* the shld's T bit */
    R(1) <<= 1;
    R(4) <<= 7;
    R(6) -= R(1);
    f -= 4u; WR(f, R(6));
    R(1) = 46u;
    R(4) |= R(1);
    f -= 4u; WR(f, R(5));
    R(3) = RD(G_FRAME_FN);
    R(2) = RD(G_FORMAT);
    f -= 4u; WR(f, R(2));
    R(15) = f;
    a->pr = CONT_FRAME;
    if (frame && !frame(a)) return 0;

    a->macl = macl0;
    R(15) = sp0;
    a->pr = pr0;
    R(12) = save12; R(13) = save13; R(14) = save14;
    return 1;
}
