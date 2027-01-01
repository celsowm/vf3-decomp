/* The game's music as WAV, picked the way the game picks it: by fighter or by
 * stage, from the tables in 1ST_READ.BIN.
 *
 *   vf3music GAMEDATA                          list every fighter's music
 *   vf3music GAMEDATA lion OUT.wav [LOOPS]     the music of Lion's home stage
 *   vf3music GAMEDATA stage:24 OUT.wav [LOOPS]
 *
 * GAMEDATA holds the disc's files (extract/gamedata). The WAV is 44.1 kHz
 * stereo: the intro and LOOPS passes of the track's loop (2 by default), or the
 * whole track when it ends. The DSP sends (reverb) are not rendered. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "dtpk.h"
#include "dtpk_player.h"
#include "native/arcade.h"
#include "stage_music.h"

#define RATE 44100u

/* By fighter kind. */
static const char *const fighters[] = {
    "akira", "jacky", "sarah", "kage", "lau", "jeffry", "pai",
    "wolf", "shun", "dural", "lion", "aoi", "taka"
};
#define FIGHTERS (sizeof fighters / sizeof fighters[0])

static uint8_t *read_file(const char *directory, const char *name, size_t *size)
{
    char path[2048];
    uint8_t *bytes = NULL;
    long length;
    snprintf(path, sizeof path, "%s/%s", directory, name);
    FILE *file = fopen(path, "rb");
    if (file && !fseek(file, 0, SEEK_END) && (length = ftell(file)) > 0 &&
        !fseek(file, 0, SEEK_SET) && (bytes = malloc((size_t)length)) != NULL &&
        fread(bytes, 1, (size_t)length, file) == (size_t)length)
        *size = (size_t)length;
    else {
        fprintf(stderr, "vf3music: cannot read %s\n", path);
        free(bytes);
        bytes = NULL;
    }
    if (file)
        fclose(file);
    return bytes;
}

/* PCM frames up to the given jump back of the pattern list, or 0. */
static uint64_t loop_frames(const Dtpk *pack, uint16_t command, unsigned loops)
{
    DtpkTrackReader track;
    DtpkEvent event;
    uint64_t ticks = 0; /* 1 ms each */
    if (dtpk_track_open(pack, command, 0, &track))
        return 0;
    for (long i = 0; i < 4000000L; ++i) {
        if (dtpk_track_next(&track, &event) != 1)
            return 0;
        if (track.jumps >= loops)
            return ticks * RATE / 1000u;
        ticks += event.delay;
    }
    return 0;
}

static void put(FILE *file, uint32_t value, unsigned bytes)
{
    while (bytes--) {
        fputc((int)(value & 0xFFu), file);
        value >>= 8;
    }
}

static int render(const uint8_t *bank, size_t size, const char *path, unsigned loops)
{
    Dtpk pack;
    uint32_t section = 0, entry = 0;
    if (size < 0x60 || dtpk_parse(bank, (uint32_t)size, &pack))
        return fprintf(stderr, "vf3music: not a sound bank\n"), 1;
    /* A BGM bank holds one track; its command number is the first entry of raw
     * directory slot 3 (the word at 0x2c gives that section's offset). */
    memcpy(&section, bank + 0x2c, 4);
    if (section && (uint64_t)section + 8u <= size)
        memcpy(&entry, bank + section + 4, 4);
    const uint16_t command = (uint16_t)(entry >> 16);

    DtpkPlayer *player = dtpk_player_create(bank, (uint32_t)size, command, 0, 0);
    if (!player)
        return fprintf(stderr, "vf3music: the player cannot open the bank\n"), 1;
    uint64_t frames = dtpk_player_duration_frames(player);
    if (!frames)
        frames = loop_frames(&pack, command, loops);
    int16_t *pcm = frames && frames < UINT32_C(0x3FFFFFF) ? malloc((size_t)frames * 4u) : NULL;
    FILE *file = pcm ? fopen(path, "wb") : NULL;
    if (!file) {
        fprintf(stderr, "vf3music: %s\n", !frames ? "no end and no loop" : "cannot write the WAV");
        free(pcm);
        dtpk_player_destroy(player);
        return 1;
    }
    dtpk_player_render(player, pcm, (size_t)frames);
    const uint32_t bytes = (uint32_t)frames * 4u;
    fputs("RIFF", file); put(file, 36u + bytes, 4); fputs("WAVEfmt ", file);
    put(file, 16, 4); put(file, 1, 2); put(file, 2, 2); put(file, RATE, 4);
    put(file, RATE * 4u, 4); put(file, 4, 2); put(file, 16, 2);
    fputs("data", file); put(file, bytes, 4);
    for (uint64_t i = 0; i < frames * 2u; ++i)
        put(file, (uint16_t)pcm[i], 2);
    const int failed = ferror(file) | fclose(file);
    printf("%s: %.2f s\n", path, (double)frames / RATE);
    free(pcm);
    dtpk_player_destroy(player);
    return failed ? 1 : 0;
}

int main(int argc, char **argv)
{
    if (argc != 2 && argc != 4 && argc != 5)
        return fprintf(stderr, "usage: vf3music GAMEDATA [FIGHTER|stage:N OUT.wav [LOOPS]]\n"), 2;
    size_t image_size = 0, size = 0;
    uint8_t *image = read_file(argv[1], "1ST_READ.BIN", &image_size);
    if (!image)
        return 1;

    if (argc == 2) {
        for (unsigned kind = 0; kind < FIGHTERS; ++kind) {
            const uint8_t stage = vf3_arcade_stage((uint8_t)kind);
            const uint32_t number = stage ? vf3_stage_music(image, image_size, stage)
                                          : VF3_DURAL_MUSIC;
            const char *name = vf3_music_bank(image, image_size, number);
            printf("%-7s stage %2u  %s\n", fighters[kind], (unsigned)stage, name ? name : "-");
        }
        free(image);
        return 0;
    }

    uint32_t number = 0;
    if (!strncmp(argv[2], "stage:", 6)) {
        number = vf3_stage_music(image, image_size, (uint8_t)strtoul(argv[2] + 6, NULL, 0));
    } else {
        unsigned kind = 0;
        while (kind < FIGHTERS && strcmp(argv[2], fighters[kind]))
            ++kind;
        if (kind == FIGHTERS) {
            free(image);
            return fprintf(stderr, "vf3music: no fighter called %s\n", argv[2]), 2;
        }
        const uint8_t stage = vf3_arcade_stage((uint8_t)kind);
        number = stage ? vf3_stage_music(image, image_size, stage) : VF3_DURAL_MUSIC;
    }
    const char *name = vf3_music_bank(image, image_size, number);
    uint8_t *bank = name ? read_file(argv[1], name, &size) : NULL;
    const int loops = argc == 5 ? atoi(argv[4]) : 2;
    int result = 1;
    if (!name)
        fprintf(stderr, "vf3music: the game gives no music for %s\n", argv[2]);
    else if (bank) {
        printf("%s plays %s\n", argv[2], name);
        result = render(bank, size, argv[3], loops > 0 ? (unsigned)loops : 1u);
    }
    free(bank);
    free(image);
    return result;
}
