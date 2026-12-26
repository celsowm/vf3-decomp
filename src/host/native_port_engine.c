/* native_port_engine.c - see native_port_engine.h. */
#include "native_port_engine.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/native_frame.h"
#include "fight/native_tick.h"
#include "native/fight.h"
#include "native_port_engine_ai.h"
#include "native_port_engine_moves.h"

#define ACTOR_POINTERS 0x0C29BB94u /* the two fighters' actor records */
#define ACTOR_BYTES    0x23A8u
#define PLAYER_PAD     0x0C29B99Du /* player one's buttons for the tick */
#define FIGHT_GBR      0x0C16B880u
#define FIGHT_NUMBER   0x0C29BCEFu /* the arcade fight, from 1 */
#define SOUND_RING     0x0C19E218u /* where the game's next sound request goes */

struct vf3_port_engine {
    uint8_t *ram, *start; /* the running image and the snapshot's */
    uint32_t regs[37], xf[16];
    uint32_t actors[2];   /* offsets into ram */
    vf3_native_frame frame;
    bool stopped, translated, sound;
    unsigned fight_number; /* 0: the snapshot's */
    vf3_native_tick_result result;
};

static uint32_t offset_of(uint32_t address) { return (address & 0x1FFFFFFFu) - VF3_NATIVE_RAM_BASE; }

static void apply_fight_number(vf3_port_engine *engine)
{
    if (!engine->fight_number)
        return;
    engine->ram[offset_of(FIGHT_NUMBER)] = (uint8_t)engine->fight_number;
    vf3_port_engine_ai_reload();
}

void vf3_port_engine_fight_number(vf3_port_engine *engine, unsigned number)
{
    engine->fight_number = number;
    apply_fight_number(engine);
}

void vf3_port_engine_sound_ring(vf3_port_engine *engine, uint32_t address)
{
    engine->sound = true;
    memcpy(engine->ram + offset_of(SOUND_RING), &address, sizeof address);
}

void vf3_port_engine_restart(vf3_port_engine *engine)
{
    /* The driver plays on across the restart, so its ring position stays. */
    uint32_t ring = 0;
    if (engine->sound)
        memcpy(&ring, engine->ram + offset_of(SOUND_RING), sizeof ring);
    memcpy(engine->ram, engine->start, VF3_NATIVE_RAM_LEN);
    if (engine->sound)
        vf3_port_engine_sound_ring(engine, ring);
    vf3_native_set_xf(engine->xf);
    vf3_native_frame_init(&engine->frame, engine->ram);
    engine->stopped = false;
    apply_fight_number(engine);
}

vf3_port_engine *vf3_port_engine_load(const char *snapshot_path)
{
    vf3_port_engine *engine = calloc(1, sizeof *engine);
    if (!engine)
        return NULL;
    if (!vf3_native_load_snapshot(snapshot_path, 0, engine->regs, &engine->start) ||
        !(engine->ram = malloc(VF3_NATIVE_RAM_LEN))) {
        fprintf(stderr, "vf3port: cannot read the engine snapshot %s\n", snapshot_path);
        vf3_port_engine_free(engine);
        return NULL;
    }
    vf3_native_get_xf(engine->xf);
    for (unsigned i = 0; i < 2; ++i) {
        uint32_t address;
        memcpy(&address, engine->start + offset_of(ACTOR_POINTERS + 4u * i), sizeof address);
        engine->actors[i] = offset_of(address);
        if (engine->actors[i] > VF3_NATIVE_RAM_LEN - ACTOR_BYTES) {
            fprintf(stderr, "vf3port: %s is not a fight snapshot\n", snapshot_path);
            vf3_port_engine_free(engine);
            return NULL;
        }
    }
    vf3_port_engine_restart(engine);
    return engine;
}

void vf3_port_engine_free(vf3_port_engine *engine)
{
    if (!engine)
        return;
    free(engine->ram);
    free(engine->start);
    free(engine);
}

uint8_t vf3_port_engine_pad(uint32_t input)
{
    static const struct { uint32_t port; uint8_t retail; } buttons[] = {
        {VF3_NATIVE_PUNCH, 0x01}, {VF3_NATIVE_KICK, 0x02}, {VF3_NATIVE_GUARD, 0x04},
        {VF3_NATIVE_ESCAPE, 0x08}, {VF3_NATIVE_MOVE_FWD, 0x10}, {VF3_NATIVE_MOVE_BACK, 0x20},
        {VF3_NATIVE_MOVE_RIGHT, 0x40}, {VF3_NATIVE_MOVE_LEFT, 0x80},
        {VF3_NATIVE_THROW, 0x05}, /* punch and guard together */
    };
    uint8_t pad = 0;
    for (size_t i = 0; i < sizeof buttons / sizeof buttons[0]; ++i)
        if (input & buttons[i].port)
            pad |= buttons[i].retail;
    return pad;
}

/* The routines the engine runs as readable C instead of the translation. */
static int readable_ports(uint32_t entry, vf3_matrix_state *s,
                          const vf3_ram_map *ram, int *handled)
{
    const int ok = vf3_port_engine_moves_hook(entry, s, ram, handled);
    if (*handled)
        return ok;
    return vf3_port_engine_ai_hook(entry, s, ram, handled);
}

bool vf3_port_engine_step(vf3_port_engine *engine, uint8_t pad)
{
    if (engine->stopped)
        return false;
    vf3_native_frame_begin(&engine->frame, engine->ram);
    engine->ram[offset_of(PLAYER_PAD)] = pad;
    vf3_native_tick_override = engine->translated ? vf3_port_engine_moves_watch : readable_ports;
    vf3_native_tick_run(engine->ram, engine->regs, VF3_NATIVE_SCHED_ENTRY, FIGHT_GBR,
                        &engine->result);
    if (engine->result.ok && !engine->result.unowned_calls)
        return true;
    fprintf(stderr, "vf3port: the engine stopped at %08x (unowned %u, first %08x)\n",
            engine->result.failed_pc, engine->result.unowned_calls, engine->result.first_unowned);
    engine->stopped = true;
    return false;
}

uint8_t vf3_port_engine_stage(const vf3_port_engine *engine)
{
    return engine->ram[offset_of(0x0C29B880u)];
}

void vf3_port_engine_read(const vf3_port_engine *engine, unsigned actor,
                          vf3_port_engine_actor *out)
{
    const uint8_t *a = engine->ram + engine->actors[actor & 1u];
    memcpy(out->position, a + 0x10, sizeof out->position);
    memcpy(out->matrices, a + 0x180, sizeof out->matrices);
    memcpy(&out->flags, a + 0x48, sizeof out->flags);
    memcpy(&out->state, a + 0x4C, sizeof out->state);
    memcpy(&out->traits, a + 0x18C4, sizeof out->traits);
    memcpy(&out->correction_angle, a + 0x1494, sizeof out->correction_angle);
    memcpy(&out->motion, a + 0x3C, sizeof out->motion);
    memcpy(&out->frame, a + 0x3E, sizeof out->frame);
    memcpy(&out->health, a + 0x46, sizeof out->health);
    out->kind = a[0x61];
}

void vf3_port_engine_translated(vf3_port_engine *engine, bool translated)
{
    engine->translated = translated;
}

const uint8_t *vf3_port_engine_ram(const vf3_port_engine *engine)
{
    return engine->ram;
}
