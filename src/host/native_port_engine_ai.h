/* native_port_engine_ai.h - the original engine's CPU opponent run by the
 * readable C (src/native/cpu_ai*.c) instead of its translated routines. */
#ifndef VF3_NATIVE_PORT_ENGINE_AI_H
#define VF3_NATIVE_PORT_ENGINE_AI_H

#include "fight/family_hooks.h"

/* A vf3_family_hook_fn: takes the CPU task's setup and step, and leaves
 * everything else to the engine. */
int vf3_port_engine_ai_hook(uint32_t entry, vf3_matrix_state *s,
                            const vf3_ram_map *ram, int *handled);
/* At its next step each CPU task takes its difficulty row again, after the
 * port has changed the fight number. */
void vf3_port_engine_ai_reload(void);
/* How many times the readable step has run, and which behaviours it ran
 * (bit n for behaviour n). */
unsigned vf3_port_engine_ai_steps(void);
unsigned vf3_port_engine_ai_behaviours(void);

#endif
