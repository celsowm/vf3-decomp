#ifndef VF3_NATIVE_MOTION_SCRIPT_H
#define VF3_NATIVE_MOTION_SCRIPT_H

/* The timed commands of a motion script, dispatcher 0x8C0AE29C (handler table
 * 0x0C10F2E8).  Each command is an opcode, the frame it is due (u16) and its
 * arguments.  Only the commands that change the words the CPU AI reads, and
 * those whose handlers leave them alone, are handled; the run stops at any
 * other one and says so. */

#include "motion_phase.h"

#include <stddef.h>

typedef enum {
    VF3_SCRIPT_WAITING,   /* the next command is not due, or the script ended */
    VF3_SCRIPT_UNPORTED,  /* stopped at a command this module does not have */
    VF3_SCRIPT_TRUNCATED  /* the script runs past the bytes given */
} vf3_script_result;

/* Run every command due at m->frame.  *flags is the pass's working copy of
 * +72.  *stop receives the offset of the command the run stopped at. */
vf3_script_result vf3_motion_script_run(vf3_motion_state *m,
                                        const uint8_t *script, size_t length,
                                        uint32_t *flags, size_t *stop);

#endif
