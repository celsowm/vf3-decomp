#include "native_port_audio.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static unsigned playing(const vf3_port_audio *audio)
{
    unsigned count = 0;
    for (unsigned i = 0; i < VF3_PORT_AUDIO_VOICES; ++i)
        count += audio->voices[i].clip != NULL;
    return count;
}

#define CHECK(condition) do { \
    if (!(condition)) { \
        fprintf(stderr, "native_port_audio_replay:%d: %s\n", __LINE__, #condition); \
        goto done; \
    } \
} while (0)

int main(int argc, char **argv)
{
    vf3_asset_pack pack;
    vf3_port_audio audio = {0};
    vf3_native_fight fight;
    float stereo[2048] = {0};
    int result = 1;
    if (vf3_asset_pack_open(&pack, argc > 1 ? argv[1] : "build/vf3_assets.vfa"))
        return 1;
    vf3_port_audio_init(&audio, &pack);
    CHECK(audio.stream != NULL);

    vf3_native_fight_init(&fight);
    vf3_port_audio_tick(&audio, &fight);
    CHECK(playing(&audio) == 1);
    vf3_port_audio_mix(&audio, stereo, SDL_arraysize(stereo) / 2);
    CHECK(audio.music_frame == SDL_arraysize(stereo) / 2 && audio.music_gain > 0.1f);

    fight.round_started = 0;
    fight.player.action = VF3_NATIVE_ACTION_PUNCH;
    fight.cpu.action = VF3_NATIVE_ACTION_KICK;
    fight.player.action_frame = fight.cpu.action_frame = 1;
    vf3_port_audio_tick(&audio, &fight);
    CHECK(playing(&audio) == 3);
    vf3_port_audio_tick(&audio, &fight);
    CHECK(playing(&audio) == 3);

    fight.player.action_frame = fight.cpu.action_frame = 9;
    fight.player_contact = (vf3_native_contact_event){VF3_NATIVE_ACTION_PUNCH, 1};
    fight.cpu_contact = (vf3_native_contact_event){VF3_NATIVE_ACTION_KICK, 0};
    fight.phase = VF3_NATIVE_ROUND_END;
    fight.round_result = VF3_NATIVE_RESULT_RING_OUT;
    vf3_port_audio_tick(&audio, &fight);
    CHECK(playing(&audio) == 6);
    const float duck_gain = audio.music_target;
    float peak = 0.0f, channel_difference = 0.0f;
    for (unsigned block = 0; block < 380; ++block) {
        vf3_port_audio_mix(&audio, stereo, SDL_arraysize(stereo) / 2);
        for (size_t i = 0; i < SDL_arraysize(stereo); i += 2) {
            CHECK(isfinite(stereo[i]) && fabsf(stereo[i]) <= 1.0f);
            CHECK(isfinite(stereo[i + 1]) && fabsf(stereo[i + 1]) <= 1.0f);
            peak = fmaxf(peak, fabsf(stereo[i]));
            channel_difference = fmaxf(channel_difference, fabsf(stereo[i] - stereo[i + 1]));
        }
    }
    CHECK(peak > 0.1f && channel_difference > 0.05f && playing(&audio) == 0);
    CHECK(audio.music_frame < 380u * SDL_arraysize(stereo) / 2);
    if (argc > 2) {
        const unsigned long loop_frames = strtoul(argv[2], NULL, 10);
        CHECK(loop_frames > 0 && audio.music_frame == (381u * SDL_arraysize(stereo) / 2) % loop_frames);
    }
    CHECK(fabsf(audio.music_gain - duck_gain) < 0.001f);

    vf3_native_fight_step(&fight, VF3_NATIVE_REMATCH);
    vf3_port_audio_tick(&audio, &fight);
    CHECK(fight.round_started && playing(&audio) == 1 && audio.music_target > duck_gain);
    vf3_port_audio_pump(&audio);
    CHECK(SDL_GetAudioStreamQueued(audio.stream) > 0);
    puts("native_port_audio_replay: PASS (voices, simultaneous contacts, ring-out, loop and rematch)");
    result = 0;
done:
    vf3_port_audio_close(&audio);
    vf3_asset_pack_close(&pack);
    SDL_Quit();
    return result;
}
