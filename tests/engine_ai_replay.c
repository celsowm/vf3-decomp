/* engine_ai_replay.c - the original engine with the readable CPU AI and the
 * readable choice of moves against the same engine with the translated ones,
 * both fed the same pad.  All of RAM has to stay equal after every frame,
 * except the guest stack below the scheduler, where only the translated code
 * leaves its scratch words, and one word of the move task's record that holds
 * a pointer into that stack.
 *
 * The tick keeps device state in globals, so each engine gets its own process:
 * a run writes one hash of RAM per frame, and at the first differing hash both
 * run again to dump that frame's RAM.
 *
 * Usage: vf3engineai [frames] [snapshot]       (exit 77 = no snapshot)
 *        vf3engineai --control [frames] [snapshot]   both engines translated */
#include "native_port_engine.h"
#include "native_port_engine_ai.h"
#include "native_port_engine_moves.h"

#include "fight/native_tick.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define SNAPSHOT "extract/analysis/enginestart-v1/reference_state.bin.000785"
#define STACK_LOW (0x0C31E000u - 0x0C000000u)
#define STACK_TOP (0x0C31FA44u - 0x0C000000u) /* the scheduler's stack pointer */
#define ROUND 1200u /* frames before the engine starts again */
#define NO_WORD 0xFFFFFF00u

static uint32_t mix(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state >> 8;
}

/* Hold one of these for a while: stand, walk, punch, kick, guard, escape,
 * throw and the combinations that start other moves. */
static uint8_t next_pad(uint32_t *random)
{
    static const uint8_t pads[] = { 0x00, 0x00, 0x10, 0x10, 0x20, 0x01, 0x02, 0x04,
                                    0x08, 0x05, 0x11, 0x12, 0x21, 0x06, 0x40, 0x80 };
    return pads[mix(random) % sizeof pads];
}

/* Where in RAM the move task's dead stack pointer sits. */
static uint32_t dead_word(void)
{
    const uint32_t record = vf3_port_engine_move_context();
    return record ? (record & 0x1FFFFFFFu) - 0x0C000000u + 20u : NO_WORD;
}

static uint64_t fold(uint64_t hash, const uint8_t *ram, uint32_t from, uint32_t to,
                     uint32_t dead)
{
    for (uint32_t i = from; i + 8u <= to; i += 8u) {
        uint64_t word;
        memcpy(&word, ram + i, sizeof word);
        if (i < dead + 4u && dead < i + 8u)
            for (uint32_t b = 0; b < 8u; ++b)
                if (i + b - dead < 4u) word &= ~(0xFFull << (8u * b));
        hash = (hash ^ word) * 0x100000001B3u;
    }
    return hash;
}

/* One engine for `frames` frames.  With a dump frame, stop there and write its
 * RAM; else write every frame's hash. */
static int run(int readable, unsigned frames, long dump, const char *out,
               const char *snapshot)
{
    vf3_port_engine *engine = vf3_port_engine_load(snapshot);
    FILE *file = fopen(out, "wb");
    uint32_t random = 7u;
    unsigned held = 0, rounds = 1;
    uint8_t pad = 0;

    if (!engine || !file) return 1;
    vf3_port_engine_translated(engine, !readable);
    for (unsigned n = 0; n < frames; ++n) {
        if (!held) {
            pad = next_pad(&random);
            held = 1u + mix(&random) % 24u;
        }
        --held;
        if (!vf3_port_engine_step(engine, pad)) {
            fprintf(stderr, "engine_ai: frame %u: the engine stopped\n", n);
            return 1;
        }
        const uint8_t *ram = vf3_port_engine_ram(engine);
        if (dump == (long)n) {
            static const uint8_t blank[4];
            const uint32_t dead = dead_word();
            int ok;
            if (dead < VF3_NATIVE_RAM_LEN - 4u)
                ok = fwrite(ram, 1, dead, file) == dead && fwrite(blank, 1, 4u, file) == 4u &&
                     fwrite(ram + dead + 4u, 1, VF3_NATIVE_RAM_LEN - dead - 4u, file) ==
                         VF3_NATIVE_RAM_LEN - dead - 4u;
            else
                ok = fwrite(ram, 1, VF3_NATIVE_RAM_LEN, file) == VF3_NATIVE_RAM_LEN;
            return fclose(file) || !ok;
        }
        if (dump < 0) {
            const uint32_t dead = dead_word();
            uint64_t hash = fold(0xCBF29CE484222325u, ram, 0, STACK_LOW, dead);
            hash = fold(hash, ram, STACK_TOP, VF3_NATIVE_RAM_LEN, dead);
            if (fwrite(&hash, sizeof hash, 1, file) != 1) return 1;
        }
        vf3_port_engine_actor first, second;
        vf3_port_engine_read(engine, 0, &first);
        vf3_port_engine_read(engine, 1, &second);
        if (!first.health || !second.health || n % ROUND == ROUND - 1u) {
            vf3_port_engine_restart(engine);
            ++rounds;
        }
    }
    vf3_port_engine_free(engine);
    if (fclose(file)) return 1;
    if (readable) {
        printf("engine_ai: %u frames in %u rounds, %u readable steps, behaviours %04x\n",
               frames, rounds, vf3_port_engine_ai_steps(), vf3_port_engine_ai_behaviours());
        printf("engine_ai: %u readable move frames, %u requests changed\n",
               vf3_port_engine_move_steps(), vf3_port_engine_move_requests());
        /* the comparison is empty when the readable code never ran */
        if (vf3_port_engine_ai_steps() <= frames / 2u ||
            vf3_port_engine_move_steps() <= frames / 2u || !vf3_port_engine_move_requests()) {
            fprintf(stderr, "engine_ai: the readable code did not run\n");
            return 1;
        }
    }
    return 0;
}

static int spawn(const char *self, const char *who, unsigned frames, long dump,
                 const char *out, const char *snapshot)
{
    char command[2048];
#ifdef _WIN32
    const char *const form = "\"\"%s\" --run %s %u %ld \"%s\" \"%s\"\"";
#else
    const char *const form = "\"%s\" --run %s %u %ld \"%s\" \"%s\"";
#endif
    snprintf(command, sizeof command, form, self, who, frames, dump, out, snapshot);
    fflush(stdout);
    return system(command);
}

static uint8_t *slurp(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    uint8_t *data = 0;

    *size = 0;
    if (!file) return 0;
    data = malloc(VF3_NATIVE_RAM_LEN);
    if (data) *size = fread(data, 1, VF3_NATIVE_RAM_LEN, file);
    fclose(file);
    return data;
}

int main(int argc, char **argv)
{
    if (argc == 7 && !strcmp(argv[1], "--run"))
        return run(!strcmp(argv[2], "readable"), (unsigned)strtoul(argv[3], 0, 10),
                   strtol(argv[4], 0, 10), argv[5], argv[6]);

    const int control = argc > 1 && !strcmp(argv[1], "--control");
    const unsigned frames = argc > 1 + control ? (unsigned)atoi(argv[1 + control]) : 3600u;
    const char *snapshot = argc > 2 + control ? argv[2 + control] : SNAPSHOT;
    const char *const ours = control ? "translated" : "readable";
    char first[1024], second[1024];
    FILE *file = fopen(snapshot, "rb");

    if (!file) {
        fprintf(stderr, "engine_ai: cannot open %s\n", snapshot);
        return 77;
    }
    fclose(file);
    snprintf(first, sizeof first, "%s.ours", argv[0]);
    snprintf(second, sizeof second, "%s.theirs", argv[0]);
    if (spawn(argv[0], ours, frames, -1, first, snapshot) ||
        spawn(argv[0], "translated", frames, -1, second, snapshot))
        return 1;

    size_t a_size, b_size;
    uint8_t *a = slurp(first, &a_size), *b = slurp(second, &b_size);
    int failed = 1;
    if (a && b && a_size == frames * sizeof(uint64_t) && b_size == a_size) {
        unsigned n = 0;
        while (n < frames && !memcmp(a + 8u * n, b + 8u * n, 8u)) ++n;
        failed = n < frames;
        if (failed) {
            free(a);
            free(b);
            a = b = 0;
            if (!spawn(argv[0], ours, frames, (long)n, first, snapshot) &&
                !spawn(argv[0], "translated", frames, (long)n, second, snapshot)) {
                a = slurp(first, &a_size);
                b = slurp(second, &b_size);
            }
            unsigned shown = 0;
            for (uint32_t i = 0; a && b && i < VF3_NATIVE_RAM_LEN && shown < 24u; ++i) {
                if (a[i] == b[i] || (i >= STACK_LOW && i < STACK_TOP)) continue;
                fprintf(stderr, "engine_ai: frame %u: %08x is %02x, translated %02x\n", n,
                        0x0C000000u + i, a[i], b[i]);
                ++shown;
            }
            if (!shown) fprintf(stderr, "engine_ai: frame %u differs\n", n);
        }
    }
    free(a);
    free(b);
    remove(first);
    remove(second);
    printf("engine_ai: %u frames, %s against translated - %s\n", frames, ours,
           failed ? "FAIL" : "PASS");
    return failed;
}
