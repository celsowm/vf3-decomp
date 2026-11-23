/* gd_service_stub.c - the two loader GD syscalls, natively.
 *
 * The generated bodies read the call number and the BIOS vector pointer from
 * their own literal pools (0x8C0430AC/0x8C0430B0 for GET_CMD_STAT and
 * 0x8C0430C0/0x8C0430C4 for EXEC_SERVER), set r6 = 0, r7 = the call number
 * and tail-call the vector.  The drive state behind the answer is external,
 * so the native port takes an explicit service callback.  No callback means
 * the edge stays unresolved.
 *
 * See docs/re/native_gd_service_stub.md. */
#include "gd_service_stub.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))

#define GET_CALL 0x0c0430acu
#define GET_PTR  0x0c0430b0u
#define EXEC_CALL 0x0c0430c0u
#define EXEC_PTR  0x0c0430c4u

static int stub(vf3_native_aim *a, uint32_t call_slot, uint32_t ptr_slot,
                vf3_native_gd_handler handler)
{
    R(6) = 0u;
    R(7) = RD(call_slot);
    /* the pool holds the address of the word that holds the BIOS entry */
    R(0) = RD(RD(ptr_slot));
    if (!handler || !handler(a, R(7), R(0))) return 0;
    /* a tail transfer: pr and the stack are untouched */
    return 1;
}

int vf3_native_gd_get_cmd_stat_stub(vf3_native_aim *a,
                                    vf3_native_gd_handler handler)
{
    return stub(a, GET_CALL, GET_PTR, handler);
}

int vf3_native_gd_exec_server_stub(vf3_native_aim *a,
                                   vf3_native_gd_handler handler)
{
    return stub(a, EXEC_CALL, EXEC_PTR, handler);
}
