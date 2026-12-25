/* The readable move selection (native/move_task.h) in place of the translated
 * one inside the running engine.  docs/re/moves.md. */
#ifndef VF3_PORT_ENGINE_MOVES_H
#define VF3_PORT_ENGINE_MOVES_H

#include <stdint.h>

#include "fight/matrix_family.h"

/* 0x8C076B92, the step of the task that picks both fighters' moves.  Returns 0
 * without touching anything for every other entry. */
int vf3_port_engine_moves_hook(uint32_t entry, vf3_matrix_state *s,
                               const vf3_ram_map *ram, int *handled);

/* The same entry for the translated side of a comparison: it only notes the
 * task's record. */
int vf3_port_engine_moves_watch(uint32_t entry, vf3_matrix_state *s,
                                const vf3_ram_map *ram, int *handled);

/* The task's record, 0 before the first frame.  Its word at +20 is where the
 * translation leaves a pointer to its own dead stack frame. */
uint32_t vf3_port_engine_move_context(void);

/* Frames the readable selection ran and the requests it changed. */
unsigned vf3_port_engine_move_steps(void);
unsigned vf3_port_engine_move_requests(void);

#endif
