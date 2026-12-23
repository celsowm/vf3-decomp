#ifndef VF3_NATIVE_MOTION_HEADER_H
#define VF3_NATIVE_MOTION_HEADER_H

/* The per-motion record of MOTHEAD.BIN, as the motion installer 0x0C0AD390
 * copies it into a fighter.  These are inputs of the CPU AI. */

#include <stddef.h>
#include <stdint.h>

typedef struct {
    uint32_t transition; /* actor +0x1A04, as stored in the file */
    uint32_t flags72;    /* actor +72 at installation; the motion changes it later */
    uint32_t flags4c;    /* actor +76 (and +0x1A08), likewise */
    uint16_t word1a18, word1a1a;
    size_t script;       /* file offset of the motion's event script */
} vf3_motion_header;

/* Motion ids count from one.  phase4 is the word at 0x0C29B868.  Returns 0 for
 * id zero or a record outside the file. */
int vf3_motion_header_read(const uint8_t *mothead, size_t size, uint16_t motion,
                           uint32_t phase4, vf3_motion_header *out);

#endif
