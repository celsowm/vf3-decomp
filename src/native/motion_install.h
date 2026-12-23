#ifndef VF3_NATIVE_MOTION_INSTALL_H
#define VF3_NATIVE_MOTION_INSTALL_H

/* Start a motion, 0x8C0AD390: its MOTHEAD.BIN record sets the flag words and
 * the install commands (handler table 0x0C10F3A0) set the phase boundaries and
 * the attack class.  Only the fields of vf3_motion_state are kept.  The frame
 * counter and the motion id are the caller's. */

#include "motion_phase.h"

#include <stddef.h>

/* record/length_bytes: the motion's bytes in MOTHEAD.BIN, header first.
 * frames: the animation's frame count (low 12 bits of its first halfword).
 * global_b868 is the word at 0x0C29B868.  Returns the offset in record of the
 * first timed command, or 0 when the record is short or holds an unknown
 * command. */
size_t vf3_motion_install(vf3_motion_state *m, const uint8_t *record,
                          size_t length_bytes, unsigned motion,
                          uint16_t frames, uint32_t global_b868);

#endif
