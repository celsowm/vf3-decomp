#include "recovery_frames.h"

/* The frame on which the motion stops holding the fighter: its recovery end,
 * or its length when it has none or ends before it. */
static int32_t last_busy_frame(const vf3_recovery_input *in)
{
    const uint16_t end = in->end_recovery;

    return end && in->length >= end ? end : in->length;
}

/* 0x8C0B083E: a motion that runs out, with its extra frames. */
static int32_t until_end(const vf3_recovery_input *in, uint8_t *path)
{
    const int32_t end = last_busy_frame(in);
    int32_t left;

    *path = 8;
    if (in->frame > end) return 0;
    left = end - in->frame;
    if (in->flags72 & 0x20000u) {
        *path = 9;
        left += in->word2006; /* plus +102, which is zero on this path */
    }
    return left;
}

/* 0x8C0B07B4 */
static int32_t until_end_1000(const vf3_recovery_input *in, uint8_t *path)
{
    const int32_t end = last_busy_frame(in);
    int32_t left;

    *path = 4;
    if (in->frame > end) return 0;
    left = end - in->frame;
    *path = 12;
    if (in->flags72 & 0x20000u) {
        *path = 5;
        left += in->byte1a22 + in->word2006;
    }
    return left;
}

/* +102 is set: it counts, and some states add what the motion has left. */
static int32_t held(const vf3_recovery_input *in, uint8_t *path)
{
    const int32_t rest = in->end_recovery - in->frame; /* the raw +0x1A10 */
    int32_t left = in->word102 > 0 ? in->word102 : 0;

    if (in->flags72 & 0x8000u) {
        *path = 2;
        if (!(in->flags72 & 0x400000u)) {
            *path = 3;
            left += rest;
        }
    } else {
        *path = 1;
        if (in->flags72 & 0x20000u) {
            *path = 3;
            left += rest;
        }
    }
    return left;
}

/* +102 is zero: the fighter's state picks the count. */
static int32_t free_running(const vf3_recovery_input *in, uint8_t *path)
{
    const uint32_t flags = in->flags72;

    if (in->state3b == 26u) {
        if (in->motion == 0x638u) return until_end(in, path);
        const int32_t last = in->byte1a67 + 1;
        *path = 7;
        return (last - in->frame) + (last - in->byte1a66 + 2);
    }
    if (flags & 0x1000u) return until_end_1000(in, path);
    if (in->flags4c & 0x2000u) {
        *path = 13;
        return 0;
    }
    if ((in->flags0 & 0x08000000u) || (flags & 0x10000u))
        return until_end(in, path);
    if (flags & 0x8000u) return 0; /* the path byte stays zero */
    if (flags & (0x20000u | 0x80000u | 0x80000000u)) return until_end(in, path);
    *path = 10;
    return 0;
}

uint16_t vf3_recovery_frames(const vf3_recovery_input *in, uint8_t *path)
{
    int32_t left;

    *path = 0;
    if (in->word208a > 0) return 0;
    left = in->word102 ? held(in, path) : free_running(in, path);
    return (uint16_t)(left > 0 ? left : 0);
}
