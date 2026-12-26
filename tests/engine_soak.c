/* engine_soak.c - chain ticks of the translated engine from one captured frame.
 *
 *   vf3enginesoak <snapshot> <ticks> [--pad <seed>] [--keep-health]
 *                 [--report <every>] [--dump <tick> <file>]
 *                 [--hashes] [--no-readable]
 *
 * <snapshot> is a `tools/flycast_capture.py --reference-state-pc-series
 * 0x8c09616a:...` dump.  It holds game memory, so it stays outside the
 * repository.  --pad drives player one with random inputs; --keep-health
 * refills both bars so a long run never reaches a round end.  Stops at the
 * first tick that fails and reports the speed.  --hashes prints a hash of
 * memory (without the stack) after every tick and --no-readable runs the
 * generated translation without the readable ports; tools/readable_diff.py
 * compares the two. */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "fight/native_frame.h"
#include "fight/native_tick.h"
#include "fight/readable.h"

#define ACTOR_POINTERS 0x0C29BB94u
#define PLAYER_PAD     0x0C29B99Du
#define GBR            0x0C16B880u

static uint8_t *ram;

static uint32_t at(uint32_t a) { return (a & 0x1FFFFFFFu) - VF3_NATIVE_RAM_BASE; }
static uint32_t u32(uint32_t a) { uint32_t v; memcpy(&v, ram + at(a), 4); return v; }
static unsigned u16(uint32_t a) { uint16_t v; memcpy(&v, ram + at(a), 2); return v; }
static float f32(uint32_t a) { float v; memcpy(&v, ram + at(a), 4); return v; }

static uint64_t memory_hash(void)
{
    uint64_t h = 1469598103934665603ull;
    for (uint32_t k = 0; k < VF3_NATIVE_RAM_LEN; k += 4) {
        if (k >= 0x310000u && k < 0x320000u) continue;  /* stack */
        uint32_t w;
        memcpy(&w, ram + k, 4);
        h = (h ^ w) * 1099511628211ull;
    }
    return h;
}

static uint8_t random_pad(uint32_t *state, unsigned *hold, uint8_t pad)
{
    static const uint8_t moves[] = {
        0, 0, 0x40, 0x80, 0x10, 0x20, 0x01, 0x02, 0x04, 0x05, 0x41, 0x42, 0x81, 0x82,
        0x11, 0x12, 0x14, 0x21, 0x22, 0x50, 0x60, 0x90, 0xA0, 0x03, 0x06, 0x07, 0x08,
        0x44, 0x84, 0x51, 0x92 };
    if (!*hold) {
        *state ^= *state << 13; *state ^= *state >> 17; *state ^= *state << 5;
        pad = moves[*state % sizeof moves];
        *hold = 1u + (*state >> 8) % 14u;
    }
    --*hold;
    return pad;
}

int main(int argc, char **argv)
{
    uint32_t regs[37], seed = 0, state = 0;
    unsigned ticks, every = 100, dump_at = 0, hold = 0, tick;
    int keep_health = 0, hashes = 0;
    const char *dump_path = NULL;
    uint8_t pad = 0;
    vf3_native_frame frame;
    static vf3_native_tick_result result;

    if (argc < 3) {
        fputs("usage: vf3enginesoak <snapshot> <ticks> [--pad <seed>] [--keep-health]"
              " [--report <every>] [--dump <tick> <file>]\n", stderr);
        return 2;
    }
    ticks = (unsigned)strtoul(argv[2], NULL, 0);
    for (int i = 3; i < argc; ++i) {
        if (!strcmp(argv[i], "--keep-health")) keep_health = 1;
        else if (!strcmp(argv[i], "--hashes")) hashes = 1;
        else if (!strcmp(argv[i], "--no-readable")) vf3_readable_off = 1;
        else if (!strcmp(argv[i], "--pad") && i + 1 < argc) seed = (uint32_t)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--report") && i + 1 < argc) every = (unsigned)strtoul(argv[++i], NULL, 0);
        else if (!strcmp(argv[i], "--dump") && i + 2 < argc) {
            dump_at = (unsigned)strtoul(argv[++i], NULL, 0);
            dump_path = argv[++i];
        } else {
            fprintf(stderr, "unknown option %s\n", argv[i]);
            return 2;
        }
    }
    if (!every) every = 1;
    if (!vf3_native_load_snapshot(argv[1], 0, regs, &ram)) {
        fprintf(stderr, "cannot read %s\n", argv[1]);
        return 2;
    }
    vf3_native_frame_init(&frame, ram);
    const uint32_t p1 = u32(ACTOR_POINTERS), p2 = u32(ACTOR_POINTERS + 4);
    state = seed | 1u;
    const clock_t begin = clock();
    for (tick = 1; tick <= ticks; ++tick) {
        vf3_native_frame_begin(&frame, ram);
        if (seed) ram[at(PLAYER_PAD)] = pad = random_pad(&state, &hold, pad);
        if (keep_health) {
            const uint16_t full = 200;
            memcpy(ram + at(p1 + 0x46), &full, 2);
            memcpy(ram + at(p2 + 0x46), &full, 2);
        }
        vf3_native_tick_run(ram, regs, VF3_NATIVE_SCHED_ENTRY, GBR, &result);
        if (!result.ok || result.unowned_calls) {
            printf("tick %u FAILED at %08x, unowned %u (first %08x), outside RAM %u\n", tick,
                   result.failed_pc, result.unowned_calls, result.first_unowned, result.oob);
            return 1;
        }
        if (hashes) printf("hash %u %016llx\n", tick, (unsigned long long)memory_hash());
        if (tick == dump_at) {
            FILE *out = fopen(dump_path, "wb");
            if (!out || fwrite(ram, 1, VF3_NATIVE_RAM_LEN, out) != VF3_NATIVE_RAM_LEN) {
                fprintf(stderr, "cannot write %s\n", dump_path);
                return 2;
            }
            fclose(out);
        }
        if (tick == 1 || tick % every == 0) {
            const float dx = f32(p1 + 0x10) - f32(p2 + 0x10), dz = f32(p1 + 0x18) - f32(p2 + 0x18);
            printf("tick %5u | P1 hp %3u motion %04x | P2 hp %3u motion %04x pad %02x | apart %.2f | TA words %u\n",
                   tick, u16(p1 + 0x46), u16(p1 + 0x3C), u16(p2 + 0x46), u16(p2 + 0x3C),
                   ram[at(p2 + 0x1B80)], (double)sqrtf(dx * dx + dz * dz), result.ta_words);
        }
    }
    const double seconds = (double)(clock() - begin) / CLOCKS_PER_SEC;
    printf("ran %u ticks in %.2f s (%.0f ticks/s)\n", ticks, seconds, seconds > 0 ? ticks / seconds : 0.0);
    return 0;
}
