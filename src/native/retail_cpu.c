/* The retail CPU AI driving the vf3port opponent.  docs/re/cpu_ai_recon.md.
 *
 * From retail code through retail_motion.h: motion, frame, flags +0, +72,
 * +76, +0x1A04, attack class, +102, the startup boundary, +0x1B98.
 * From the port: character and the distance between the fighters.
 * Preview stand-ins, because the code that computes them is not ported:
 *   +80        the value seen in every captured idle state
 *   +0x1BCE    only the main path of its writer: frames to the end of recovery
 *   +0x140C/10 distance to the port's ring edge ahead and behind
 *   angles     zero: the port's fighters always face each other
 *   +0x3B, +100, +0x1A7C   zero, so the rules that need them never fire */
#include "retail_cpu.h"

#include <math.h>
#include <string.h>

/* As in the captured Normal Mode fight. */
#define SETTING 1
#define RANK 1
#define PHASE_FLAGS 0x01000000u
#define PHASE_FLAGS4 0x00400000u
#define SYSTEM_FLAGS 0x00040008u
#define FLAGS80_IDLE 0x00080000u
#define MIRRORED 0x40000000u

enum {
    PAD_PUNCH = 0x01, PAD_KICK = 0x02, PAD_GUARD = 0x04, PAD_ESCAPE = 0x08,
    PAD_DOWN = 0x10, PAD_FORWARD = 0x40, PAD_BACK = 0x80
};

void vf3_retail_cpu_new_round(vf3_retail_cpu *cpu)
{
    vf3_cpu_init(&cpu->brain, &cpu->env.rom, SETTING, RANK);
    memset(&cpu->self, 0, sizeof cpu->self);
    memset(&cpu->foe, 0, sizeof cpu->foe);
}

void vf3_retail_cpu_init(vf3_retail_cpu *cpu, const uint8_t *image, size_t size)
{
    memset(cpu, 0, sizeof *cpu);
    cpu->env.rom.data = image;
    cpu->env.rom.size = size;
    cpu->env.rank = RANK;
    cpu->env.phase_flags = PHASE_FLAGS;
    cpu->env.phase_flags4 = PHASE_FLAGS4;
    cpu->env.system_flags = SYSTEM_FLAGS;
    vf3_retail_cpu_new_round(cpu);
}

/* Distance from (x, z) to the ring edge along the unit vector (dx, dz). */
static float edge_distance(float x, float z, float dx, float dz)
{
    const float left = VF3_NATIVE_RING_LEFT * VF3_NATIVE_RING_SCENE_WIDTH;
    const float right = VF3_NATIVE_RING_RIGHT * VF3_NATIVE_RING_SCENE_WIDTH;
    const float rear = VF3_NATIVE_RING_REAR * VF3_NATIVE_RING_SCENE_DEPTH;
    const float front = VF3_NATIVE_RING_FRONT * VF3_NATIVE_RING_SCENE_DEPTH;
    float best = 1000.0f;

    if (dx > 0.0f) best = fminf(best, (right - x) / dx);
    if (dx < 0.0f) best = fminf(best, (left - x) / dx);
    if (dz > 0.0f) best = fminf(best, (front - z) / dz);
    if (dz < 0.0f) best = fminf(best, (rear - z) / dz);
    return fmaxf(best, 0.0f);
}

static void describe(vf3_cpu_fighter *out, const vf3_native_fighter *fighter,
                     const vf3_native_fighter *other, const vf3_motion_state *m)
{
    const float x = fighter->x * VF3_NATIVE_RING_SCENE_WIDTH;
    const float z = fighter->depth * VF3_NATIVE_RING_SCENE_DEPTH;
    float dx = other->x * VF3_NATIVE_RING_SCENE_WIDTH - x;
    float dz = other->depth * VF3_NATIVE_RING_SCENE_DEPTH - z;
    const float distance = hypotf(dx, dz);
    const uint8_t pad = out->pad;
    unsigned end = m->end_recovery;

    if (distance > 0.0f) {
        dx /= distance;
        dz /= distance;
    } else {
        dx = (float)fighter->facing;
        dz = 0.0f;
    }
    if (end == 0u || end > m->length) end = m->length;

    memset(out, 0, sizeof *out);
    out->pad = pad;
    out->character = fighter->fighter_kind;
    out->motion = m->motion;
    out->frame62 = m->frame;
    out->flags0 = m->flags0 & ~MIRRORED; /* so that 0x40 means "advance" */
    out->flags72 = m->flags72;
    out->flags4c = m->flags4c;
    out->flags80 = FLAGS80_IDLE;
    out->flags1a04 = m->transition;
    out->attack_class = m->attack_class;
    out->timer102 = (int16_t)m->word102;
    out->length1a0c = m->end_startup;
    out->word1b98 = m->word1b98;
    out->value1bce = (int16_t)(end > m->frame ? end - m->frame : 0u);
    out->value5c = distance;
    out->value140c = edge_distance(x, z, dx, dz);
    out->value1410 = edge_distance(x, z, -dx, -dz);
}

uint32_t vf3_retail_cpu_input(uint8_t pad)
{
    uint32_t input = 0;

    if ((pad & (PAD_PUNCH | PAD_GUARD)) == (PAD_PUNCH | PAD_GUARD)) {
        input |= VF3_NATIVE_THROW;
    } else {
        if (pad & PAD_PUNCH) input |= VF3_NATIVE_PUNCH;
        if (pad & PAD_GUARD) input |= VF3_NATIVE_GUARD;
    }
    if (pad & PAD_KICK) input |= VF3_NATIVE_KICK;
    if (pad & PAD_FORWARD) input |= VF3_NATIVE_MOVE_RIGHT;
    if (pad & PAD_BACK) input |= VF3_NATIVE_MOVE_LEFT;
    /* Preview: the port has no jump or crouch, only a step in depth. */
    if (pad & PAD_ESCAPE)
        input |= (pad & PAD_DOWN) ? VF3_NATIVE_MOVE_FWD : VF3_NATIVE_MOVE_BACK;
    return input;
}

uint32_t vf3_retail_cpu_step(vf3_retail_cpu *cpu, const vf3_native_fight *fight,
                             const vf3_retail_motion retail[2])
{
    if (fight->phase != VF3_NATIVE_FIGHT) return 0;
    describe(&cpu->self, &fight->cpu, &fight->player, &retail[1].state);
    describe(&cpu->foe, &fight->player, &fight->cpu, &retail[0].state);
    vf3_cpu_step(&cpu->brain, &cpu->self, &cpu->foe, &cpu->env);
    return vf3_retail_cpu_input(cpu->self.pad);
}
