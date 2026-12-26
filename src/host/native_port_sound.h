/* The sound of a match the original engine runs: the game's own AICA driver
 * (SNDDRV.BIN on the ARM7 model) with the match's sound banks.  The engine's
 * tick writes its requests straight into the driver's ring in sound RAM, so
 * one driver exists at a time and it runs on the engine's thread. */
#ifndef VF3_NATIVE_PORT_SOUND_H
#define VF3_NATIVE_PORT_SOUND_H

#include <stdbool.h>
#include <stdint.h>

enum { VF3_PORT_SOUND_FIELD_FRAMES = 735 }; /* 44.1 kHz stereo over 1/60 s */

/* Boots the driver, loads the banks of this stage and pair of fighters as the
 * game's tables give them and starts the stage's music.  gamedata is the
 * directory with the disc's files.  False, with a message on stderr, when a
 * file is missing or the driver does not take the banks. */
bool vf3_port_sound_open(const char *gamedata, uint8_t stage, uint8_t player, uint8_t opponent);

/* Where the game's next request goes, in the game's own address form; the
 * engine keeps it at 0x0C19E218. */
uint32_t vf3_port_sound_ring(void);

/* One field of the driver's output. */
void vf3_port_sound_render(int16_t pcm[VF3_PORT_SOUND_FIELD_FRAMES * 2]);

#endif
