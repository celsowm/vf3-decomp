/* record_lookup.c - SH-4 0x8C037788, the record lookup, natively.
 *
 * The entry picks the record (index 1 and the table behind the pool slot at
 * 0x0C0377A4), keeps the index and table in a two-word frame on the stack and
 * asks the record predicate (0x8C03772A) whether the record fits.  When it
 * does, the table's getter - the pointer in the pool at 0x0C037798 - answers
 * the record.  The answer is 0 (record in r4), -1 when the predicate says no
 * match, or the getter's negative answer.  Both calls are explicit callbacks.
 *
 * See docs/re/native_record_lookup.md. */
#include "record_lookup.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_TABLE 0x0c0377a4u
#define G_GETTER 0x0c037798u
#define CONT_PREDICATE 0x0c0376ecu
#define CONT_GETTER 0x0c037710u
#define RECORD_SIZE 48u

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_record_lookup(vf3_native_aim *a,
                             vf3_native_record_predicate predicate,
                             vf3_native_record_getter getter)
{
    const uint32_t sp = R(15);

    R(5) = RD(G_TABLE);
    R(4) = 1u;

    /* the frame: pr save, then the index and the table */
    WR(sp - 4u, a->pr);
    R(15) = sp - 12u;
    WR(R(15), R(4));
    WR(R(15) + 4u, R(5));

    /* the predicate, with the index as its argument (the jsr delay slot) */
    R(4) = RD(R(15));
    a->pr = CONT_PREDICATE;
    if (!predicate || !predicate(a)) return 0;

    set_t(a, R(0) == 0u);
    if (R(0) == 0u) {
        /* no record fits: the answer is -1 */
        R(15) += 8u;
        a->pr = RD(R(15)); R(15) += 4u;
        R(0) = 0xffffffffu;
        return 1;
    }

    /* the record fits: the table's getter answers it.  Its arguments are
     * r4 = index, r5 = 4, r6 = r7 = 0, plus three words below the frame. */
    R(3) = RECORD_SIZE;
    WR(R(15) - 4u, R(3));
    R(15) -= 4u;
    R(1) = 0u;
    R(2) = RD(R(15) + 8u);       /* the table out of the frame */
    R(5) = 4u;
    R(6) = R(1);
    R(7) = R(1);
    WR(R(15) - 4u, R(2));        /* the table */
    R(15) -= 4u;
    WR(R(15) - 4u, R(1));        /* the zero */
    R(15) -= 4u;

    R(2) = RD(G_GETTER);
    R(4) = RD(R(15) + 12u);      /* the index out of the frame (delay slot) */
    a->pr = CONT_GETTER;
    if (!getter || !getter(a)) return 0;

    R(4) = R(0);
    set_t(a, (int32_t)R(4) >= 0);
    R(15) += 12u;                /* the branch's delay slot, on both paths */
    if ((int32_t)R(4) >= 0) {
        R(0) = 0u;
        R(15) += 8u;
    } else {
        R(0) = R(4);
        R(15) += 8u;
    }
    a->pr = RD(R(15)); R(15) += 4u;
    return 1;
}
