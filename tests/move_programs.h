/* Random pad patterns and random move command programs, shared by the move
 * script and move task differentials. */
#ifndef VF3_TEST_MOVE_PROGRAMS_H
#define VF3_TEST_MOVE_PROGRAMS_H

#include "move_script.h"

#include <stdint.h>
#include <string.h>

#define IMAGE_BASE 0x0C010000u
/* random programs overwrite a stretch of code the routines never read */
#define PROGRAM_BASE 0x0C040000u
#define PROGRAM_LEN 0x2000u
#define MAX_INSTRUCTIONS 48u

/* Non-zero: a case that holds one diagonal and its two halves, so that the
 * repeat counting of command 0x05 is reached. */
static uint32_t combo;
/* Non-zero: programs do not overwrite the two script pointers in the record.
 * A caller that runs more than one program per case reads them again, and
 * would run whatever was written there, which the game never does. */
static int keep_pointers;

static uint32_t mix(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state >> 8;
}

#define BELOW(limit) (mix(random) % (limit))

static uint32_t any(uint32_t *random)
{
    const uint32_t high = mix(random);
    return high << 16 ^ mix(random);
}

/* Bits with a chosen density: the programs test single ones. */
static uint32_t scattered(uint32_t *random)
{
    uint32_t value = any(random);
    switch (BELOW(4u)) {
    case 0: value &= any(random) & any(random); break;
    case 1: value &= any(random); break;
    case 2: value |= any(random); break;
    default: break;
    }
    return value;
}

static uint32_t pad_pattern(uint32_t *random)
{
    static const uint8_t pads[] = { 0x00, 0x00, 0x00, 0x10, 0x20, 0x40, 0x80,
                                    0x50, 0x90, 0x60, 0xA0 };
    uint32_t pad = BELOW(8u) == 0u ? BELOW(256u) : pads[BELOW(sizeof pads)];
    if (BELOW(3u) == 0u) pad |= BELOW(16u);
    return pad;
}

static uint32_t held_pattern(uint32_t *random)
{
    if (!combo) return pad_pattern(random);
    return combo & (BELOW(4u) == 0u ? 0u : BELOW(2u) ? 0xF0u : BELOW(2u) ? 0xC0u : 0x30u);
}

static unsigned length_of(unsigned command)
{
    static const uint8_t lengths[0x57] = {
        1, 1, 5, 5, 3, 4, 2, 2, 3, 2, 2, 5, 1, 5, 5, 5,       /* 00 */
        9, 1, 1, 1, 5, 3, 7, 3, 3, 3, 3, 3, 3, 3, 3, 3,       /* 10 */
        3, 13, 2, 9, 2, 2, 2, 2, 2, 2, 2, 2, 2, 3, 2, 4,      /* 20 */
        5, 5, 2, 5, 1, 2, 2, 1, 1, 2, 6, 6, 9, 9, 2, 2,       /* 30 */
        7, 7, 7, 7, 1, 2, 2, 3, 2, 2, 2, 2, 5, 6, 9, 3,       /* 40 */
        1, 2, 5, 9, 3, 1, 3                                   /* 50 */
    };
    return command < 0x57u ? lengths[command] : 1u;
}

static uint32_t motion_request(uint32_t *random)
{
    const uint32_t id = BELOW(8u) == 0u ? 0x0B90u + BELOW(16u) : 1u + BELOW(0x0B8Fu);
    return (any(random) & ~0x1FFFu) | id;
}

static void w16(uint8_t *p, uint32_t value)
{
    p[0] = (uint8_t)value;
    p[1] = (uint8_t)(value >> 8);
}

static void w32(uint8_t *p, uint32_t value)
{
    w16(p, value);
    w16(p + 2, value >> 16);
}

/* Puts one program at PROGRAM_BASE in the guest's image and the port's. */
static void place_program(uint8_t *code, uint8_t *image, const uint8_t *bytes,
                          unsigned size)
{
    memset(code + (PROGRAM_BASE - IMAGE_BASE), 0, PROGRAM_LEN);
    memcpy(code + (PROGRAM_BASE - IMAGE_BASE), bytes, size);
    memcpy(image + (PROGRAM_BASE - IMAGE_BASE), code + (PROGRAM_BASE - IMAGE_BASE),
           PROGRAM_LEN);
}

/* A random program; jumps only go forward. */
static uint32_t build_program(uint8_t *code, uint8_t *image, uint32_t *random,
                              uint32_t *tails, unsigned *tail_count)
{
    static uint8_t bytes[MAX_INSTRUCTIONS * 13u + 64u];
    unsigned command[MAX_INSTRUCTIONS], start[MAX_INSTRUCTIONS + 1u];
    const unsigned count = 2u + BELOW(MAX_INSTRUCTIONS - 2u);
    unsigned size = 0;

    for (unsigned i = 0; i < count; ++i) {
        unsigned op = BELOW(0x57u);
        /* directions and saved alternatives drive the search: more of them */
        if (BELOW(3u) == 0u) op = 0x04u + BELOW(7u);
        if (BELOW(10u) == 0u) op = 0x0Bu + BELOW(3u);
        if (BELOW(300u) == 0u) op = 0x57u + BELOW(0xA9u);
        /* endings are rare inside, so that programs run long enough */
        if (op <= 0x03u && BELOW(4u)) op = 0x24u + BELOW(8u);
        command[i] = op;
        start[i] = size;
        size += length_of(op);
    }
    start[count] = size;
    for (unsigned i = 0; i < size + 16u; ++i) bytes[i] = (uint8_t)mix(random);
    bytes[size] = (uint8_t)BELOW(3u); /* end, stop or request */

    for (unsigned i = 0; i < count; ++i) {
        uint8_t *p = bytes + start[i];
        const unsigned op = command[i];
#define AHEAD (PROGRAM_BASE + 0x80000000u + start[i + 1u + BELOW(count - i)])
        p[0] = (uint8_t)op;
        switch (op) {
        case 0x02: case 0x03: case 0x33: case 0x52: w32(p + 1, motion_request(random)); break;
        case 0x04: case 0x08: w16(p + 1, BELOW(8u) == 0u ? any(random) : held_pattern(random) | (combo && BELOW(4u) ? 0u : BELOW(4u) << 8)); break;
        case 0x05: w16(p + 1, BELOW(8u) == 0u ? any(random) : combo && BELOW(2u) ? combo : pad_pattern(random) | BELOW(4u) << 8); p[3] = (uint8_t)(BELOW(6u)); break;
        case 0x06: case 0x07: case 0x09: {
            static const uint8_t numbers[] = { 4, 5, 6, 7, 22, 23 };
            p[1] = (uint8_t)(BELOW(8u) == 0u ? BELOW(40u) : numbers[BELOW(6u)]);
            break;
        }
        case 0x0A: p[1] = (uint8_t)(BELOW(3u) ? BELOW(16u) : mix(random)); break;
        case 0x0B: case 0x0D: case 0x14: w32(p + 1, AHEAD); break;
        case 0x0F: case 0x10:
            w16(p + 1, 0x3Eu + 2u * BELOW(3u));
            w16(p + 3, BELOW(5u) == 0u ? any(random) : BELOW(4u));
            if (op == 0x10u) w32(p + 5, AHEAD);
            break;
        case 0x15: case 0x16: case 0x17: case 0x18:
            w16(p + 1, BELOW(4u));
            if (op == 0x16u) w32(p + 3, AHEAD);
            break;
        case 0x19: case 0x1A: case 0x1B: case 0x1C: case 0x1D: case 0x1E: {
            uint32_t field = BELOW(3u) ? 0x1B80u + 4u * BELOW(64u)
                                       : BELOW(VF3_MOVE_ACTOR_SIZE - 4u);
            if (keep_pointers && op >= 0x1Cu && field + 4u > VF3_MOVE_RESUME &&
                field < VF3_MOVE_PENDING + 4u)
                field += 12u;
            w16(p + 1, field);
            break;
        }
        case 0x1F: case 0x20: w16(p + 1, BELOW(4u)); break;
        case 0x21: w32(p + 1, AHEAD); w32(p + 5, AHEAD); w32(p + 9, AHEAD); break;
        case 0x22: p[1] = (uint8_t)(BELOW(2u)); break;
        case 0x23:
            w16(p + 1, BELOW(2u) ? BELOW(3u) : any(random));
            if (keep_pointers) w32(p + 5, AHEAD); /* the program left for later */
            break;
        case 0x24: case 0x25: case 0x26: case 0x27: case 0x28: case 0x29:
        case 0x2A: case 0x2B: case 0x2C: case 0x2E: case 0x32: case 0x35:
        case 0x36: case 0x48: case 0x49: case 0x4A: case 0x4B:
            p[1] = (uint8_t)(BELOW(40u));
            break;
        case 0x2D: w16(p + 1, BELOW(4u)); break;
        case 0x2F: w16(p + 1, 0x40u + 2u * BELOW(8u)); p[3] = (uint8_t)(BELOW(8u)); break;
        case 0x30: case 0x31: case 0x4C: {
            const float limit = (float)BELOW(64u) / 16.0f - 1.0f;
            uint32_t bits;
            memcpy(&bits, &limit, 4);
            w32(p + 1, BELOW(10u) == 0u ? any(random) : bits);
            break;
        }
        case 0x39: p[1] = (uint8_t)(BELOW(8u)); break;
        case 0x3A: case 0x3B: p[1] = (uint8_t)(BELOW(34u)); w32(p + 2, AHEAD); break;
        case 0x3C: case 0x3D: w32(p + 1, scattered(random)); w32(p + 5, AHEAD); break;
        case 0x3E: case 0x3F: p[1] = (uint8_t)(BELOW(4u)); break;
        case 0x40: case 0x42: w16(p + 5, BELOW(2u) ? 0x140Cu : any(random)); break;
        case 0x41: w16(p + 5, BELOW(2u) ? 0x5Cu : 0x1400u + 4u * BELOW(16u)); break;
        case 0x43: {
            const float limit = (float)BELOW(64u) / 16.0f - 1.0f;
            uint32_t bits;
            memcpy(&bits, &limit, 4);
            w32(p + 1, bits);
            w16(p + 5, BELOW(2u) ? 0x5Cu : 0x1400u + 4u * BELOW(16u));
            break;
        }
        case 0x47: w16(p + 1, BELOW(VF3_MOVE_ACTOR_SIZE - 4u)); break;
        case 0x4D: p[5] = (uint8_t)(BELOW(2u)); break;
        case 0x4E: case 0x53: w32(p + 1, scattered(random)); w32(p + 5, motion_request(random)); break;
        case 0x4F: case 0x56: w16(p + 1, BELOW(4u) == 0u ? 0xFFFFu : BELOW(3u)); break;
        case 0x51: p[1] = (uint8_t)(BELOW(4u)); break;
        case 0x54: w16(p + 1, BELOW(2u) ? any(random) : 0x4000u + BELOW(0x2000u)); break;
        default: break;
        }
#undef AHEAD
    }
    place_program(code, image, bytes, size + 16u);
    for (*tail_count = 0; *tail_count < 4u; ++*tail_count)
        tails[*tail_count] = PROGRAM_BASE + 0x80000000u + start[BELOW(count)];
    return PROGRAM_BASE + 0x80000000u;
}

/* "The diagonal, then its parts for a few changes, then this one": only the
 * repeat count of command 0x05 decides whether the motion is asked, which
 * random programs seldom show. */
static uint32_t repeat_program(uint8_t *code, uint8_t *image, uint32_t *random,
                               uint32_t *tails, unsigned *tail_count)
{
    uint8_t bytes[32] = { 0x04u, 0, 0, 0x05u, 0, 0, 0, 0x04u, 0, 0, 0x02u };
    w16(bytes + 1, combo);
    w16(bytes + 4, combo);
    bytes[6] = (uint8_t)BELOW(4u);
    w16(bytes + 8, held_pattern(random));
    w32(bytes + 11, motion_request(random));
    place_program(code, image, bytes, sizeof bytes);
    for (*tail_count = 0; *tail_count < 4u; ++*tail_count)
        tails[*tail_count] = PROGRAM_BASE + 0x80000000u;
    return PROGRAM_BASE + 0x80000000u;
}

#endif
