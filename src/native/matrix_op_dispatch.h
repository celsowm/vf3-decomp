/* matrix_op_dispatch.h - native ports of 0x8C035CE8 and 0x8C035C60.
 *
 * Both dispatch the operation named in the current node's word at +0x50
 * (resp. +0x38) to the native matrix library.  See matrix_op_dispatch.c and
 * docs/re/native_matrix_op_dispatch.md. */
#ifndef VF3_NATIVE_MATRIX_OP_DISPATCH_H
#define VF3_NATIVE_MATRIX_OP_DISPATCH_H

#include "aim_math.h"

/* Returns 1 when the named operation was served natively, 0 for an unknown
 * target (which must remain visible as an unresolved dynamic edge). */
int vf3_native_matrix_op_dispatch(vf3_native_aim *a);
int vf3_native_matrix_op_dispatch_38(vf3_native_aim *a);

#endif
