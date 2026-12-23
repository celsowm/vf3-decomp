#include "motion_header.h"

static uint32_t read_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

int vf3_motion_header_read(const uint8_t *mothead, size_t size, uint16_t motion,
                           uint32_t phase4, vf3_motion_header *out)
{
    size_t row, at;
    uint32_t flags;

    if (motion == 0) return 0;
    row = (size_t)(motion - 1u) * 4u;
    if (row + 4u > size) return 0;
    at = read_u32(mothead + row);
    if (at > size || size - at < 12u) return 0;

    out->transition = read_u32(mothead + at);
    flags = out->transition & ~UINT32_C(0x400);
    if (flags & UINT32_C(0x1000)) flags &= ~UINT32_C(0x20000);
    out->flags72 = flags;

    out->flags4c = read_u32(mothead + at + 8u);
    if ((phase4 & UINT32_C(0x000C0000)) && (motion == 0x40u || motion == 0x780u))
        out->flags4c |= UINT32_C(0x8000);

    out->word1a18 = (uint16_t)(mothead[at + 4u] | mothead[at + 5u] << 8);
    out->word1a1a = (uint16_t)(mothead[at + 6u] | mothead[at + 7u] << 8);
    out->script = at + 12u;
    return 1;
}
