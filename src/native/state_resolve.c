/* state_resolve.c - native 0x8C08E68C, the fight-state resolver.
 *
 * Transcribed from the oracle-proven readable spec (src/fight/state_resolve.c)
 * into the native shape: guest registers in a->r[], the FR bank in a->fr[], SR
 * in a->sr and FPSCR in a->fpscr.  Every register write the guest makes is kept
 * (the native test compares r8..r16 and fr12..fr15, but the body's own scratch
 * traffic is preserved so the FP and frame effects match instruction for
 * instruction).
 *
 * The correction helper the body calls through the pool (0x0C08E858 / 0x0C08E90C)
 * is 0x8C09553C - the native vf3_native_rot_pair.  The pool, the two tables and
 * the records are read from RAM at run time, exactly as the guest reads them.
 *
 * FR width is four (FPSCR.SZ = 0).  The FP arithmetic goes through the same
 * FPSCR-rounded wrapper as rot_pair / state_rotate.  SR.T is the guest's branch
 * condition and is part of the contract, so the order of the tests is kept. */
#include "state_resolve.h"
#include "rot_pair.h"
#include "aim_math.h"
#include <fenv.h>
#include <stdint.h>

#define R(n) (a->r[(n)])
#define F(n) (a->fr[(n)])

#define SIGN 0x80000000u

/* the guest's literal pool (read from RAM at run time) */
#define POOL_FLAG_128     0x0c08e756u
#define POOL_FLAG_256     0x0c08e758u
#define POOL_ROW_452      0x0c08e75au
#define POOL_ROW_456      0x0c08e75cu
#define POOL_OFF_6340     0x0c08e75eu
#define POOL_OFF_6660     0x0c08e760u
#define POOL_OFF_1072     0x0c08e762u
#define POOL_TABLE        0x0c08e764u
#define POOL_TABLE2       0x0c08e768u
#define POOL_MASK_HI      0x0c08e76cu
#define POOL_MASK_LO      0x0c08e770u
#define POOL_OFF_496      0x0c08e848u
#define POOL_OFF_6672_1   0x0c08e84au
#define POOL_BIT_8192_1   0x0c08e84cu
#define POOL_OFF_5268_1   0x0c08e84eu
#define POOL_OFF_1072_2   0x0c08e850u
#define POOL_F40_1        0x0c08e854u
#define POOL_HELPER_1     0x0c08e858u
#define POOL_MASK_LO_2    0x0c08e85cu
#define POOL_OFF_496_2    0x0c08e8feu
#define POOL_OFF_6672_2   0x0c08e900u
#define POOL_BIT_8192_2   0x0c08e902u
#define POOL_OFF_5268_2   0x0c08e904u
#define POOL_OFF_196      0x0c08e906u
#define POOL_F40_2        0x0c08e908u
#define POOL_HELPER_2     0x0c08e90cu

/* the continuations the guest leaves in pr */
#define CONT_HELPER_1 0x0c08e7e6u
#define CONT_HELPER_2 0x0c08e8c6u

#define OUT_FLAGS 48u
#define REC_FLAGS 0x48u
#define REC_COUNT 0x4cu
#define REC_HALF  0x3eu

#define FRAME_LEN    36u
#define FRAME_ZERO   0u
#define FRAME_Y      4u
#define FRAME_BOTH   8u
#define FRAME_SEC    12u
#define FRAME_FLAG   16u
#define FRAME_THIRD2 20u
#define FRAME_THIRD1 24u
#define FRAME_SEC2   28u
#define FRAME_ARG    32u

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }
static void w32(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u32(a, p, v); }
static uint32_t u16(vf3_native_aim *a, uint32_t p) { return vf3_aim_h16(a, p); }
static void w16(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u16(a, p, (uint16_t)v); }
static uint32_t sext16(uint32_t lo) { return (uint32_t)(int32_t)(int16_t)(uint16_t)lo; }
static uint32_t pool_half(vf3_native_aim *a, uint32_t addr) { return sext16(u16(a, addr)); }

static void ld(vf3_native_aim *a, unsigned n, uint32_t addr) { F(n) = vf3_aim_fbits(u32(a, addr)); }
static void st(vf3_native_aim *a, unsigned n, uint32_t addr) { w32(a, addr, vf3_aim_ubits(F(n))); }

#define SET_T(c) (a->sr = (a->sr & ~1u) | ((c) ? 1u : 0u))
#define T()      (a->sr & 1u)

/* FPSCR-rounded binary op with the DN flush, as the other native FP leaves. */
static float fop(vf3_native_aim *a, float x, float y, char op)
{
    int old = fegetround();
    fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float z;
    if (op == '+') z = x + y;
    else if (op == '-') z = x - y;
    else z = x * y;
    fesetround(old);
    uint32_t u = vf3_aim_ubits(z);
    if ((a->fpscr & 0x40000u) && !(u & 0x7f800000u) && (u & 0x7fffffu)) u &= 0x80000000u;
    return vf3_aim_fbits(u);
}

/* Where a vector comes from.  The register traffic (bit2_reg / hi_reg /
 * low_reg) is the guest's and is kept because the guest leaves the registers
 * behind. */
static uint32_t vector_source(vf3_native_aim *a, uint32_t flag_bit0,
                              uint32_t both, uint32_t rec_flags,
                              uint32_t mask_hi, uint32_t mask_lo,
                              uint32_t off_first, uint32_t off_second,
                              uint32_t off_third,
                              unsigned bit2_reg, unsigned hi_reg,
                              unsigned low_reg)
{
    SET_T(flag_bit0 == 0u);
    if (T()) {
        R(bit2_reg) = 4u;
        SET_T((both & R(bit2_reg)) == 0u);
        if (T()) return off_third;
    }
    R(hi_reg) = rec_flags;
    SET_T((R(hi_reg) & mask_hi) == 0u);
    if (!T()) return off_third;
    R(low_reg) = mask_lo;
    SET_T((rec_flags & R(low_reg)) == 0u);
    if (T()) return off_first;
    return off_second;
}

/* Load the three floats of a vector out of a record and negate its third. */
static void load_vector(vf3_native_aim *a, uint32_t record, uint32_t off)
{
    ld(a, 15, record + off);
    ld(a, 14, record + off + 4u);
    ld(a, 13, record + off + 8u);
    F(13) = vf3_aim_fbits(vf3_aim_ubits(F(13)) ^ SIGN);   /* fneg fr13 */
}

/* Does the vector get a correction?  The T bit is left as the guest leaves it. */
static int correction_wanted(vf3_native_aim *a, uint32_t frame, uint32_t count,
                             uint32_t bit, unsigned both_reg)
{
    SET_T((bit & count) == 0u);
    if (T()) return 0;
    SET_T(R(8) == 0u);
    if (!T()) return 1;
    R(both_reg) = u32(a, frame + FRAME_BOTH);
    SET_T(R(both_reg) == 0u);
    return T() != 0;
}

/* Call the helper that corrects a vector.  The helper is 0x8C09553C
 * (vf3_native_rot_pair): r4 = the negated halfword at the record's 5268, r5 =
 * frame, r6 = frame+4, r16 = the continuation.  It writes the correction into
 * the frame's first and fourth words. */
static int call_correction(vf3_native_aim *a, uint32_t frame, uint32_t record,
                           uint32_t count, uint32_t arg_slot, uint32_t third_slot,
                           uint32_t pool_arg, uint32_t pool_f40,
                           uint32_t pool_helper, uint32_t cont)
{
    (void)pool_helper;
    R(0) = pool_half(a, pool_arg);
    SET_T((count & R(12)) == 0u);
    R(1) = sext16(u16(a, record + R(0)));
    R(0) = pool_f40;
    w32(a, frame + arg_slot, R(1));
    ld(a, 3, R(0));                                 /* fr3 = 0.4 */
    R(0) = third_slot;
    st(a, 3, frame);                                /* frame+0 = 0.4 */
    st(a, 12, frame + R(0));                        /* frame+third = fr12 */
    R(0) = FRAME_Y;
    st(a, 12, frame + R(0));                        /* frame+4 = fr12 */
    if (!T()) {
        /* the guest negates the 0.4 when the count carries the high mask */
        ld(a, 3, frame);
        F(3) = vf3_aim_fbits(vf3_aim_ubits(F(3)) ^ SIGN);
        st(a, 3, frame);
    }

    R(4) = u32(a, frame + arg_slot);
    R(6) = frame + 4u;
    R(3) = u32(a, pool_helper);
    R(5) = frame;
    R(4) = 0u - R(4);
    a->pr = R(16) = cont;
    vf3_native_rot_pair(a);

    /* back: the frame's three floats join the vector */
    R(0) = third_slot;
    ld(a, 3, frame);
    ld(a, 2, frame + R(0));
    R(0) = FRAME_Y;
    ld(a, 1, frame + R(0));
    F(15) = fop(a, F(15), F(3), '+');
    F(14) = fop(a, F(14), F(2), '+');
    F(13) = fop(a, F(13), F(1), '+');
    return 1;
}

void vf3_native_state_resolve(vf3_native_aim *a)
{
    uint32_t frame;
    const uint32_t width = (a->fpscr & 0x100000u) ? 8u : 4u;

    /* ---- the prologue ---- */
    R(15) -= 4u; w32(a, R(15), R(14));
    R(14) = R(4);                       /* r14 = the output struct */
    R(15) -= 4u; w32(a, R(15), R(13));
    R(15) -= 4u; w32(a, R(15), R(12));
    R(15) -= 4u; w32(a, R(15), R(11));
    R(15) -= 4u; w32(a, R(15), R(10));
    R(15) -= 4u; w32(a, R(15), R(9));
    R(15) -= 4u; w32(a, R(15), R(8));
    R(15) -= width; st(a, 15, R(15));
    R(15) -= width; st(a, 14, R(15));
    R(15) -= width; st(a, 13, R(15));
    R(15) -= width; st(a, 12, R(15));
    R(5) = u32(a, POOL_TABLE);
    R(15) -= 4u; w32(a, R(15), a->pr);
    R(15) -= FRAME_LEN;
    frame = R(15);

    /* ---- the two records ---- */
    R(6) = u32(a, R(14) + OUT_FLAGS);
    R(7) = u32(a, POOL_TABLE2);
    R(4) = u32(a, R(5) + 16u);          /* the first record, by default */
    R(13) = u32(a, R(5) + 20u);         /* the second record, by default */
    {
        uint32_t row = 0;
        int alternate = 0;

        SET_T((0x40u & R(6)) == 0u);
        if (!T()) {
            row = pool_half(a, POOL_ROW_452);
            alternate = 1;
        } else {
            SET_T((pool_half(a, POOL_FLAG_128) & R(6)) == 0u);
            if (!T()) {
                row = pool_half(a, POOL_ROW_456);
                alternate = 1;
            } else {
                SET_T((pool_half(a, POOL_FLAG_256) & R(6)) == 0u);
                if (!T()) {
                    row = pool_half(a, POOL_ROW_456);
                    alternate = 1;
                }
            }
        }
        if (alternate) {
            R(4) = u32(a, R(7) + row);
            SET_T(R(4) == R(13));
            R(4) = u32(a, R(5) + (T() ? 20u : 16u));
            R(13) = R(4);
        }
    }

    /* ---- the words the two records share with the output struct ---- */
    R(0) = pool_half(a, POOL_OFF_6340);
    R(12) = u32(a, R(4) + R(0));
    R(0) = REC_FLAGS;
    R(8) = u32(a, R(4) + R(0));
    R(0) = REC_COUNT;
    R(5) = u32(a, R(4) + R(0));
    R(0) = pool_half(a, POOL_OFF_6660);
    R(7) = R(5);
    R(3) = u32(a, R(4) + R(0));
    w32(a, frame + FRAME_BOTH, R(3));
    R(0) = pool_half(a, POOL_OFF_6340);
    R(2) = u32(a, R(13) + R(0));
    R(0) = REC_FLAGS;
    w32(a, frame + FRAME_SEC, R(2));
    R(10) = u32(a, R(13) + R(0));
    R(0) = REC_COUNT;
    R(11) = u32(a, R(13) + R(0));
    R(0) = pool_half(a, POOL_OFF_6660);
    R(7) ^= R(11);                                  /* the two counts differ */
    R(3) = u32(a, R(13) + R(0));
    R(0) = 0x40u;
    w32(a, frame + FRAME_SEC2, R(3));
    R(9) = u32(a, frame + FRAME_SEC);
    w32(a, R(14) + 52u, R(12));
    R(9) &= R(12);
    w32(a, R(14) + 60u, R(8));
    w32(a, R(14) + R(0), R(5));
    R(0) = 0x44u;
    R(3) = u32(a, frame + FRAME_BOTH);
    w32(a, R(14) + R(0), R(3));

    /* ---- the first record's vector ---- */
    R(3) = 1u;
    R(12) = u32(a, POOL_MASK_HI);
    R(6) &= R(3);
    R(2) = R(6);
    SET_T(R(2) == 0u);
    w32(a, frame + FRAME_FLAG, R(6));
    {
        uint32_t off = vector_source(a, R(6), R(9), R(8), R(12),
                                     u32(a, POOL_MASK_LO),
                                     0x10u, pool_half(a, POOL_OFF_1072),
                                     pool_half(a, POOL_OFF_496),
                                     3u, 2u, 3u);
        load_vector(a, R(4), off);
    }

    /* ---- the first record's other words ---- */
    R(0) = pool_half(a, POOL_OFF_6672_1);
    R(3) = sext16(u16(a, R(4) + R(0)));
    R(0) = 0x54u;
    w16(a, R(14) + R(0), (uint16_t)R(3));
    R(0) = REC_HALF;
    R(2) = sext16(u16(a, R(4) + R(0)));
    R(0) = 0x56u;
    R(3) = R(7);
    R(3) &= R(12);
    w16(a, R(14) + R(0), (uint16_t)R(2));
    R(0) = 0x70u;
    st(a, 15, R(14) + R(0));
    R(0) = 0x74u;
    st(a, 14, R(14) + R(0));
    R(0) = 0x78u;
    st(a, 13, R(14) + R(0));

    /* ---- the helper that may correct the first vector ---- */
    F(12) = 0.0f;
    R(8) = pool_half(a, POOL_BIT_8192_1) & R(7);
    R(2) = pool_half(a, POOL_BIT_8192_1);
    SET_T((R(2) & R(5)) == 0u);
    R(3) = R(7) & R(12);
    w32(a, frame + FRAME_BOTH, R(3));
    if (correction_wanted(a, frame, R(5), R(2), 3u)) {
        if (!call_correction(a, frame, R(4), R(5),
                             FRAME_ARG, FRAME_THIRD1,
                             POOL_OFF_5268_1, POOL_F40_1, POOL_HELPER_1,
                             CONT_HELPER_1))
            return;
    }
    R(0) = 0x7cu;
    st(a, 15, R(14) + R(0));
    R(0) += 4u;
    st(a, 14, R(14) + R(0));
    R(0) += 4u;
    st(a, 13, R(14) + R(0));

    /* ---- the second record's words ---- */
    R(0) = 0x48u;
    R(3) = u32(a, frame + FRAME_SEC);
    w32(a, R(14) + 56u, R(3));
    w32(a, R(14) + R(0), R(10));
    R(0) = REC_COUNT;
    w32(a, R(14) + R(0), R(11));
    R(0) = 0x50u;
    R(3) = u32(a, frame + FRAME_SEC2);
    w32(a, R(14) + R(0), R(3));

    /* ---- the second record's vector ---- */
    R(2) = u32(a, frame + FRAME_FLAG);
    {
        uint32_t off = vector_source(a, R(2), R(9), R(10), R(12),
                                     u32(a, POOL_MASK_LO_2),
                                     0x10u, pool_half(a, POOL_OFF_1072_2),
                                     pool_half(a, POOL_OFF_496_2),
                                     1u, 3u, 2u);
        load_vector(a, R(13), off);
    }
    R(0) = pool_half(a, POOL_OFF_6672_2);
    R(3) = sext16(u16(a, R(13) + R(0)));
    R(0) = 0x58u;
    w16(a, R(14) + R(0), (uint16_t)R(3));
    R(0) = REC_HALF;
    R(2) = sext16(u16(a, R(13) + R(0)));
    R(0) = 0x5au;
    w16(a, R(14) + R(0), (uint16_t)R(2));
    R(0) += 0x5eu;                                  /* 0xb8 */
    st(a, 15, R(14) + R(0));
    R(0) += 4u;
    st(a, 14, R(14) + R(0));
    R(0) += 4u;

    /* ---- the helper that may correct the second vector ---- */
    R(3) = pool_half(a, POOL_BIT_8192_2);
    SET_T((R(3) & R(11)) == 0u);
    st(a, 13, R(14) + R(0));
    if (correction_wanted(a, frame, R(11), R(3), 2u)) {
        if (!call_correction(a, frame, R(13), R(11),
                             FRAME_BOTH, FRAME_THIRD2,
                             POOL_OFF_5268_2, POOL_F40_2, POOL_HELPER_2,
                             CONT_HELPER_2))
            return;
    }

    /* ---- the epilogue ---- */
    R(0) = pool_half(a, POOL_OFF_196);
    R(15) += FRAME_LEN;
    {
        const uint32_t target = u32(a, R(15));
        R(15) += 4u;
        st(a, 15, R(14) + R(0));
        R(0) += 4u;
        st(a, 14, R(14) + R(0));
        R(0) += 4u;
        st(a, 13, R(14) + R(0));
        ld(a, 12, R(15)); R(15) += width;
        ld(a, 13, R(15)); R(15) += width;
        ld(a, 14, R(15)); R(15) += width;
        ld(a, 15, R(15)); R(15) += width;
        R(8) = u32(a, R(15)); R(15) += 4u;
        R(9) = u32(a, R(15)); R(15) += 4u;
        R(10) = u32(a, R(15)); R(15) += 4u;
        R(11) = u32(a, R(15)); R(15) += 4u;
        R(12) = u32(a, R(15)); R(15) += 4u;
        R(13) = u32(a, R(15)); R(15) += 4u;
        R(14) = u32(a, R(15)); R(15) += 4u;
        a->pr = target;
    }
}