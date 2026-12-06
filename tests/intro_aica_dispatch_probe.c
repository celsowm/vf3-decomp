#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/native_tick.h"
#include "sys/aica_arm.h"
#include "sys/aica_model.h"
#include "sys/arm7.h"

#define SH4_CYCLES_PER_INSN_Q16 121280u
#define AICA_SAMPLE_CYCLES 4535u
#define SAMPLE_CHUNK 735u

static uint32_t first_budget;
static uint64_t sound_samples;
static int have_budget;
static int16_t pcm[SAMPLE_CHUNK * 2u];

static uint32_t stop_budget(vf3_matrix_state *state) { (void)state; return 0; }

static void sync_sound_bus(uint32_t budget_left)
{
    if (!have_budget) { first_budget = budget_left; have_budget = 1; }
    const uint32_t steps = first_budget - budget_left;
    const uint64_t target = (((uint64_t)steps * SH4_CYCLES_PER_INSN_Q16) >> 16) / AICA_SAMPLE_CYCLES;
    while (sound_samples < target) {
        const uint64_t pending = target - sound_samples;
        const unsigned count = pending < SAMPLE_CHUNK ? (unsigned)pending : SAMPLE_CHUNK;
        vf3_native_aica_mix(pcm, count);
        sound_samples += count;
    }
}

static int load_seed(const char *path, uint8_t **data, uint32_t lengths[4])
{
    FILE *f = fopen(path, "rb"); char magic[8];
    if (!f) return 0;
    if (fread(magic, 1, 8, f) != 8 || memcmp(magic, "VF3ASD1\0", 8) ||
        fread(lengths, 4, 4, f) != 4) { fclose(f); return 0; }
    const size_t n = 24u + (size_t)lengths[0] + lengths[1] + lengths[2] + lengths[3];
    *data = malloc(n);
    if (!*data) { fclose(f); return 0; }
    memcpy(*data, magic, 8); memcpy(*data + 8, lengths, 16);
    if (fread(*data + 24, 1, n - 24, f) != n - 24) { free(*data); *data = NULL; fclose(f); return 0; }
    fclose(f); return 1;
}

int main(int argc, char **argv)
{
    if (argc != 4) return 2;
    uint32_t lengths[4], regs[37], expected_regs[37];
    uint8_t *seed = NULL, *ram = NULL, *expected_ram = NULL;
    if (!load_seed(argv[1], &seed, lengths) ||
        !vf3_native_load_snapshot(argv[2], 0, regs, &ram) ||
        !vf3_native_load_snapshot(argv[3], 0, expected_regs, &expected_ram)) return 2;
    const uint8_t *p = seed + 24;
    const uint8_t *aica_regs = p; p += lengths[0];
    const uint8_t *aica_ram = p; p += lengths[1];
    const uint8_t *channels = p; p += lengths[2];
    vf3_native_aica_replay_init(aica_regs, aica_ram, channels, NULL, 0);
    vf3_native_aica_live_seed(p, 64);
    first_budget = 50000000u; have_budget = 1; sound_samples = 0;
    vf3_native_aica_set_sync(sync_sound_bus);
    vf3_aica_arm_trace_begin(200000u);
    vf3_native_set_budget_hook(stop_budget); vf3_native_set_budget(50000000u);
    vf3_native_set_stop(0x0c0c621cu);
    vf3_native_tick_result result;
    const int ok = vf3_native_tick_run(ram, regs, 0x0c0406b2u, 0x0c16b880u, &result);
    vf3_aica_arm_trace_end();
    vf3_native_set_stop(0); vf3_native_set_budget(0); vf3_native_set_budget_hook(NULL);
    vf3_native_aica_set_sync(NULL);
    unsigned instructions, halted, channel_writes, reg_writes, fiq; uint64_t cycles; uint32_t pc;
    vf3_native_aica_arm_stats(&instructions, &cycles, &halted, &channel_writes, &reg_writes, &pc, &fiq);
    const vf3_aica_model *model = vf3_native_aica_model();
    {
        const uint32_t count = vf3_aica_arm_trace_count();
        const uint64_t *trace = vf3_aica_arm_trace_get();
        FILE *file = fopen("build/intro_aica_native_writes.bin", "wb");
        if (file) {
            fwrite(trace, sizeof(*trace), (size_t)count * 5u, file);
            fclose(file);
            fprintf(stderr, "native ARM wrote %u entries to build/intro_aica_native_writes.bin\n", count);
        }
    }
    unsigned reg_diffs = 0;
    for (unsigned i = 0; i < 37; ++i) {
        if (result.regs[i] == expected_regs[i]) continue;
        ++reg_diffs;
        fprintf(stderr, "  reg[%u] got=%08x want=%08x\n", i, result.regs[i], expected_regs[i]);
    }
    unsigned ram_diffs = 0;
    unsigned shown_ram_diffs = 0;
    for (unsigned i = 0; i < VF3_NATIVE_RAM_LEN; ++i) {
        if (ram[i] == expected_ram[i]) continue;
        ++ram_diffs;
        if (shown_ram_diffs++ < 32)
            fprintf(stderr, "  ram[%08x] got=%02x want=%02x\n", 0x0c000000u + i, ram[i], expected_ram[i]);
    }
    for (unsigned i = 0, ranges = 0; i < VF3_NATIVE_RAM_LEN && ranges < 32;) {
        if (ram[i] == expected_ram[i]) { ++i; continue; }
        const unsigned first = i;
        do { ++i; } while (i < VF3_NATIVE_RAM_LEN && ram[i] != expected_ram[i]);
        fprintf(stderr, "  ram range %08x..%08x (%u bytes)\n",
                0x0c000000u + first, 0x0c000000u + i, i - first);
        ++ranges;
    }
    fprintf(stderr, "tick=%d pc=%08x r0=%08x arm=%08x ins=%u cycles=%llu fiq=%u samples=%llu regdiff=%u ramdiff=%u\n",
            ok, result.pc, result.regs[0], pc, instructions, (unsigned long long)cycles, fiq,
            (unsigned long long)sound_samples, reg_diffs, ram_diffs);
    for (unsigned at = 0xa0e8; at <= 0xa104; at += 4) {
        uint32_t v; memcpy(&v, model->ram + at, 4); fprintf(stderr, "ARAM[%04x]=%08x\n", at, v);
    }
    for (unsigned at = 0x40; at <= 0x4c; at += 4) {
        uint32_t v; memcpy(&v, model->ram + at, 4); fprintf(stderr, "ARAM[%04x]=%08x\n", at, v);
    }
    for (unsigned at = 0x438; at <= 0x45c; at += 4) {
        uint32_t v; memcpy(&v, model->ram + at, 4); fprintf(stderr, "ARAM[%04x]=%08x\n", at, v);
    }
    vf3_arm7_pc_hist_dump(100);
    free(seed); free(ram); free(expected_ram); return 0;
}
