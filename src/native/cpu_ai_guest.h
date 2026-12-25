/* cpu_ai_guest.h - where the retail game keeps what cpu_ai.h names.  The
 * differential test and the engine read and write the same fields through this
 * one table. */
#ifndef VF3_CPU_AI_GUEST_H
#define VF3_CPU_AI_GUEST_H

#include "cpu_ai.h"

/* Addresses in the game's RAM. */
#define VF3_CPU_GUEST_IMAGE 0x0C010000u    /* 1ST_READ.BIN as loaded */
#define VF3_CPU_GUEST_FIGHTERS 0x0C29BB94u /* the two actor records */
#define VF3_CPU_GUEST_CONTROLS 0x0C29BBACu /* the two control words */
#define VF3_CPU_GUEST_SEED 0x0C29BD74u
#define VF3_CPU_GUEST_SETTING 0x0C11E506u  /* in the image */

/* The task step and the task setup, for the first and the second fighter. */
#define VF3_CPU_GUEST_STEP0 0x0C08B7EAu
#define VF3_CPU_GUEST_STEP1 0x0C08B832u
#define VF3_CPU_GUEST_INIT0 0x0C08B644u
#define VF3_CPU_GUEST_INIT1 0x0C08B664u
#define VF3_CPU_GUEST_SOUND 0x0C0C5D86u    /* r4 = the sound of a level rise */

typedef struct {
    uint32_t brain, self, opponent, control0, control1;
} vf3_cpu_guest_bases;

/* The host byte that holds the guest byte at `address`. */
typedef uint8_t *vf3_cpu_guest_at(void *context, uint32_t address);

/* Read the guest's state into the structs, or with `write` back into it.  The
 * host has to be little-endian, as the guest is.  env->side and env->rom are
 * the caller's; env->sound is the step's answer. */
void vf3_cpu_guest_transfer(vf3_cpu_guest_at *at, void *context, int write,
                            const vf3_cpu_guest_bases *bases,
                            vf3_cpu_brain *brain, vf3_cpu_fighter *self,
                            vf3_cpu_fighter *opponent, vf3_cpu_env *env);

#endif
