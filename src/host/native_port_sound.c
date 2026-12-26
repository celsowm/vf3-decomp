/* native_port_sound.c - see native_port_sound.h.  docs/re/port_sound.md has the
 * driver's protocol and where each table comes from. */
#include "native_port_sound.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/native_tick.h"

#define IMAGE_BASE     0x0C010000u
#define IMAGE_NAMES    0x0C1068ACu /* file names by file number */
#define IMAGE_STAGE_FX 0x0C1105A8u /* per stage: {effects bank, -} */
#define IMAGE_MUSIC    0x0C10BCBCu /* per stage: {sound number, -} */
#define IMAGE_COMMANDS 0x0C1025F0u /* the request word of each sound number */
#define IMAGE_PAIRS    0x0C1106A8u /* {bank file, sound number}, ended by 0 */
#define IMAGE_VOICES   0x0C1107B0u /* by fighter; the echo set 13 words on */

#define SOUND_NUMBERS  0x1DDu
#define DURAL_MUSIC    33u
#define KIND_DURAL     9u

#define RING_AT        0x400u  /* 64 request words, taken in order */
#define BANK_IDS_AT    0x60u   /* the banks' ids, ended by 0xffffffff */
#define UPLOAD_DONE    0xB0u   /* the host: the banks are in place */
#define UPLOAD_READY   0xB4u   /* the driver: it waits for them */
#define BANKS_AT       0x10000u
#define SOUND_RAM      0x200000u
#define BANKS          7u
#define TAKE_BANKS     0x000018A0u /* request: read the ids, take the banks */

static struct {
    uint8_t *image;
    size_t image_size;
    unsigned ring; /* the next request's slot */
} sound;

static uint32_t image_word(uint32_t address)
{
    uint32_t value = 0;
    if (address >= IMAGE_BASE && address - IMAGE_BASE + 4u <= sound.image_size)
        memcpy(&value, sound.image + (address - IMAGE_BASE), 4);
    return value;
}

/* The name of a file number, or NULL for none. */
static const char *image_file(uint32_t number)
{
    const uint32_t at = image_word(IMAGE_NAMES + 4u * number) & 0x1FFFFFFFu;
    if (!number || at < IMAGE_BASE || at - IMAGE_BASE >= sound.image_size ||
        !memchr(sound.image + (at - IMAGE_BASE), 0, sound.image_size - (at - IMAGE_BASE)))
        return NULL;
    return (const char *)sound.image + (at - IMAGE_BASE);
}

static uint8_t *read_file(const char *directory, const char *name, size_t *size)
{
    char path[2048];
    FILE *file;
    long length;
    uint8_t *bytes = NULL;
    snprintf(path, sizeof path, "%s/%s", directory, name);
    file = fopen(path, "rb");
    if (file && !fseek(file, 0, SEEK_END) && (length = ftell(file)) > 0 &&
        !fseek(file, 0, SEEK_SET) && (bytes = malloc((size_t)length)) != NULL &&
        fread(bytes, 1, (size_t)length, file) == (size_t)length) {
        *size = (size_t)length;
    } else {
        fprintf(stderr, "vf3port: cannot read %s, no sound for this match\n", path);
        free(bytes);
        bytes = NULL;
    }
    if (file)
        fclose(file);
    return bytes;
}

static void request(uint32_t command)
{
    vf3_native_aica_poke(RING_AT + 4u * sound.ring, command);
    sound.ring = (sound.ring + 1u) % 64u;
}

static void settle(unsigned fields)
{
    int16_t pcm[VF3_PORT_SOUND_FIELD_FRAMES * 2];
    while (fields--)
        vf3_port_sound_render(pcm);
}

/* The banks go one after another from 0x10000, in the order the driver numbers
 * them: the three shared ones, music, stage, the two voices. */
static bool load_banks(const char *directory, const char *const names[BANKS], uint32_t command)
{
    uint32_t at = BANKS_AT;
    unsigned count = 0;
    for (; count < BANKS && names[count]; ++count) {
        size_t size = 0;
        uint8_t *bank = read_file(directory, names[count], &size);
        uint32_t id;
        if (!bank)
            return false;
        if (size < 32 || memcmp(bank, "DTPK", 4) || size > SOUND_RAM - at) {
            fprintf(stderr, "vf3port: %s is not a sound bank that fits\n", names[count]);
            free(bank);
            return false;
        }
        id = bank[4];
        vf3_native_aica_poke(BANK_IDS_AT + 4u * count, id);
        vf3_native_aica_load(at, bank, (uint32_t)size);
        at += ((uint32_t)size + 3u) & ~3u;
        free(bank);
    }
    vf3_native_aica_poke(BANK_IDS_AT + 4u * count, 0xFFFFFFFFu);
    settle(30);
    request(TAKE_BANKS);
    for (unsigned waited = 0; vf3_native_aica_peek(UPLOAD_READY) != 1u; ++waited) {
        if (waited == 120u) {
            fprintf(stderr, "vf3port: the sound driver did not take the banks\n");
            return false;
        }
        settle(1);
    }
    vf3_native_aica_poke(UPLOAD_DONE, 1u);
    settle(60);
    request(command);
    return true;
}

bool vf3_port_sound_open(const char *gamedata, uint8_t stage, uint8_t player, uint8_t opponent)
{
    const uint8_t kinds[2] = {player, opponent};
    const char *names[BANKS] = {"COIN.BIN", "ANAUNCE.BIN", "PLAYER.BIN"};
    size_t driver_size = 0;
    uint8_t *driver;
    uint32_t number, command, music = 0;
    bool ok = false;

    free(sound.image);
    sound.image = read_file(gamedata, "1ST_READ.BIN", &sound.image_size);
    driver = read_file(gamedata, "SNDDRV.BIN", &driver_size);
    if (!sound.image || !driver) {
        free(driver);
        return false;
    }
    number = opponent == KIND_DURAL ? DURAL_MUSIC
                                    : image_word(IMAGE_MUSIC + 8u * (stage & 31u));
    command = number < SOUND_NUMBERS ? image_word(IMAGE_COMMANDS + 4u * number) : 0;
    for (uint32_t pair = IMAGE_PAIRS; image_word(pair + 4u); pair += 8u)
        if (image_word(pair + 4u) == number)
            music = image_word(pair);
    names[3] = image_file(music);
    names[4] = image_file(image_word(IMAGE_STAGE_FX + 8u * (stage & 31u)));
    if (!names[4])
        names[4] = "ST_ETC.BIN"; /* preview: a stage without a bank of its own */
    /* The stages with the echo voices. */
    const unsigned echo = (0x4194u >> (stage & 15u)) & 1u ? 13u : 0u;
    for (unsigned i = 0; i < 2; ++i)
        names[5 + i] = kinds[i] < 13u
            ? image_file(image_word(IMAGE_VOICES + 4u * (kinds[i] + echo))) : NULL;
    if (names[3] && command) {
        sound.ring = 0;
        vf3_native_aica_driver_boot(driver, (uint32_t)driver_size);
        ok = load_banks(gamedata, names, command);
    } else {
        fprintf(stderr, "vf3port: the image gives no music for stage %u\n", stage);
    }
    free(driver);
    return ok;
}

uint32_t vf3_port_sound_ring(void)
{
    return 0xA0800000u + RING_AT + 4u * sound.ring;
}

void vf3_port_sound_render(int16_t pcm[VF3_PORT_SOUND_FIELD_FRAMES * 2])
{
    vf3_native_aica_mix(pcm, VF3_PORT_SOUND_FIELD_FRAMES);
}
