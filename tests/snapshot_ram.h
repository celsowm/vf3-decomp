/* The 16 MiB of a captured state, as written by the Flycast probe: a 59-word
 * header (registers), then the RAM, a u64 per 32-bit word. */
#ifndef VF3_TEST_SNAPSHOT_RAM_H
#define VF3_TEST_SNAPSHOT_RAM_H

#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define RAM_BASE 0x0C000000u
#define RAM_LEN 0x01000000u
#define SNAPSHOT_HEADER 59
#define DEFAULT_SNAPSHOT \
    "extract/analysis/normal-fight-akira-punch-reaction/reference_state.bin.0c076482"

static uint8_t *ram;

static uint32_t mix(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state >> 7;
}

static uint32_t get(uint32_t address, unsigned bytes)
{
    uint32_t value = 0;
    memcpy(&value, ram + ((address & 0x1FFFFFFFu) - RAM_BASE), bytes);
    return value;
}

static void put(uint32_t address, uint32_t value, unsigned bytes)
{
    memcpy(ram + ((address & 0x1FFFFFFFu) - RAM_BASE), &value, bytes);
}

static int load_snapshot(const char *path, uint32_t *r15)
{
    FILE *file = fopen(path, "rb");
    uint64_t header[SNAPSHOT_HEADER], block[4096];
    uint32_t done = 0;

    if (!file) return 0;
    if (fread(header, 8, SNAPSHOT_HEADER, file) != SNAPSHOT_HEADER)
        done = RAM_LEN + 1u;
    while (done < RAM_LEN) {
        const size_t count = fread(block, 8, 4096, file);
        if (!count) break;
        for (size_t i = 0; i < count && done < RAM_LEN; ++i, done += 4u) {
            const uint32_t word = (uint32_t)block[i];
            memcpy(ram + done, &word, 4); /* little-endian host */
        }
    }
    fclose(file);
    *r15 = (uint32_t)header[16];
    return done == RAM_LEN;
}

#endif
