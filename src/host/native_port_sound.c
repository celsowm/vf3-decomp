#include "native_port_sound.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "stage_music.h"

static void *read_bank(vf3_asset_pack *pack, const char *name, uint32_t *size)
{
    size_t length = 0;
    if (!name || vf3_asset_pack_read(pack, name, NULL, 0, &length) != -2 ||
        !length || length > UINT32_MAX)
        return NULL;
    void *data = malloc(length);
    if (data && !vf3_asset_pack_read(pack, name, data, length, NULL)) {
        *size = (uint32_t)length;
        return data;
    }
    free(data);
    return NULL;
}

static bool load_bank(vf3_port_sound *sound, vf3_asset_pack *pack, unsigned place,
                      const char *name)
{
    uint32_t size = 0;
    void *data = read_bank(pack, name, &size);
    const bool loaded = !dtpk_effects_bank(sound->effects, place, data, size) && data;
    free(data);
    if (name && !loaded) fprintf(stderr, "vf3port: cannot use the sounds of %s\n", name);
    return loaded;
}

bool vf3_port_sound_match(vf3_port_sound *sound, vf3_asset_pack *pack, const void *program,
                          size_t program_size, uint8_t stage, const uint8_t kinds[2])
{
    vf3_port_sound_close(sound);
    *sound = (vf3_port_sound){ .effects = dtpk_effects_create(), .program = program,
                               .program_size = program_size };
    if (!sound->effects) return false;
    const char *const voices[2] = { vf3_voice_bank(program, program_size, kinds[0]),
                                    vf3_voice_bank(program, program_size, kinds[1]) };
    const bool loaded = load_bank(sound, pack, 0, "PLAYER.BIN") &
                        load_bank(sound, pack, 1, "ANAUNCE.BIN");
    load_bank(sound, pack, 2, voices[0]);
    load_bank(sound, pack, 3, kinds[1] == kinds[0] ? NULL : voices[1]);
    load_bank(sound, pack, 4, vf3_stage_sound_bank(program, program_size, stage));

    const bool dural = kinds[0] == 9 || kinds[1] == 9;
    const uint32_t number = dural ? VF3_DURAL_MUSIC : vf3_stage_music(program, program_size, stage);
    uint16_t command;
    uint8_t variant;
    uint32_t size = 0;
    void *bank = read_bank(pack, vf3_music_bank(program, program_size, number), &size);
    if (bank && vf3_sound_track(program, program_size, number, &command, &variant))
        sound->music = dtpk_player_create(bank, size, command, variant, 0);
    free(bank);
    if (!sound->music) fprintf(stderr, "vf3port: no music for stage %02X\n", stage);
    if (!loaded) vf3_port_sound_close(sound);
    return loaded;
}

void vf3_port_sound_play(vf3_port_sound *sound, uint32_t number)
{
    uint16_t command;
    uint8_t variant;
    if (sound->effects &&
        vf3_sound_track(sound->program, sound->program_size, number, &command, &variant))
        dtpk_effects_play(sound->effects, command, variant);
}

void vf3_port_sound_mix(vf3_port_sound *sound, float *stereo, size_t frames, float music_gain)
{
    int16_t effects[512 * 2], music[512 * 2] = {0};
    while (frames) {
        const size_t count = frames > 512 ? 512 : frames;
        dtpk_effects_render(sound->effects, effects, count);
        if (sound->music) dtpk_player_render(sound->music, music, count);
        for (size_t i = 0; i < count * 2; ++i)
            stereo[i] = fmaxf(-1.0f, fminf(1.0f,
                ((float)effects[i] + (float)music[i] * music_gain) / 32768.0f));
        stereo += count * 2;
        frames -= count;
    }
}

void vf3_port_sound_close(vf3_port_sound *sound)
{
    dtpk_effects_destroy(sound->effects);
    dtpk_player_destroy(sound->music);
    *sound = (vf3_port_sound){0};
}
