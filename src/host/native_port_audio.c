#include "native_port_audio.h"

#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "native_port_retail.h"
#include "voice_sample.h"

typedef enum {
    MUSIC, PUNCH, KICK, THROW, BLOCK, ROUND_START, ROUND_END, RING_OUT,
    AKIRA, WOLF, TITLE_MUSIC
} cue_id;

static const SDL_AudioSpec stereo_spec = { SDL_AUDIO_F32, 2, VF3_PORT_AUDIO_RATE };
static const char *const wav_names[VF3_PORT_AUDIO_CLIPS] = {
    "FIGHT_MUSIC.WAV", "FIGHT_PUNCH.WAV", "FIGHT_KICK.WAV", "FIGHT_THROW.WAV",
    "FIGHT_BLOCK.WAV", "FIGHT_START.WAV", "FIGHT_END.WAV", "FIGHT_RINGOUT.WAV",
    "FIGHT_AKIRA.WAV", "FIGHT_WOLF.WAV", "TITLE_MUSIC.WAV"
};

static void *load_asset(vf3_asset_pack *pack, const char *name, size_t *size)
{
    if (!pack || vf3_asset_pack_read(pack, name, NULL, 0, size) != -2 || !*size)
        return NULL;
    void *data = malloc(*size);
    if (data && vf3_asset_pack_read(pack, name, data, *size, NULL) == 0)
        return data;
    free(data);
    return NULL;
}

static void convert_clip(vf3_port_audio_clip *clip, const SDL_AudioSpec *spec,
                         const void *data, int bytes)
{
    int converted_bytes = 0;
    Uint8 *converted = NULL;
    if (SDL_ConvertAudioSamples(spec, data, bytes, &stereo_spec,
                               &converted, &converted_bytes) &&
        converted_bytes >= (int)(2u * sizeof(float))) {
        clip->samples = (float *)converted;
        clip->frames = (size_t)converted_bytes / (2u * sizeof(float));
    } else {
        SDL_free(converted);
    }
}

static void load_wav(vf3_asset_pack *pack, const char *name, vf3_port_audio_clip *clip)
{
    size_t size = 0;
    void *file = load_asset(pack, name, &size);
    if (!file) return;
    SDL_IOStream *input = SDL_IOFromConstMem(file, size);
    SDL_AudioSpec spec;
    Uint8 *pcm = NULL;
    Uint32 bytes = 0;
    if (input && SDL_LoadWAV_IO(input, true, &spec, &pcm, &bytes) && bytes <= INT_MAX)
        convert_clip(clip, &spec, pcm, (int)bytes);
    if (!clip->frames) fprintf(stderr, "vf3port: cannot decode %s\n", name);
    SDL_free(pcm);
    free(file);
}

static void load_preview_voice(vf3_asset_pack *pack, const char *name,
                               vf3_port_audio_clip *clip)
{
    const SDL_AudioSpec mono = { SDL_AUDIO_S16, 1, 22050 };
    size_t size = 0, frames = 0;
    int16_t *pcm = NULL;
    void *data = load_asset(pack, name, &size);
    if (data && size <= UINT32_MAX && vf3_native_voice_decode_sample(data,
            (uint32_t)size, 1u, &pcm, &frames) == 0 && frames <= INT_MAX / sizeof *pcm)
        convert_clip(clip, &mono, pcm, (int)(frames * sizeof *pcm));
    free(pcm);
    free(data);
}

static float tone(float cycles)
{
    return sinf(6.283185307f * cycles);
}

static void synthesize_effect(vf3_port_audio_clip *clip, cue_id cue)
{
    static const struct { unsigned ms; float pitch, noise; } effects[] = {
        [PUNCH] = { 140, 150, 0.40f }, [KICK] = { 195, 95, 0.49f },
        [THROW] = { 290, 65, 0.53f }, [BLOCK] = { 105, 415, 0.58f },
        [ROUND_START] = { 400, 523.25f, 0.0f }, [ROUND_END] = { 475, 392, 0.0f },
        [RING_OUT] = { 540, 261.63f, 0.22f }
    };
    const size_t frames = VF3_PORT_AUDIO_RATE * effects[cue].ms / 1000;
    float *samples = SDL_malloc(frames * 2 * sizeof *samples);
    if (!samples) return;
    uint32_t noise = (uint32_t)cue;
    for (size_t i = 0; i < frames; ++i) {
        noise = noise * 1664525u + 1013904223u;
        const float t = (float)i / VF3_PORT_AUDIO_RATE;
        const float tail = 1.0f - (float)i / (float)frames;
        const float phase = effects[cue].pitch * t;
        const float grain = (float)(noise >> 16) / 32768.0f - 1.0f;
        const float envelope = fminf(1.0f, t * 500.0f) * tail * tail;
        const float note = cue >= ROUND_START
            ? 0.54f * tone(phase) + 0.28f * tone(phase * 1.5f)
            : 0.62f * tone(phase * (1.0f - 0.85f * t));
        const float value = envelope * (note + grain * effects[cue].noise);
        samples[2 * i] = samples[2 * i + 1] = value;
    }
    *clip = (vf3_port_audio_clip){ samples, frames };
}

void vf3_port_audio_init(vf3_port_audio *audio, vf3_asset_pack *pack)
{
    for (unsigned i = 0; i < VF3_PORT_AUDIO_CLIPS; ++i)
        load_wav(pack, wav_names[i], &audio->clips[i]);
    if (!audio->clips[TITLE_MUSIC].frames) {
        size_t size = 0;
        void *bank = load_asset(pack, "BGM_VAN.BIN", &size);
        if (bank && size <= UINT32_MAX)
            audio->opening = dtpk_player_create(bank, (uint32_t)size, 0xa800, 0, 0);
        free(bank);
    }
    for (cue_id cue = PUNCH; cue <= RING_OUT; ++cue)
        if (!audio->clips[cue].frames) synthesize_effect(&audio->clips[cue], cue);
    if (!audio->clips[AKIRA].frames) load_preview_voice(pack, "VO_AKI.BIN", &audio->clips[AKIRA]);
    if (!audio->clips[WOLF].frames) load_preview_voice(pack, "VO_WOL.BIN", &audio->clips[WOLF]);

    if (SDL_InitSubSystem(SDL_INIT_AUDIO)) {
        audio->stream = SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK,
                                                 &stereo_spec, NULL, NULL);
        if (audio->stream) {
            if (SDL_ResumeAudioStreamDevice(audio->stream)) return;
            SDL_DestroyAudioStream(audio->stream);
            audio->stream = NULL;
        }
    }
    fprintf(stderr, "vf3port: audio output unavailable: %s\n", SDL_GetError());
}

static void play(vf3_port_audio *audio, cue_id cue, float x, float gain)
{
    const vf3_port_audio_clip *clip = &audio->clips[cue];
    if (!clip->frames) return;
    vf3_port_audio_voice *available = &audio->voices[0];
    for (unsigned i = 0; i < VF3_PORT_AUDIO_VOICES; ++i) {
        vf3_port_audio_voice *voice = &audio->voices[i];
        if (voice->clip == clip && cue >= AKIRA) return;
        if (!voice->clip || (available->clip && voice->frame > available->frame))
            available = voice;
    }
    const float pan = fmaxf(-0.6f, fminf(0.6f, (x - 0.5f) * 1.2f));
    *available = (vf3_port_audio_voice){ clip, 0, gain * (1.0f - pan), gain * (1.0f + pan) };
}

static void fighter_cues(vf3_port_audio *audio, const vf3_native_fighter *fighter,
                         vf3_native_contact_event contact)
{
    if (contact.attack && !contact.escaped) {
        const cue_id cue = contact.blocked ? BLOCK : contact.attack == VF3_NATIVE_ACTION_KICK
            ? KICK : contact.attack == VF3_NATIVE_ACTION_THROW ? THROW : PUNCH;
        play(audio, cue, fighter->x, 0.64f);
    }
    if (fighter->action_frame == 1 && fighter->action >= VF3_NATIVE_ACTION_PUNCH &&
        fighter->action <= VF3_NATIVE_ACTION_THROW) {
        if (fighter->fighter_kind == 0) play(audio, AKIRA, fighter->x, 0.40f);
        if (fighter->fighter_kind == 7) play(audio, WOLF, fighter->x, 0.40f);
    }
}

/* Title music and the change to and from it.  True at the title. */
static bool title_tick(vf3_port_audio *audio, const vf3_native_fight *fight)
{
    const bool title = fight->phase == VF3_NATIVE_TITLE;
    if (audio->title_music != title) {
        audio->title_music = title;
        if (audio->stream)
            SDL_ClearAudioStream(audio->stream);
        audio->submitted_frames = 0;
        audio->music_frame = 0;
        audio->music_gain = 0.0f;
        if (title && audio->opening)
            dtpk_player_reset(audio->opening);
    }
    if (title) vf3_port_sound_close(&audio->match);
    audio->music_target = title || fight->phase == VF3_NATIVE_FIGHT ? 0.56f : 0.20f;
    return title;
}

void vf3_port_audio_match_tick(vf3_port_audio *audio, const vf3_native_fight *fight,
                               const uint32_t *sounds, unsigned count)
{
    vf3_port_sound *match = &audio->match;
    if (title_tick(audio, fight) || !match->effects) return;
    audio->music_target = 0.56f;
    for (unsigned i = 0; i < count; ++i) vf3_port_sound_play(match, sounds[i]);
    if (fight->phase == VF3_NATIVE_FIGHT) {
        if (fight->ready_frames == VF3_PORT_SAY_ROUND && !fight->sudden_death)
            vf3_port_sound_play(match, VF3_SAY_ROUND_1 + SDL_min(fight->round_number, 7u) - 1u);
        else if (fight->ready_frames == VF3_PORT_SAY_READY)
            vf3_port_sound_play(match, VF3_SAY_READY);
        else if (fight->ready_frames == 1u)
            vf3_port_sound_play(match, VF3_SAY_GO);
    } else if (fight->phase == VF3_NATIVE_ROUND_END && !fight->phase_frames) {
        const int health = fight->round_winner > 0 ? fight->player.health : fight->cpu.health;
        vf3_port_sound_play(match,
            fight->round_result == VF3_NATIVE_RESULT_RING_OUT ? VF3_SAY_RING_OUT :
            !fight->timer_frames ? VF3_SAY_TIME_UP :
            !fight->round_winner ? VF3_SAY_DOUBLE_KO :
            health == fight->health_limit ? VF3_SAY_EXCELLENT : VF3_SAY_KO);
    }
}

void vf3_port_audio_tick(vf3_port_audio *audio, const vf3_native_fight *fight)
{
    if (title_tick(audio, fight)) return;
    if (fight->round_started) {
        SDL_zeroa(audio->voices);
        play(audio, ROUND_START, 0.5f, 0.48f);
    }
    if (fight->phase == VF3_NATIVE_FIGHT ||
        (fight->phase == VF3_NATIVE_ROUND_END && !fight->phase_frames)) {
        fighter_cues(audio, &fight->player, fight->player_contact);
        fighter_cues(audio, &fight->cpu, fight->cpu_contact);
    }
    if (fight->phase == VF3_NATIVE_ROUND_END && !fight->phase_frames)
        play(audio, fight->round_result == VF3_NATIVE_RESULT_RING_OUT ? RING_OUT : ROUND_END,
             0.5f, 0.48f);
}

void vf3_port_audio_mix(vf3_port_audio *audio, float *stereo, size_t frames)
{
    if (audio->title_music && audio->opening) {
        int16_t pcm[512 * 2];
        while (frames) {
            const size_t count = frames > 512 ? 512 : frames;
            dtpk_player_render(audio->opening, pcm, count);
            for (size_t i = 0; i < count * 2; ++i)
                stereo[i] = pcm[i] / 32768.0f;
            audio->music_frame += count;
            frames -= count;
            stereo += count * 2;
        }
        return;
    }
    if (!audio->title_music && audio->match.effects) {
        audio->music_gain = audio->music_target;
        vf3_port_sound_mix(&audio->match, stereo, frames, audio->music_gain);
        return;
    }
    const vf3_port_audio_clip *music = &audio->clips[audio->title_music ? TITLE_MUSIC : MUSIC];
    for (size_t i = 0; i < frames; ++i) {
        float left = 0.0f, right = 0.0f;
        audio->music_gain += (audio->music_target - audio->music_gain) * 0.00035f;
        if (music->frames) {
            left = music->samples[2 * audio->music_frame] * audio->music_gain;
            right = music->samples[2 * audio->music_frame + 1] * audio->music_gain;
            if (++audio->music_frame == music->frames) audio->music_frame = 0;
        }
        for (unsigned n = 0; n < VF3_PORT_AUDIO_VOICES; ++n) {
            vf3_port_audio_voice *voice = &audio->voices[n];
            if (!voice->clip) continue;
            left += voice->clip->samples[2 * voice->frame] * voice->left;
            right += voice->clip->samples[2 * voice->frame + 1] * voice->right;
            if (++voice->frame == voice->clip->frames) voice->clip = NULL;
        }
        stereo[2 * i] = fmaxf(-1.0f, fminf(1.0f, left));
        stereo[2 * i + 1] = fmaxf(-1.0f, fminf(1.0f, right));
    }
}

void vf3_port_audio_pump(vf3_port_audio *audio)
{
    float block[512 * 2];
    if (!audio->stream) return;
    int queued = SDL_GetAudioStreamQueued(audio->stream);
    while (queued >= 0 && queued < (int)sizeof block * 2) {
        vf3_port_audio_mix(audio, block, SDL_arraysize(block) / 2);
        if (!SDL_PutAudioStreamData(audio->stream, block, sizeof block)) return;
        audio->submitted_frames += SDL_arraysize(block) / 2;
        queued += (int)sizeof block;
    }
}

uint64_t vf3_port_audio_opening_duration(const vf3_port_audio *audio)
{
    return audio->opening ? dtpk_player_duration_frames(audio->opening)
                          : audio->clips[TITLE_MUSIC].frames;
}

bool vf3_port_audio_played_frames(const vf3_port_audio *audio, uint64_t *frames)
{
    if (!audio->stream)
        return false;
    const int queued = SDL_GetAudioStreamQueued(audio->stream);
    if (queued < 0)
        return false;
    const uint64_t pending = (unsigned)queued / (2 * sizeof(float));
    *frames = audio->submitted_frames - SDL_min(audio->submitted_frames, pending);
    return true;
}

void vf3_port_audio_close(vf3_port_audio *audio)
{
    if (audio->stream) SDL_DestroyAudioStream(audio->stream);
    vf3_port_sound_close(&audio->match);
    dtpk_player_destroy(audio->opening);
    for (unsigned i = 0; i < VF3_PORT_AUDIO_CLIPS; ++i)
        SDL_free(audio->clips[i].samples);
}
