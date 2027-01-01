/* The sounds of the real fight: the game numbers them, and its tables name
 * the bank and the track.  Music, effects, voices and the announcer all come
 * from the disc's banks in the asset archive. */
#ifndef VF3_NATIVE_PORT_SOUND_H
#define VF3_NATIVE_PORT_SOUND_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "asset_pack.h"
#include "dtpk_player.h"

/* What the announcer says, by the game's numbers. */
enum {
    VF3_SAY_ROUND_1 = 0x23, VF3_SAY_DOUBLE_KO = 0x2d, VF3_SAY_EXCELLENT = 0x2e,
    VF3_SAY_READY = 0x34, VF3_SAY_GO = 0x31, VF3_SAY_KO = 0x32,
    VF3_SAY_RING_OUT = 0x38, VF3_SAY_TIME_UP = 0x39
};

typedef struct {
    DtpkEffects *effects;
    DtpkPlayer *music;
    const uint8_t *program; /* borrowed: 1ST_READ.BIN */
    size_t program_size;
} vf3_port_sound;

/* Load a match's banks and start its music.  False leaves it closed. */
bool vf3_port_sound_match(vf3_port_sound *sound, vf3_asset_pack *pack, const void *program,
                          size_t program_size, uint8_t stage, const uint8_t kinds[2]);
void vf3_port_sound_play(vf3_port_sound *sound, uint32_t number);
void vf3_port_sound_mix(vf3_port_sound *sound, float *stereo, size_t frames, float music_gain);
void vf3_port_sound_close(vf3_port_sound *sound);

#endif
