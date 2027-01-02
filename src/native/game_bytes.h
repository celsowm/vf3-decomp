/* Bytes of the game's memory and files, which are little-endian.
 *
 * A big-endian console can keep every 32-bit word of them turned around, so
 * that aligned words, halves and bytes are read in one step; the whole memory
 * is then reached through pages of 64 KB (VF3_PAGED_RAM).  The one who fills
 * the pages turns the words. */
#ifndef VF3_NATIVE_GAME_BYTES_H
#define VF3_NATIVE_GAME_BYTES_H

#include <stdint.h>

#ifdef VF3_PAGED_RAM
extern uint8_t *vf3_pages[256];
#define GAME_BYTE(i) ((i) ^ 3u)
static inline uint8_t *vf3_page_at(uint32_t address)
{
    return vf3_pages[(address >> 16) & 0xFFu] + (address & 0xFFFFu);
}
#else
#define GAME_BYTE(i) (i)
#endif

/* `base` is the start of a block at a multiple of 4. */
static inline uint32_t game_get(const uint8_t *base, uint32_t at, unsigned bytes)
{
    uint32_t value = 0;
#ifdef VF3_PAGED_RAM
    if (bytes == 1u) return base[at ^ 3u];
    if (bytes == 2u && !(at & 1u)) return *(const uint16_t *)(const void *)(base + (at ^ 2u));
    if (bytes == 4u && !(at & 3u)) return *(const uint32_t *)(const void *)(base + at);
#endif
    for (unsigned i = 0; i < bytes; ++i) value |= (uint32_t)base[GAME_BYTE(at + i)] << (8u * i);
    return value;
}

static inline void game_put(uint8_t *base, uint32_t at, uint32_t value, unsigned bytes)
{
    for (unsigned i = 0; i < bytes; ++i) base[GAME_BYTE(at + i)] = (uint8_t)(value >> (8u * i));
}

/* A byte of the program, by its place in 1ST_READ.BIN. */
static inline uint32_t game_program(const uint8_t *image, uint32_t offset)
{
#ifdef VF3_PAGED_RAM
    (void)image;
    return *vf3_page_at((0x0C010000u + offset) ^ 3u);
#else
    return image[offset];
#endif
}

#endif
