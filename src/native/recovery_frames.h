/* recovery_frames.h - the frames left until a fighter can act again, actor
 * +0x1BCE, as 0x8C0B06A6 computes it for each fighter on every pass.  The CPU
 * AI draws its waits from the opponent's value.  +0x1BCD receives the number
 * of the path that produced it.
 *
 * The routine's second entry, 0x8C0B069C, also stores a word of flags at
 * +0x1414 first.  Nothing the port runs reads it. */
#ifndef VF3_NATIVE_RECOVERY_FRAMES_H
#define VF3_NATIVE_RECOVERY_FRAMES_H

#include <stdint.h>

typedef struct {
    uint32_t flags0, flags72, flags4c;  /* +0, +72, +76 */
    uint16_t motion, frame;             /* +60, +62 */
    uint16_t length;                    /* +0x1A00 */
    uint16_t end_recovery;              /* +0x1A10 */
    int16_t word102;                    /* +102 */
    int16_t word2006;                   /* +0x2006 */
    int16_t word208a;                   /* +0x208A: positive means nothing left */
    uint8_t state3b;                    /* +0x3B */
    uint8_t byte1a22, byte1a66, byte1a67;
} vf3_recovery_input;

/* Returns +0x1BCE and stores +0x1BCD in *path. */
uint16_t vf3_recovery_frames(const vf3_recovery_input *in, uint8_t *path);

#endif
