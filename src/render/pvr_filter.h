#ifndef VF3_PVR_FILTER_H
#define VF3_PVR_FILTER_H

#include <stdint.h>

/* Quantize one corner weight, preserving both axis sums and the total. */
static inline void vf3_pvr_filter_weights(unsigned x, unsigned y, unsigned weights[4])
{
    const unsigned cross = (x * y + 128u) >> 8;
    weights[0] = 256u - x - (y - cross);
    weights[1] = x - cross;
    weights[2] = y - cross;
    weights[3] = cross;
}

/* Convert an 8-bit texel sum with weights totaling 256 to UNORM16. */
static inline uint32_t vf3_pvr_filter_unorm16(uint32_t sum)
{
    return (sum * 257u + 128u) >> 8;
}

#endif
