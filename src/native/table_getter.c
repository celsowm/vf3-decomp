/* table_getter.c - the three table getters, natively.
 *
 * Each getter forwards the caller's frame words (3, 1 or 0) to a handler
 * named by its literal-pool slot, parks the answer in its own frame, checks
 * the table's busy slot and calls the fallback when that slot is taken, then
 * answers with the handler's answer.  The two younger getters write their
 * continuations with the code base the caller's pr came through; the first
 * one uses the plain 0x0c form.
 *
 * The two dynamic calls are explicit callbacks so no generated adapter is
 * hidden behind the native function.  See docs/re/native_table_getter.md. */
#include "table_getter.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_TABLE 0x0c044140u
#define G_INDEX 0x0c04413au

struct variant {
    unsigned nwords;
    uint32_t word_disp;           /* caller frame word relative to the reserved sp */
    uint32_t handler_slot;
    uint32_t cont_handler;
    uint32_t cont_fallback;
    int mirror;
};

static const struct variant variants[] = {
    { 3u, 16u, 0x0c044144u, 0x0c04407eu, 0x0c044092u, 0 },
    { 1u, 8u, 0x0c044148u, 0x0c0440aau, 0x0c0440beu, 1 },
    { 0u, 0u, 0x0c04414cu, 0x0c0440d2u, 0x0c0440e4u, 1 },
};

static int getter(vf3_native_aim *a, const struct variant *v,
                  vf3_native_getter_handler handler,
                  vf3_native_getter_fallback fallback)
{
    const uint32_t sp0 = R(15), pr0 = a->pr;
    const uint32_t base = v->mirror
        ? (((pr0 & 0xff000000u) == 0x0c000000u) ? 0x0c000000u : 0x8c000000u)
        : 0x0c000000u;

    R(15) = sp0 - 4u;
    WR(R(15), pr0);
    R(15) -= 4u;                     /* the answer word */

    for (unsigned i = 0; i < v->nwords; ++i) {
        R(3) = RD(R(15) + v->word_disp);
        R(15) -= 4u;
        WR(R(15), R(3));
    }

    a->pr = base | v->cont_handler;
    (void)RD(v->handler_slot);       /* the guest reads the handler pointer */
    if (!handler || !handler(a)) return 0;

    R(15) += 4u * v->nwords;
    WR(R(15), R(0));

    R(2) = RD(G_TABLE);
    R(0) = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, G_INDEX);
    R(3) = RD(R(2));
    R(1) = RD(R(3) + R(0));
    a->sr = (a->sr & ~1u) | ((R(1) == 0u) ? 1u : 0u);

    if (R(1) != 0u) {
        a->pr = base | v->cont_fallback;
        if (!fallback || !fallback(a)) return 0;
    }

    R(0) = RD(R(15));
    R(15) += 4u;
    a->pr = RD(R(15));
    R(15) += 4u;
    return 1;
}

int vf3_native_table_getter(vf3_native_aim *a,
                            vf3_native_getter_handler h,
                            vf3_native_getter_fallback f)
{ return getter(a, &variants[0], h, f); }

int vf3_native_table_getter_1(vf3_native_aim *a,
                              vf3_native_getter_handler h,
                              vf3_native_getter_fallback f)
{ return getter(a, &variants[1], h, f); }

int vf3_native_table_getter_0(vf3_native_aim *a,
                              vf3_native_getter_handler h,
                              vf3_native_getter_fallback f)
{ return getter(a, &variants[2], h, f); }
