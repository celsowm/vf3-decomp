#ifndef VF3_NATIVE_PORT_AUDIO_H
#define VF3_NATIVE_PORT_AUDIO_H

#include <SDL3/SDL.h>

#include "asset_pack.h"
#include "dtpk_player.h"
#include "fight.h"
#include "native_port_sound.h"

enum {
    VF3_PORT_AUDIO_RATE = 44100,
    VF3_PORT_AUDIO_VOICES = 12,
    VF3_PORT_AUDIO_CLIPS = 11
};

typedef struct {
    float *samples;
    size_t frames;
} vf3_port_audio_clip;

typedef struct {
    const vf3_port_audio_clip *clip;
    size_t frame;
    float left, right;
} vf3_port_audio_voice;

typedef struct {
    SDL_AudioStream *stream;
    vf3_port_audio_clip clips[VF3_PORT_AUDIO_CLIPS];
    vf3_port_audio_voice voices[VF3_PORT_AUDIO_VOICES];
    DtpkPlayer *opening;
    size_t music_frame;
    uint64_t submitted_frames;
    float music_gain, music_target;
    bool title_music;
    vf3_port_sound match;    /* open: the disc's sounds replace the clips */
} vf3_port_audio;

void vf3_port_audio_init(vf3_port_audio *audio, vf3_asset_pack *pack);
void vf3_port_audio_tick(vf3_port_audio *audio, const vf3_native_fight *fight);
/* The same for a match of the real fight, with the sounds it asked for. */
void vf3_port_audio_match_tick(vf3_port_audio *audio, const vf3_native_fight *fight,
                               const uint32_t *sounds, unsigned count);
void vf3_port_audio_mix(vf3_port_audio *audio, float *stereo, size_t frames);
void vf3_port_audio_pump(vf3_port_audio *audio);
uint64_t vf3_port_audio_opening_duration(const vf3_port_audio *audio);
bool vf3_port_audio_played_frames(const vf3_port_audio *audio, uint64_t *frames);
void vf3_port_audio_close(vf3_port_audio *audio);

#endif
