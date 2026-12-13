/* The AICA's stereo field, to the speakers and/or to a WAV. */
#include "host/sdl3_audio.h"

#include <SDL3/SDL.h>

#include <stdio.h>
#include <string.h>

#include "fight/native_tick.h"
#include "sys/frame_events.h"

#define AUDIO_RATE 44100u
#define AUDIO_FRAMES_PER_FIELD (AUDIO_RATE / 60u)
#define AICA_SAMPLE_CYCLES 4535u /* Flycast aica.cpp AICA_TICK on the SH-4 clock */

static SDL_AudioStream *g_audio;
static FILE *g_wav;
static uint64_t g_wav_frames;
static int g_clocked_audio;
static uint64_t g_aica_samples;
static unsigned g_aica_pending;
static int16_t g_aica_pcm[AUDIO_FRAMES_PER_FIELD * 2];

/* A 44-byte RIFF header, written before the samples and patched when the run
 * ends (the length is only known then). */
static void put_le32(unsigned char *p, uint32_t v)
{
    p[0] = (unsigned char)(v & 0xFF); p[1] = (unsigned char)((v >> 8) & 0xFF);
    p[2] = (unsigned char)((v >> 16) & 0xFF); p[3] = (unsigned char)((v >> 24) & 0xFF);
}

static int wav_open(const char *path)
{
    unsigned char h[44];
    g_wav = fopen(path, "wb");
    if (!g_wav) { fprintf(stderr, "vf3sdl: cannot write %s\n", path); return 1; }
    memset(h, 0, sizeof h);
    memcpy(h + 0, "RIFF", 4);
    put_le32(h + 4, 36u);
    memcpy(h + 8, "WAVEfmt ", 8);
    put_le32(h + 16, 16u);
    h[20] = 1;
    h[21] = 0;
    h[22] = 2;
    h[23] = 0;
    put_le32(h + 24, AUDIO_RATE);
    put_le32(h + 28, AUDIO_RATE * 4u);
    h[32] = 4;
    h[33] = 0;
    h[34] = 16;
    h[35] = 0;
    memcpy(h + 36, "data", 4);
    put_le32(h + 40, 0u);
    fwrite(h, 1, sizeof h, g_wav);
    return 0;
}

static void wav_close(void)
{
    unsigned char h[4];
    long size;
    if (!g_wav) return;
    size = ftell(g_wav);
    if (size >= 44) {
        const uint32_t data = (uint32_t)(size - 44);
        const uint32_t riff = data + 36;
        fseek(g_wav, 4, SEEK_SET);
        h[0] = (unsigned char)(riff); h[1] = (unsigned char)(riff >> 8);
        h[2] = (unsigned char)(riff >> 16); h[3] = (unsigned char)(riff >> 24);
        fwrite(h, 1, 4, g_wav);
        fseek(g_wav, 40, SEEK_SET);
        h[0] = (unsigned char)(data); h[1] = (unsigned char)(data >> 8);
        h[2] = (unsigned char)(data >> 16); h[3] = (unsigned char)(data >> 24);
        fwrite(h, 1, 4, g_wav);
    }
    fclose(g_wav);
    g_wav = NULL;
}

static void write_audio(const int16_t *pcm, unsigned frames)
{
    if (!frames) return;
    if (g_audio) SDL_PutAudioStreamData(g_audio, pcm, (int)(2u * frames * sizeof pcm[0]));
    if (g_wav && fwrite(pcm, sizeof pcm[0], 2u * frames, g_wav) == 2u * frames)
        g_wav_frames += frames;
}

void vf3_sdl3_audio_field(void)
{
    if (!g_clocked_audio) {
        vf3_native_aica_mix(g_aica_pcm, AUDIO_FRAMES_PER_FIELD);
        g_aica_pending = AUDIO_FRAMES_PER_FIELD;
    }
    write_audio(g_aica_pcm, g_aica_pending);
    g_aica_pending = 0;
}

void vf3_sdl3_audio_advance(uint64_t cycles, unsigned frame_cap)
{
    const uint64_t cap = (uint64_t)frame_cap * VF3_CYCLES_PER_FRAME;
    const uint64_t until = (cap && cycles > cap ? cap : cycles) / AICA_SAMPLE_CYCLES;
    while (g_aica_samples < until) {
        if (g_aica_pending == AUDIO_FRAMES_PER_FIELD) vf3_sdl3_audio_field();
        const unsigned room = AUDIO_FRAMES_PER_FIELD - g_aica_pending;
        const uint64_t remaining = until - g_aica_samples;
        const unsigned count = remaining < room ? (unsigned)remaining : room;
        vf3_native_aica_mix(g_aica_pcm + 2u * g_aica_pending, count);
        g_aica_pending += count;
        g_aica_samples += count;
    }
}

void vf3_sdl3_audio_open(int headless, const char *wav_path)
{
    if (!headless) {
        const SDL_AudioSpec spec = { .format = SDL_AUDIO_S16, .channels = 2, .freq = AUDIO_RATE };
        g_audio = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, NULL, NULL);
        if (!g_audio) fprintf(stderr, "vf3sdl: no audio device: %s\n", SDL_GetError());
        else SDL_ResumeAudioStreamDevice(g_audio);
    }
    if (wav_path) (void)wav_open(wav_path);
}

void vf3_sdl3_audio_set_clocked(int clocked)
{
    g_clocked_audio = clocked != 0;
}

int vf3_sdl3_audio_clocked(void)
{
    return g_clocked_audio;
}

void vf3_sdl3_audio_close(const char *wav_path)
{
    if (g_wav) {
        if (g_clocked_audio) vf3_sdl3_audio_field();
        wav_close();
        fprintf(stderr, "vf3sdl: wrote %s (%llu frames)\n", wav_path ? wav_path : "?",
                (unsigned long long)g_wav_frames);
    }
    if (g_audio) {
        SDL_DestroyAudioStream(g_audio);
        g_audio = NULL;
    }
}
