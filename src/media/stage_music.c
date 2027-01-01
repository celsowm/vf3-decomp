#include "stage_music.h"

#include <string.h>

#define IMAGE_BASE  0x0C010000u
#define IMAGE_NAMES 0x0C1068ACu /* file names by file number */
#define IMAGE_MUSIC 0x0C10BCBCu /* per stage: {sound number, -} */
#define IMAGE_PAIRS 0x0C1106A8u /* {bank file, sound number}, ended by 0 */

static uint32_t word(const uint8_t *image, size_t size, uint32_t address)
{
    uint32_t value = 0;
    if (address >= IMAGE_BASE && (size_t)(address - IMAGE_BASE) + 4u <= size)
        memcpy(&value, image + (address - IMAGE_BASE), 4);
    return value;
}

const char *vf3_image_file(const uint8_t *image, size_t size, uint32_t number)
{
    const uint32_t at = word(image, size, IMAGE_NAMES + 4u * number) & 0x1FFFFFFFu;
    if (!number || at < IMAGE_BASE || (size_t)(at - IMAGE_BASE) >= size ||
        !memchr(image + (at - IMAGE_BASE), 0, size - (at - IMAGE_BASE)))
        return NULL;
    return (const char *)image + (at - IMAGE_BASE);
}

uint32_t vf3_stage_music(const uint8_t *image, size_t size, uint8_t stage)
{
    return word(image, size, IMAGE_MUSIC + 8u * (stage & 31u));
}

const char *vf3_music_bank(const uint8_t *image, size_t size, uint32_t number)
{
    for (uint32_t pair = IMAGE_PAIRS; word(image, size, pair + 4u); pair += 8u)
        if (word(image, size, pair + 4u) == number)
            return vf3_image_file(image, size, word(image, size, pair));
    return NULL;
}
