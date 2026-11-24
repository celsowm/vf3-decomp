/* gd_status_wrapper.c - SH-4 0x8C0432DE, GET_CMD_STAT with loader codes,
 * natively.
 *
 * r4 = request id, r5 = pointer to the result word.  The BIOS stub at
 * 0x8C0430A0 fills a 16-byte quad (error, error1, size, wait) on the stack
 * and answers a status, which this wrapper translates into loader result
 * codes.  The BIOS call is an explicit callback.
 *
 * See docs/re/native_gd_status_wrapper.md. */
#include "gd_status_wrapper.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_BIOS 0x0c043340u
#define CONT_BIOS 0x0c0432ecu
#define STATUS_ERROR 0xffffffffu

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_gd_status_wrapper(vf3_native_aim *a,
                                 vf3_native_gd_status_cb bios)
{
    const uint32_t sp = R(15), pr0 = a->pr, f = sp - 24u;
    const uint32_t result_ptr = R(5);
    uint32_t status;

    WR(sp - 4u, R(14));
    R(14) = result_ptr;
    WR(sp - 8u, pr0);
    R(3) = RD(G_BIOS);
    R(15) = f;
    R(5) = f;
    a->pr = CONT_BIOS;
    if (!bios || !bios(a)) return 0;

    R(4) = R(0);
    R(0) = R(4);
    R(5) = RD(f + 8u);
    R(6) = 4u;
    status = R(4);
    set_t(a, status == STATUS_ERROR);
    if (status == STATUS_ERROR) {
        /* the error arm's indirect jump table cannot be reproduced from the
         * image; fail closed rather than answer a made-up code */
        return 0;
    }
    set_t(a, status >= 0u && status <= 4u);
    if (status == 0u) R(4) = 0u;
    else if (status == 1u) { R(4) = R(6); WR(R(14), R(5)); }
    else if (status == 2u) { R(4) = 1u; WR(R(14), R(5)); }
    else if (status == 3u) R(4) = 7u;
    else if (status == 4u) R(4) = R(6);

    R(15) = sp;
    R(0) = R(4);
    R(14) = RD(sp - 4u);
    a->pr = pr0;
    return 1;
}
