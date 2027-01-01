/* matrix_op_dispatch.c - SH-4 0x8C035CE8 / 0x8C035C60, natively.
 *
 * A plain-C transcription of the generated module's dispatcher onto the
 * native matrix context.  The global at 0x0C035D60 holds the address of the
 * node pointer; the node names an operation in one of its words.  The guest
 * pushes r14, restores it in the jump's delay slot and tail-transfers to the
 * operation with its own pr.  The native version calls the already-native
 * matrix operation directly, with the same register and frame effects.
 *
 * The 18 targets are the switch the translator recovered from the image.
 * 0x8C03C610 is not a registry entry: it is the small FR8..FR11 negate leaf
 * in the image, reproduced inline here.
 *
 * See docs/re/native_matrix_op_dispatch.md. */
#include "matrix_op_dispatch.h"

#include "xform_point.h"
#include "xform_vector.h"
#include "matrix_copy.h"
#include "matrix_io.h"
#include "xf_store.h"
#include "matrix_concat.h"
#include "matrix_pop.h"
#include "matrix_push.h"
#include "matrix_invert_rigid.h"
#include "matrix_rotate_x.h"
#include "matrix_rotate_y.h"
#include "matrix_rotate_z.h"
#include "matrix_rotate_sc.h"
#include "matrix_set_translation.h"
#include "matrix_translate_by.h"
#include "matrix_wrappers.h"
#include "xmtrx_identity.h"

#include <stddef.h>
#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))

#define G_CURRENT_NODE 0x0c035d60u

typedef void (*native_op_fn)(vf3_native_aim *);

/* The int-returning leaves are adapted: the guest discards their answer. */
static void op_xform_vector(vf3_native_aim *a) { (void)vf3_native_xform_vector(a); }
static void op_matrix_concat(vf3_native_aim *a) { (void)vf3_native_matrix_concat(a); }
static void op_invert_rigid(vf3_native_aim *a) { (void)vf3_native_matrix_invert_rigid(a); }
static void op_rotate_x(vf3_native_aim *a) { (void)vf3_native_matrix_rotate_x(a); }
static void op_rotate_y(vf3_native_aim *a) { (void)vf3_native_matrix_rotate_y(a); }
static void op_rotate_z(vf3_native_aim *a) { (void)vf3_native_matrix_rotate_z(a); }
static void op_rotate_sc(vf3_native_aim *a) { (void)vf3_native_matrix_rotate_sc(a); }
static void op_translate_by(vf3_native_aim *a) { (void)vf3_native_matrix_translate_by(a); }

/* 0x8C03C610: frchg; fneg FR8..FR11; frchg; rts.  The two frchg instructions
 * make the negated registers the XF bank, which is a->xm[8..11] here. */
static void op_negate_xf8_11(vf3_native_aim *a)
{
    for (int i = 8; i < 12; ++i) a->xm[i] = -a->xm[i];
}

struct op_entry {
    uint32_t guest;
    native_op_fn fn;
    int target_in_r0;             /* 0 when the leaf writes its own r0 */
};

static const struct op_entry ops[] = {
    { 0x0c03b450u, vf3_native_xform_point, 1 },
    { 0x0c03b4b0u, op_xform_vector, 1 },
    { 0x0c03b530u, vf3_native_matrix_copy, 1 },
    { 0x0c03b620u, vf3_native_matrix_store, 0 },
    { 0x0c03b820u, vf3_native_xf_store, 1 },
    { 0x0c03bd80u, vf3_native_matrix_load, 1 },
    { 0x0c03c0e0u, op_matrix_concat, 1 },
    { 0x0c03c4a0u, vf3_native_matrix_pop, 1 },
    { 0x0c03c4f0u, vf3_native_matrix_push, 1 },
    { 0x0c03c610u, op_negate_xf8_11, 1 },
    { 0x0c03c6c0u, op_rotate_x, 1 },
    { 0x0c03c880u, op_rotate_y, 1 },
    { 0x0c03c940u, op_rotate_z, 1 },
    { 0x0c03c970u, op_rotate_sc, 1 },
    { 0x0c03cbd0u, vf3_native_matrix_set_translation, 1 },
    { 0x0c03cc60u, op_translate_by, 1 },
    { 0x0c03cc90u, vf3_native_vec3_load, 1 },
    { 0x0c03ccb0u, vf3_native_xmtrx_identity, 1 },
};

static int dispatch(vf3_native_aim *a, uint32_t slot)
{
    const uint32_t sp0 = R(15), pr0 = a->pr;
    vf3_aim_set_u32(a, sp0 - 4u, R(14));
    R(15) = sp0 - 4u;

    R(3) = RD(G_CURRENT_NODE);
    const uint32_t node = RD(R(3));
    a->sr = (a->sr & ~1u) | ((node == 0u) ? 1u : 0u);

    if (node == 0u) {
        R(0) = 0u;
        R(14) = RD(R(15)); R(15) += 4u;
        a->pr = pr0;
        return 1;                    /* the rts continues at pr */
    }

    R(0) = slot;
    const uint32_t target = RD(node + slot);
    R(14) = RD(R(15)); R(15) += 4u;  /* the jump's delay slot */
    for (size_t i = 0; i < sizeof ops / sizeof ops[0]; ++i) {
        if (ops[i].guest == (target & 0x1fffffffu)) {
            ops[i].fn(a);
            /* the guest leaves the operation's address in r0 after the tail
             * transfer; none of these matrix leaves overwrites it. */
            if (ops[i].target_in_r0) R(0) = target;
            return 1;                /* the operation returns to pr */
        }
    }
    return 0;                        /* unresolved: keep the edge visible */
}

int vf3_native_matrix_op_dispatch(vf3_native_aim *a) { return dispatch(a, 0x50u); }
int vf3_native_matrix_op_dispatch_38(vf3_native_aim *a) { return dispatch(a, 0x38u); }
