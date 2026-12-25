/* The retail CPU AI driving the vf3port opponent.  docs/re/cpu_ai_recon.md.
 *
 * From retail code through retail_motion.h: motion, frame, flags +0, +72,
 * +76, +0x1A04, +0x1A38, attack class, +102, the startup and active
 * boundaries, +0x1B98.
 * From retail code through pair_flags.h: +80, +0x1A7C, +0x5C.
 * From the port: character and positions, with each fighter turned to the
 * other one.
 * Preview stand-ins, because the code that computes them is not ported:
 *   +0x1BCE      only the main path of its writer: frames to end of recovery
 *   +0x140C/10   distance to the port's ring edge ahead and behind
 *   +30, +0x6A, +0x1394, +0x3B, +100, +0x1A76, +0x1A78, +0x23A5   zero */
#include "retail_cpu.h"

#include <math.h>
#include <string.h>

/* As in the captured Normal Mode fight. */
#define SETTING 1
#define RANK 1
#define PHASE_FLAGS 0x01000000u
#define PHASE_FLAGS4 0x00400000u
#define SYSTEM_FLAGS 0x00040008u
/* the human side's control word; the CPU's own is 0 */
#define CONTROL_HUMAN 0x0000000Au
/* 0x0C29B864 and byte 52 behind 0x0C29BBA0, as captured in the same fight */
#define GLOBAL_B864 0x01000000u
#define STAGE_BYTE52 0u
/* per-character range records, +12/+16/+20 are the three ranges */
#define RANGE_TABLE 0x0C11D8E8u
#define IMAGE_BASE 0x0C010000u
#define DEPTH_SLACK 0.5f /* retail units */
#define MIRRORED 0x40000000u
#define CATCH_BIT 0x00800000u /* of +0x50 */

enum {
    PAD_PUNCH = 0x01, PAD_KICK = 0x02, PAD_GUARD = 0x04, PAD_ESCAPE = 0x08,
    PAD_DOWN = 0x10, PAD_FORWARD = 0x40, PAD_BACK = 0x80
};

void vf3_retail_cpu_new_round(vf3_retail_cpu *cpu)
{
    memset(&cpu->brain, 0, sizeof cpu->brain); /* a fresh task */
    vf3_cpu_init(&cpu->brain, &cpu->env);
    memset(&cpu->self, 0, sizeof cpu->self);
    memset(&cpu->foe, 0, sizeof cpu->foe);
}

void vf3_retail_cpu_init(vf3_retail_cpu *cpu, const uint8_t *image, size_t size)
{
    memset(cpu, 0, sizeof *cpu);
    cpu->env.rom.data = image;
    cpu->env.rom.size = size;
    cpu->env.setting = SETTING;
    cpu->env.rank = RANK;
    cpu->env.control[0] = CONTROL_HUMAN;
    cpu->env.side = 1; /* the CPU is the second fighter */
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

static float image_float(const uint8_t *image, size_t size, uint32_t address)
{
    float value = 0.0f;
    const uint32_t at = address - IMAGE_BASE;
    if (address >= IMAGE_BASE && at + 4u <= size)
        memcpy(&value, image + at, 4);
    return value;
}

/* One fighter as 0x8C0B08A4 sees it.  `yaw` is the retail angle of the
 * fighter: the direction from the other one to it. */
static void place(const uint8_t *image, size_t size, vf3_pair_fighter *out,
                  const vf3_native_fighter *fighter, const vf3_motion_state *m,
                  uint16_t yaw)
{
    uint32_t record = 0;
    const uint32_t entry = RANGE_TABLE - IMAGE_BASE +
                           4u * (uint32_t)fighter->fighter_kind;
    if (entry + 4u <= size)
        memcpy(&record, image + entry, 4);

    memset(out, 0, sizeof *out);
    out->flags0 = m->flags0 & ~MIRRORED;
    out->flags72 = m->flags72;
    out->flags4c = m->flags4c;
    out->flags1a38 = m->flags1a38;
    out->motion = m->motion;
    out->frame = m->frame;
    out->facing = yaw;
    out->face = yaw;
    out->bearing1942 = (uint16_t)(yaw + 0x8000u);
    out->end_startup = m->end_startup;
    out->end_active = m->end_active;
    out->timer1a40 = m->timer1a40;
    out->byte96 = out->byte97 = fighter->fighter_kind;
    out->root_x = out->body[0] = fighter->x * VF3_NATIVE_RING_SCENE_WIDTH;
    out->root_z = out->body[2] = fighter->depth * VF3_NATIVE_RING_SCENE_DEPTH;
    out->range_near = image_float(image, size, record + 12u);
    out->range_mid = image_float(image, size, record + 16u);
    out->range_far = image_float(image, size, record + 20u);
}

static void describe(vf3_cpu_fighter *out, const vf3_native_fighter *fighter,
                     const vf3_motion_state *m, const vf3_pair_fighter *pair,
                     float ahead_x, float ahead_z)
{
    const uint8_t pad = out->pad;
    unsigned end = m->end_recovery;

    if (end == 0u || end > m->length) end = m->length;

    memset(out, 0, sizeof *out);
    out->pad = pad;
    out->character = fighter->fighter_kind;
    out->motion = m->motion;
    out->frame62 = m->frame;
    out->flags0 = m->flags0 & ~MIRRORED; /* so that 0x40 means "advance" */
    out->flags72 = m->flags72;
    out->flags4c = m->flags4c;
    out->flags80 = pair->flags80;
    out->flags1a04 = m->transition;
    out->flags1a7c = pair->flags1a7c;
    out->attack_class = m->attack_class;
    out->timer102 = (int16_t)m->word102;
    out->length1a0c = m->end_startup;
    out->word1b98 = m->word1b98;
    out->value1bce = (int16_t)(end > m->frame ? end - m->frame : 0u);
    out->value5c = pair->distance;
    out->value140c = edge_distance(pair->root_x, pair->root_z, ahead_x, ahead_z);
    out->value1410 = edge_distance(pair->root_x, pair->root_z,
                                   -ahead_x, -ahead_z);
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

/* The pair update for both fighters.  The unit vector from the CPU to the
 * player comes back in toward[], their distance in the result. */
static float pair_update(const uint8_t *image, size_t size,
                         const vf3_native_fight *fight,
                         const vf3_retail_motion retail[2],
                         vf3_pair_fighter *self, vf3_pair_fighter *foe,
                         float toward[2])
{
    float dx = (fight->player.x - fight->cpu.x) * VF3_NATIVE_RING_SCENE_WIDTH;
    float dz = (fight->player.depth - fight->cpu.depth) *
               VF3_NATIVE_RING_SCENE_DEPTH;
    const float length = hypotf(dx, dz);
    if (length > 0.0f) {
        dx /= length;
        dz /= length;
    } else {
        dx = (float)fight->cpu.facing;
        dz = 0.0f;
    }
    const uint16_t yaw =
        (uint16_t)(int32_t)lrintf(atan2f(-dx, -dz) * (32768.0f / 3.14159265f));

    place(image, size, self, &fight->cpu, &retail[1].state, yaw);
    place(image, size, foe, &fight->player, &retail[0].state,
          (uint16_t)(yaw + 0x8000u));
    vf3_pair_env env = { GLOBAL_B864, STAGE_BYTE52, image, (uint32_t)size };
    /* The motion records the fighters do not keep between frames are zero,
     * so both calls can start from a fresh description. */
    (void)vf3_pair_flags(self, foe, &env);
    (void)vf3_pair_flags(foe, self, &env);
    toward[0] = dx;
    toward[1] = dz;
    return length;
}

void vf3_retail_throw_range(const uint8_t *image, size_t size,
                            vf3_native_fight *fight,
                            const vf3_retail_motion retail[2])
{
    vf3_pair_fighter self, foe;
    float toward[2];
    (void)pair_update(image, size, fight, retail, &self, &foe, toward);
    fight->player.throw_range = (foe.flags80 & CATCH_BIT)
        ? VF3_NATIVE_THROW_IN_RANGE : VF3_NATIVE_THROW_OUT_OF_RANGE;
    fight->cpu.throw_range = (self.flags80 & CATCH_BIT)
        ? VF3_NATIVE_THROW_IN_RANGE : VF3_NATIVE_THROW_OUT_OF_RANGE;
}

uint32_t vf3_retail_cpu_step(vf3_retail_cpu *cpu, const vf3_native_fight *fight,
                             const vf3_retail_motion retail[2])
{
    if (fight->phase != VF3_NATIVE_FIGHT) return 0;

    vf3_pair_fighter self, foe;
    float toward[2];
    const float length = pair_update(cpu->env.rom.data, cpu->env.rom.size,
                                     fight, retail, &self, &foe, toward);
    const float dx = toward[0], dz = toward[1];

    describe(&cpu->self, &fight->cpu, &retail[1].state, &self, dx, dz);
    describe(&cpu->foe, &fight->player, &retail[0].state, &foe, -dx, -dz);
    vf3_cpu_step(&cpu->brain, &cpu->self, &cpu->foe, &cpu->env);
    uint32_t input = vf3_retail_cpu_input(cpu->self.pad);
    /* Preview: the port walks along one axis at a time, retail walks along
     * the line between the fighters.  Add the depth step that closes (or
     * opens) that line, or the two can stay apart in depth for good. */
    const uint32_t walk = cpu->self.pad & (PAD_FORWARD | PAD_BACK);
    const float deep = dz * length;
    /* Not with a button: a command reads the exact direction. */
    if (walk && !(cpu->self.pad & (PAD_ESCAPE | PAD_PUNCH | PAD_KICK)) && fabsf(deep) > DEPTH_SLACK)
        input |= (deep > 0.0f) == (walk == PAD_FORWARD) ? VF3_NATIVE_MOVE_FWD
                                                       : VF3_NATIVE_MOVE_BACK;
    return input;
}
