/* flush.c - native 0x8C04B9AC, the stream flush.
 *
 * Transcribed from the generated body (motion_adapters_0.c).  A call-free leaf:
 * r4 -> the output state; when its first word is 1, a 0 byte is written at the
 * stream pointer (state+4).  Leaves r0 = the state's first word. */
#include "flush.h"
#include <stdint.h>

#define R(n) (a->r[(n)])

void vf3_native_flush(vf3_native_aim *a)
{
    const uint32_t r4 = R(4);
    const uint32_t r0 = vf3_aim_u32(a, r4);
    R(0) = r0;
    a->sr = (a->sr & ~1u) | ((r0 == 1u) ? 1u : 0u);
    if (r0 == 1u) {
        const uint32_t r2 = vf3_aim_u32(a, r4 + 4u);
        R(2) = r2;
        R(3) = 0u;
        vf3_aim_set_u8(a, r2, 0u);
    }
}