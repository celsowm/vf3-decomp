/* The fight's memory, in the game's own layout.
 *
 * The fight code is full of pointers into the program's tables, the motion
 * files and the other fighter.  The readable port keeps one block of memory
 * with everything at its original address, so that those pointers and the data
 * read from the user's files work as they are.  A fighter is the address of
 * its record. */
#ifndef VF3_NATIVE_RETAIL_RAM_H
#define VF3_NATIVE_RETAIL_RAM_H

#include <stdint.h>
#include <string.h>

#include "../game_bytes.h"

#define VF3_RAM_BASE 0x0C000000u
#define VF3_RAM_SIZE 0x01000000u

typedef struct vf3_retail vf3_retail;
struct vf3_retail {
    uint8_t *ram; /* VF3_RAM_SIZE bytes */
    /* Optional: a sound request (the number the game gives its sound driver). */
    void (*sound)(void *user, uint32_t request);
    void *user;
    /* Optional: the game counts the fighter's steps, hits, and so on here. */
};

/* Little-endian loads and stores at the game's addresses, which have to be
 * multiples of the size. */
#ifdef VF3_PAGED_RAM

static inline uint8_t *ram_at(const vf3_retail *g, uint32_t address) { (void)g; return vf3_page_at(address); }
static inline uint32_t u8(const vf3_retail *g, uint32_t a) { return *ram_at(g, a ^ 3u); }
static inline int32_t s8(const vf3_retail *g, uint32_t a) { return (int8_t)*ram_at(g, a ^ 3u); }
static inline uint32_t u16(const vf3_retail *g, uint32_t a) { return *(uint16_t *)(void *)ram_at(g, a ^ 2u); }
static inline int32_t s16(const vf3_retail *g, uint32_t a) { return *(int16_t *)(void *)ram_at(g, a ^ 2u); }
static inline uint32_t u32(const vf3_retail *g, uint32_t a) { return *(uint32_t *)(void *)ram_at(g, a); }
static inline void w8(vf3_retail *g, uint32_t a, uint32_t v) { *ram_at(g, a ^ 3u) = (uint8_t)v; }
static inline void w16(vf3_retail *g, uint32_t a, uint32_t v) { *(uint16_t *)(void *)ram_at(g, a ^ 2u) = (uint16_t)v; }
static inline void w32(vf3_retail *g, uint32_t a, uint32_t v) { *(uint32_t *)(void *)ram_at(g, a) = v; }

#else

static inline uint8_t *ram_at(const vf3_retail *g, uint32_t address)
{
    return g->ram + (address & (VF3_RAM_SIZE - 1u));
}

static inline uint32_t u8(const vf3_retail *g, uint32_t a) { return *ram_at(g, a); }
static inline int32_t s8(const vf3_retail *g, uint32_t a) { return (int8_t)*ram_at(g, a); }

static inline uint32_t u16(const vf3_retail *g, uint32_t a)
{
    const uint8_t *p = ram_at(g, a);
    return p[0] | (uint32_t)p[1] << 8;
}

static inline int32_t s16(const vf3_retail *g, uint32_t a) { return (int16_t)u16(g, a); }

static inline uint32_t u32(const vf3_retail *g, uint32_t a)
{
    return u16(g, a) | u16(g, a + 2u) << 16;
}

static inline void w8(vf3_retail *g, uint32_t a, uint32_t v) { *ram_at(g, a) = (uint8_t)v; }

static inline void w16(vf3_retail *g, uint32_t a, uint32_t v)
{
    w8(g, a, v);
    w8(g, a + 1u, v >> 8);
}

static inline void w32(vf3_retail *g, uint32_t a, uint32_t v)
{
    w16(g, a, v);
    w16(g, a + 2u, v >> 16);
}

#endif

/* The numbers after the first byte of a motion's commands are not aligned. */
static inline uint32_t packed16(const vf3_retail *g, uint32_t a) { return u8(g, a) | u8(g, a + 1u) << 8; }
static inline uint32_t packed32(const vf3_retail *g, uint32_t a) { return packed16(g, a) | packed16(g, a + 2u) << 16; }
static inline float packedf(const vf3_retail *g, uint32_t a)
{
    const uint32_t bits = packed32(g, a);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static inline float f32(const vf3_retail *g, uint32_t a)
{
    const uint32_t bits = u32(g, a);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static inline void wf(vf3_retail *g, uint32_t a, float v)
{
    uint32_t bits;
    memcpy(&bits, &v, sizeof bits);
    w32(g, a, bits);
}

static inline void set32(vf3_retail *g, uint32_t a, uint32_t bits) { w32(g, a, u32(g, a) | bits); }
static inline void clear32(vf3_retail *g, uint32_t a, uint32_t bits) { w32(g, a, u32(g, a) & ~bits); }

#endif
