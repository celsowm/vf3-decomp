/* native_port_engine.h - the translated retail fight engine as the game's
 * logic (experimental).  The retail scheduler tick decides everything from the
 * pad; the port only reads the fighters back and draws
 * them.  It starts from a snapshot of game memory, which is a local capture
 * and is never shipped (docs/re/native_decomp_port.md). */
#ifndef VF3_NATIVE_PORT_ENGINE_H
#define VF3_NATIVE_PORT_ENGINE_H

#include <stdbool.h>
#include <stdint.h>

#define VF3_PORT_ENGINE_ATTACHMENTS 18

/* What the port reads of one retail actor, in retail world space. */
typedef struct {
    float position[3];                                /* +0x10; y is the floor */
    float matrices[VF3_PORT_ENGINE_ATTACHMENTS][16];  /* +0x180 */
    uint32_t flags, state, traits;                    /* +0x48, +0x4c, +0x18c4 */
    int16_t correction_angle;                         /* +0x1494 */
    uint16_t motion, frame, health;                   /* +0x3c, +0x3e, +0x46 */
    uint8_t kind;                                     /* +0x61 */
} vf3_port_engine_actor;

typedef struct vf3_port_engine vf3_port_engine;

/* NULL, with a message on stderr, when the snapshot cannot be used. */
vf3_port_engine *vf3_port_engine_load(const char *snapshot_path);
void vf3_port_engine_free(vf3_port_engine *engine);
/* Back to the snapshot's frame. */
void vf3_port_engine_restart(vf3_port_engine *engine);

/* The game's sound driver is running: its ring takes the next request at
 * `address`.  Kept across restarts. */
void vf3_port_engine_sound_ring(vf3_port_engine *engine, uint32_t address);

/* The arcade fight number (1 to 9), which sets the CPU's difficulty; 0 keeps
 * the snapshot's.  Takes effect at once and after every restart. */
void vf3_port_engine_fight_number(vf3_port_engine *engine, unsigned number);

/* The retail pad byte for the port's input bits (fight.h). */
uint8_t vf3_port_engine_pad(uint32_t input);
/* Run one field with player one holding `pad`.  False when the tick reached
 * code that is not ported; the engine then stays stopped until a restart. */
bool vf3_port_engine_step(vf3_port_engine *engine, uint8_t pad);
/* Actor 0 is player one, actor 1 the CPU. */
/* The stage byte of the running image (0x0C29B880). */
uint8_t vf3_port_engine_stage(const vf3_port_engine *engine);
void vf3_port_engine_read(const vf3_port_engine *engine, unsigned actor,
                          vf3_port_engine_actor *out);
/* The CPU opponent (native_port_engine_ai.h) and the choice of moves
 * (native_port_engine_moves.h) are the readable C unless a comparison asks
 * for the translated routines. */
void vf3_port_engine_translated(vf3_port_engine *engine, bool translated);
/* The engine's main RAM, VF3_NATIVE_RAM_LEN bytes. */
const uint8_t *vf3_port_engine_ram(const vf3_port_engine *engine);

#endif
