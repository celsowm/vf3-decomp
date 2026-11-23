/* terrain_quad_test.c - SH-4 0x8C068FE4, the terrain-quad point test, natively.
 *
 * A plain-C transcription of the readable port src/fight/terrain_quad_test.c
 * onto `vf3_native_aim`, with the five guest winding calls replaced by direct
 * calls to the native 0x8C068F92 leaf (src/native/tri_winding.c).  The frame,
 * the saved registers, the saved FR14/FR15 and pr are written at the guest's
 * addresses so the RAM a replay compares is the RAM the guest left.
 *
 * The point is the pair (FR4, FR5) = (x, z).  A quad whose flag word has bit 0
 * set is ignored (answer 1); a shape whose float at +24 is zero is degenerate
 * (answer 0).  Otherwise the five edges A-B, B-C, C-A, C-D, D-A are tested
 * and the answer is 2 for one-sided triangle A-B-C and, on a double-sided
 * shape, 4 for the second triangle.  See docs/re/native_terrain_quad_test.md.
 */
#include "terrain_quad_test.h"
#include "tri_winding.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define F(n) (a->fr[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))
#define FBITS(u) vf3_aim_fbits(u)
#define UBITS(f) vf3_aim_ubits(f)

/* the literal pool slot that holds the address of the vertex base */
#define G_BASE 0x0c069118u

enum { LEFT = 2, RIGHT = 4, SIDES = 6 };

static void winding(vf3_native_aim *a, uint32_t u, uint32_t v, uint32_t *out)
{
    F(4) = F(14);
    F(5) = F(15);
    F(6) = FBITS(RD(u));
    F(7) = FBITS(RD(u + 8u));
    F(8) = FBITS(RD(v));
    F(9) = FBITS(RD(v + 8u));
    vf3_native_tri_winding(a);
    *out = R(0);
}

static int one_side(uint32_t bits)
{
    return ((bits & RIGHT) != 0) != ((bits & LEFT) != 0);
}

void vf3_native_terrain_quad_test(vf3_native_aim *a)
{
    const uint32_t sp0 = R(15), pr0 = a->pr;
    const uint32_t slot = (a->fpscr & 0x100000u) ? 8u : 4u;
    const uint32_t f = sp0 - 32u - 2u * slot;   /* one word below pr */
    const uint32_t saved_r[6] = { R(14), R(13), R(12), R(11), R(10), R(9) };
    /* FR values are kept as guest bit patterns, like the readable port. */
    const uint32_t saved_f[2] = { UBITS(F(15)), UBITS(F(14)) };
    static const int pushed[6] = { 14, 13, 12, 11, 10, 9 };

    /* the guest's prologue, including the two FR stores and pr */
    for (int i = 0; i < 6; ++i) WR(sp0 - 4u * (uint32_t)(i + 1u), saved_r[i]);
    WR(sp0 - 24u - slot, saved_f[0]);
    WR(sp0 - 24u - 2u * slot, saved_f[1]);
    WR(f + 4u, pr0);
    R(15) = f;

    /* the quad record and its shape record.  The guest leaves the pool
     * pointer word in r3 for the rest of the body. */
    R(3) = RD(G_BASE);
    const uint32_t base = RD(R(3));
    const uint32_t quad = R(4);
    const uint32_t flags = RD(quad);
    const uint32_t shape = RD(quad + 4u) + base;

    R(4) = 1u;
    R(6) = base;
    R(5) = shape;
    R(7) = flags;
    a->sr = (a->sr & ~1u) | (((flags & 1u) == 0u) ? 1u : 0u);

    uint32_t result = 0;
    if (flags & 1u) {
        result = 1u;                 /* the quad is ignored */
        goto done;
    }

    F(14) = F(4);
    const uint32_t single_sided = RD(shape) & 1u;
    WR(f, single_sided);
    R(7) = single_sided;
    F(4) = FBITS(RD(shape + 24u));
    F(3) = FBITS(0u);
    F(15) = F(5);
    a->sr = (a->sr & ~1u) | ((F(4) == F(3)) ? 1u : 0u);
    if (F(4) == F(3)) goto done;     /* a degenerate quad */

    const uint32_t va = RD(shape + 4u) + base;
    const uint32_t vb = RD(shape + 8u) + base;
    const uint32_t vc = RD(shape + 12u) + base;
    const uint32_t vd = RD(shape + 16u) + base;
    R(13) = va;
    R(11) = vb;
    R(12) = vc;
    R(10) = vd;

    uint32_t w1, w2, w3, w4, w5;
    winding(a, va, vb, &w1); R(14) = w1;
    winding(a, vb, vc, &w2); R(9) = w2;
    winding(a, vc, va, &w3); R(11) = w3;
    winding(a, vc, vd, &w4); R(12) = w4;
    winding(a, vd, va, &w5); R(15) = f;

    const uint32_t abc_ab = w1 | (w2 & SIDES);
    const uint32_t abc = w3 | (abc_ab & SIDES);
    if (one_side(abc)) {
        result = 2u;
        goto done;
    }
    if (single_sided) goto done;
    const uint32_t cda = w4 | (w5 & SIDES);
    const uint32_t both = abc_ab | (cda & SIDES);
    if (one_side(both)) result = 4u;

done:
    R(0) = result;
    R(15) = sp0;
    a->pr = pr0;
    for (int i = 0; i < 6; ++i) R(pushed[i]) = saved_r[i];
    F(15) = FBITS(saved_f[0]);
    F(14) = FBITS(saved_f[1]);
}
