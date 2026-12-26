#ifndef VF3_NATIVE_PORT_ENGINE_PLAY_H
#define VF3_NATIVE_PORT_ENGINE_PLAY_H

#include <stdbool.h>
#include <stdint.h>

#include "fight.h"
#include "native_port_engine.h"

/* The original fight engine as the game: the retail fight tick on its own
 * thread, one field ahead of the drawing. */
typedef struct vf3_engine_play vf3_engine_play;

/* Loads the snapshot, puts *fight at the start of its round and starts the
 * first field.  fight_number is the arcade fight, or 0 for the snapshot's.  With stop_on_failure a field that reaches unported code fails;
 * otherwise the round restarts.  gamedata is the directory with the disc's
 * files, which the match's sound comes from; without them it is silent.
 * Returns NULL, with a message, on failure. */
vf3_engine_play *vf3_engine_play_open(const char *snapshot, const char *gamedata,
                                      vf3_native_fight *fight,
                                      unsigned fight_number, bool stop_on_failure);
void vf3_engine_play_close(vf3_engine_play *play);

/* The field's sound, VF3_PORT_SOUND_FIELD_FRAMES stereo frames, as of the last
 * open or step; NULL when this match has no sound. */
const int16_t *vf3_engine_play_sound(const vf3_engine_play *play);

/* Waits for the field in flight, copies its result into *fight and the
 * actors, and starts the next one with this input.  *restarted means the
 * fighters are back at the round start. */
bool vf3_engine_play_step(vf3_engine_play *play, vf3_native_fight *fight,
                          uint32_t input, uint32_t pressed, bool *restarted);

/* The stage the snapshot was taken on. */
uint8_t vf3_engine_play_stage(const vf3_engine_play *play);

/* The two fighters of the last field handed over by open or step. */
const vf3_port_engine_actor *vf3_engine_play_actors(const vf3_engine_play *play);

#endif
