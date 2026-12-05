/* poly_clip_walk.c - native port of the polygon clip walk (0x8C0488E0).
 *
 * Readable authority: src/fight/poly_clip_walk.c.  The state machine is the
 * same, label for label; the labels keep the guest addresses.  The only
 * differences are the ones the native context imposes:
 *   - R(n) is a->r[n], the T bit is SR bit 0 in a->sr, PR is a->pr;
 *   - the helpers are guest calls through a->call (the readable's
 *     vf3_guest_call), with the return address in a->pr before the call;
 *   - the stack words are plain RAM (vf3_aim_set_u32), not store-queue writes.
 *
 * The walk has no floating point and no store-queue writes of its own. */
#include "poly_clip_walk.h"
#include "aim_math.h"

#include <stdint.h>

#define LIGHT 0x8C048B00u
#define EMIT_SQ 0x8C048BE0u
#define RING   0x8C048C20u
#define EMIT_A 0x8C048C40u
#define EMIT_B 0x8C048C80u
#define CLIP   0x8C048CC0u
#define TAIL   0x8C047CE0u

#define R(n)     (a->r[(n)])
#define T()      (a->sr & 1u)
#define SET_T(v) (a->sr = (a->sr & ~1u) | ((v) ? 1u : 0u))
#define CALL(target, ret) do { if (!guest(a, (target), (ret))) return 0; } while (0)

static int guest(vf3_native_aim *a, uint32_t target, uint32_t ret)
{
    a->pr = ret;
    return a->call(a, target, ret);
}

static uint32_t m32(vf3_native_aim *a, uint32_t addr) { return vf3_aim_u32(a, addr); }
static void w32(vf3_native_aim *a, uint32_t addr, uint32_t v) { vf3_aim_set_u32(a, addr, v); }

static void rotcl_r9(vf3_native_aim *a)
{
    const uint32_t carry = T();
    SET_T(R(9) >> 31);
    R(9) = (R(9) << 1) | carry;
}

static void dt_r3(vf3_native_aim *a) { R(3) -= 1; SET_T(R(3) == 0); }

/* the record after the one r4 points at stepped back: 8 bytes, 32 when its second word has bit 0 */
static void step_back(vf3_native_aim *a)
{
    R(4) -= 8;
    R(0) = m32(a, R(4) + 4);
    SET_T(!(R(0) & 1u));
    if (!T()) R(4) -= 24;
}

/* r4 steps forward over the record it points at */
static void step_fwd(vf3_native_aim *a)
{
    R(0) = m32(a, R(4));
    SET_T(!(R(0) & 1u));
    R(4) += 8;
    if (!T()) R(4) += 24;
}

int vf3_native_poly_clip_walk(vf3_native_aim *a)
{
    const uint32_t sp0 = R(15), pr0 = a->pr, r10_0 = R(10), r11_0 = R(11), f = sp0 - 12;

    if (T()) {                                                  /* bf / bra: tail jump, nothing pushed */
        return guest(a, TAIL, pr0);
    }
    w32(a, sp0 - 4, r10_0);
    w32(a, sp0 - 8, r11_0);
    w32(a, sp0 - 12, pr0);
    R(15) = f;

    R(3) = m32(a, R(4)); R(4) += 4;
L8ee:
    R(11) = 0;
    R(9) = 0;
    CALL(LIGHT, 0x8C0488F4u);
    {   const int br = T(); rotcl_r9(a); if (br) goto L91a; }
    R(11) += 1; CALL(EMIT_SQ, 0x8C0488FCu);
    CALL(LIGHT, 0x8C048900u);
    {   const int br = T(); rotcl_r9(a); if (br) goto L94e; }
    R(11) += 1; CALL(EMIT_SQ, 0x8C048908u);
L908:
    CALL(LIGHT, 0x8C04890Cu);
    {   const int br = T(); rotcl_r9(a); if (br) goto L9c0; }
    R(11) += 1; CALL(EMIT_SQ, 0x8C048914u);
    if (!T()) goto L908;
    goto L932;

L91a:
    dt_r3(a); R(11) += 1; dt_r3(a);
    CALL(LIGHT, 0x8C048922u);
    {   const int br = !T(); rotcl_r9(a); if (br) goto L984; }
L926:
    R(11) += 1; CALL(LIGHT, 0x8C04892Au);
    {   const int br = !T(); rotcl_r9(a); if (br) goto L9c0; }
    dt_r3(a);
    if (!T()) goto L926;

L932:
    R(0) = m32(a, R(4)); R(4) += 4;
    SET_T((int32_t)R(0) > 0);
    {   const int br = !T();
        SET_T(!(R(0) & 0x80u));
        if (br) goto L940;
    }
    {   const int br = !T();
        R(3) = m32(a, R(4)); R(4) += 4;
        if (br) goto L8ee;
    }
    R(4) -= 4;
L940:
    R(0) = 1;
    R(4) -= 4;
    R(12) |= R(0);
    a->pr = m32(a, f);
    R(11) = m32(a, f + 4);
    R(10) = m32(a, f + 8);
    R(15) = sp0;
    return 1;

L94e:
    dt_r3(a); CALL(RING, 0x8C048952u);
    step_back(a);
    step_back(a);
    CALL(LIGHT, 0x8C04896Au);
    R(11) = 0; CALL(RING, 0x8C04896Eu);
    R(11) = 1; SET_T(0);
    R(0) = 0; CALL(CLIP, 0x8C048976u);
    step_fwd(a);
    goto La0e;

L984:
    R(11) = 1; CALL(RING, 0x8C048988u);
    step_back(a);
    step_back(a);
    CALL(LIGHT, 0x8C0489A0u);
    R(11) = 0; CALL(RING, 0x8C0489A4u);
    R(11) = 1; SET_T(0);
    R(0) = 0; CALL(CLIP, 0x8C0489ACu);
    SET_T(0);
    R(0) = 1; CALL(EMIT_B, 0x8C0489B2u);
    step_fwd(a);
    goto La0e;

L9c0:
    CALL(RING, 0x8C0489C4u);
    step_back(a);
    step_back(a);
    step_back(a);
    CALL(LIGHT, 0x8C0489E6u);
    R(11) -= 2; CALL(RING, 0x8C0489EAu);
    CALL(LIGHT, 0x8C0489EEu);
    R(11) += 1; CALL(RING, 0x8C0489F2u);
    step_fwd(a);
    R(11) += 1;
    R(0) = R(12);
    SET_T(!(R(0) & 1u));
    {   const int br = T(); R(0) = R(9); if (br) goto La24; }
    CALL(EMIT_A, 0x8C048A0Au);
    R(0) = R(9);
    goto La24;

La0e:
    R(11) += 1; CALL(LIGHT, 0x8C048A12u);
    rotcl_r9(a); CALL(RING, 0x8C048A16u);
    R(0) = R(12);
    SET_T(!(R(0) & 1u));
    {   const int br = T(); R(0) = R(9); if (br) goto La24; }
    CALL(EMIT_A, 0x8C048A22u);
    R(0) = R(9);

La24:
    switch (R(0) & 7u) {                                        /* the case table at 0x8C048A2C */
    default: goto La4c;                                         /* 0, 1, 7 */
    case 2: goto La6a;
    case 3: goto La84;
    case 4: goto La94;
    case 5: goto Lab4;
    case 6: goto Lac2;
    }

La4c:
    R(0) = R(11); SET_T(0); R(0) -= 2; CALL(CLIP, 0x8C048A54u);
    R(0) = R(11); SET_T(0); R(0) -= 1; CALL(EMIT_B, 0x8C048A5Cu);
    R(0) = R(11); dt_r3(a); R(0) -= 1; CALL(CLIP, 0x8C048A64u);
    if (!T()) goto La0e;
    goto L932;

La6a:
    SET_T(0); R(0) = R(11); CALL(EMIT_B, 0x8C048A70u);
    R(0) = R(11); SET_T(0); R(0) -= 1; CALL(CLIP, 0x8C048A78u);
    dt_r3(a); R(0) = R(11); CALL(EMIT_B, 0x8C048A7Eu);
    if (!T()) goto La0e;
    goto L932;

La84:
    R(0) = R(11); SET_T(1); R(0) -= 2; CALL(CLIP, 0x8C048A8Cu);
    dt_r3(a);
    if (T()) goto Lab0;
    goto L926;

La94:
    R(0) = R(11); SET_T(0); R(0) -= 2; CALL(CLIP, 0x8C048A9Cu);
    R(0) = R(11); SET_T(0); R(0) -= 1; CALL(EMIT_B, 0x8C048AA4u);
    dt_r3(a); R(0) = R(11); CALL(EMIT_B, 0x8C048AAAu);
    if (T()) goto Lab0;
    R(11) += 1;
    goto L908;
Lab0:
    goto L932;

Lab4:
    R(0) = R(11); dt_r3(a); R(0) -= 1; CALL(CLIP, 0x8C048ABCu);
    if (!T()) goto La0e;
    goto L932;

Lac2:
    R(0) = R(11);
    SET_T(!(R(0) & 1u));
    if (T()) {                                                  /* even index */
        R(0) = R(11); SET_T(0); R(0) -= 2; CALL(CLIP, 0x8C048AECu);
        R(0) = R(11); SET_T(0); R(0) -= 1; CALL(CLIP, 0x8C048AF4u);
    } else {                                                    /* odd index */
        R(0) = R(11); SET_T(0); R(0) -= 1; CALL(CLIP, 0x8C048AD0u);
        R(0) = R(11); SET_T(0); R(0) -= 2; CALL(CLIP, 0x8C048AD8u);
        R(0) = R(11); SET_T(0); R(0) -= 1; CALL(CLIP, 0x8C048AE0u);
    }
    dt_r3(a); R(0) = R(11); CALL(EMIT_B, 0x8C048AFAu);
    if (!T()) goto La0e;
    goto L932;
}
