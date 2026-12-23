#ifndef VF3_NATIVE_MOTION_PHASE_H
#define VF3_NATIVE_MOTION_PHASE_H

/* The per-frame update of the running motion, 0x8C0AE18A..0x8C0AE238, and the
 * end of the script pass, 0x8C0AF728.  Together they keep the fighter's flag
 * words, which are inputs of the CPU AI, up to date between script commands. */

#include <stdint.h>

typedef struct {
    uint32_t flags0;             /* actor +0 */
    uint32_t flags72;            /* +72 */
    uint32_t flags4c;            /* +76 */
    uint32_t transition;         /* +0x1A04 */
    uint32_t word52;             /* +52 */
    uint32_t word1bd0, word1bd4; /* copied to +52 when a phase ends, if set */
    uint32_t speed36, speed44;   /* floats at +36 and +44, as bits */
    uint16_t word102, word2006;  /* +102 and +0x2006 */
    /* set when a motion is installed (motion_install.h) */
    uint16_t length;             /* +0x1A00, frames of animation */
    uint16_t next_motion;        /* +0x1A02 */
    uint8_t attack_class;        /* +0x1A21 */
    uint16_t angle;              /* +30 */
    uint16_t frame;              /* +62 */
    uint16_t end_startup;        /* +0x1A0C */
    uint16_t end_active;         /* +0x1A0E */
    uint16_t end_recovery;       /* +0x1A10 */
    uint16_t late_frame;         /* +0x1A42, zero when the motion has none */
    uint32_t flags1a38;          /* +0x1A38, range bits of the motion */
    int16_t timer1a40;           /* +0x1A40, last frame they apply on */
    uint8_t phase;               /* +99 */
    /* kept by motion_advance.h */
    uint16_t motion;             /* +60 */
    uint16_t fraction;           /* +64, 1/65536 of a frame */
    uint16_t rate;               /* +66, 1/256 frames per update */
    uint16_t updates;            /* +68 */
    uint16_t turn;               /* +0x1A2A, added to the angle */
    uint16_t face;               /* +0x1494, angle towards the opponent */
    uint8_t rate_locked;         /* +0x203A */
    uint32_t word1b98;           /* +0x1B98 */
} vf3_motion_state;

/* Advance the phase for the current frame.  It works on *flags, the pass's
 * working copy of +72, which the script commands also change. */
void vf3_motion_phase(vf3_motion_state *m, uint32_t *flags);

/* Finish the pass and store the working copy.  globals are the words at
 * 0x0C29B864 and 0x0C29B868.  Returns nonzero when the guest also turns the
 * root offset (+16, +24) here, which is left to the caller. */
int vf3_motion_script_end(vf3_motion_state *m, uint32_t flags,
                          uint32_t global_b864, uint32_t global_b868);

#endif
