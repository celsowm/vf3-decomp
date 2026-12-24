#ifndef VF3_NATIVE_RETAIL_CPU_H
#define VF3_NATIVE_RETAIL_CPU_H

/* The retail CPU AI driving the vf3port opponent.  docs/re/cpu_ai_recon.md.
 *
 * The AI itself is the ported retail code (cpu_ai.h).  What it is told about
 * the two fighters is only partly retail: see the list in retail_cpu.c. */

#include "cpu_ai.h"
#include "fight.h"
#include "pair_flags.h"
#include "retail_motion.h"

typedef struct {
    vf3_cpu_brain brain;
    vf3_cpu_env env;
    vf3_cpu_fighter self, foe;
} vf3_retail_cpu;

/* `image` is 1ST_READ.BIN and has to stay loaded. */
void vf3_retail_cpu_init(vf3_retail_cpu *cpu, const uint8_t *image, size_t size);
/* Forget the previous round.  The random seed carries on. */
void vf3_retail_cpu_new_round(vf3_retail_cpu *cpu);
/* One frame.  retail[0] is the player, retail[1] the CPU.  The result is the
 * opponent input mask of vf3_native_fight_step_pair. */
uint32_t vf3_retail_cpu_step(vf3_retail_cpu *cpu, const vf3_native_fight *fight,
                             const vf3_retail_motion retail[2]);
/* Set both fighters' throw_range from the retail pair update. */
void vf3_retail_throw_range(const uint8_t *image, size_t size,
                            vf3_native_fight *fight,
                            const vf3_retail_motion retail[2]);
/* The retail pad byte, unmirrored, as a port input mask. */
uint32_t vf3_retail_cpu_input(uint8_t pad);

#endif
