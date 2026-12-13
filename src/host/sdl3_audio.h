/* AICA mixing and host audio output for the guest SDL3 host. */
#ifndef VF3_HOST_SDL3_AUDIO_H
#define VF3_HOST_SDL3_AUDIO_H

#include <stdint.h>

void vf3_sdl3_audio_open(int headless, const char *wav_path);
void vf3_sdl3_audio_set_clocked(int clocked);
int vf3_sdl3_audio_clocked(void);
void vf3_sdl3_audio_field(void);
void vf3_sdl3_audio_advance(uint64_t cycles, unsigned frame_cap);
void vf3_sdl3_audio_close(const char *wav_path);

#endif
