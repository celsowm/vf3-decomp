/* node_handler.c - SH-4 0x8C0AB870, the node's handler call, natively.
 *
 * The node's second word indexes a table of handlers behind the pool slot at
 * 0x0C0AB9A0.  The handler receives a five-word frame: itself, the object's
 * first word, the node's two words and the object's float at the signed
 * halfword offset from 0x0C0AB990.  r5 points at the frame's second word.
 * The frame and the pr push are part of the guest's RAM traffic.
 *
 * See docs/re/native_node_handler.md. */
#include "node_handler.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))
#define FBITS(u) vf3_aim_fbits(u)
#define UBITS(f) vf3_aim_ubits(f)

#define G_OFFSET 0x0c0ab990u
#define G_TABLE 0x0c0ab9a0u
#define CONT 0x0c0ab898u

int vf3_native_node_handler(vf3_native_aim *a,
                            vf3_native_node_handler_call call)
{
    const uint32_t sp = R(15), pr0 = a->pr;

    R(15) = sp - 4u;
    WR(R(15), pr0);

    const uint32_t off = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, G_OFFSET);
    a->fr[3] = FBITS(RD(R(4) + off));

    R(15) = sp - 24u;
    R(5) = R(15);
    WR(R(15) + 16u, UBITS(a->fr[3]));
    WR(R(15) + 4u, RD(R(4)));
    WR(R(15) + 8u, RD(R(6)));
    WR(R(15) + 12u, RD(R(6) + 4u));

    const uint32_t index = RD(R(6) + 4u);
    const uint32_t table = RD(G_TABLE);
    R(2) = index << 2;
    const uint32_t target = RD(R(2) + table);
    R(3) = target;
    WR(R(15), target);

    R(5) += 4u;
    a->pr = CONT;
    if (!call || !call(a, target)) return 0;

    R(15) += 20u;
    a->pr = RD(R(15)); R(15) += 4u;
    return 1;
}
