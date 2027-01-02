/* The readable cloth against the game's own 1ST_READ.BIN, for every costume.
 *   retail_cloth_test ASSETS [FRAMES] */
#include "retail/fighter_cloth.h"
#include "retail/fighter_core.h"
#include "retail/fighter_pieces.h"
#include "retail_rig.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    COSTUMES = 26, MODELS = 0x0C2A1C3C, FILES = 0x0CE00000, FILE_ROOM = 0x00060000,
    STATES = FILES + 2 * FILE_ROOM, /* the rig's own blocks lie over variables of the program */
    STATE_A = 0x0C29BBCC, STATE_B = 0x0C29BBE0, PANEL_LIST = 0x0C0F30D4,
    POINTS = 0x0C2B05F4, POINTS_END = 0x0C2B34D4 + 2 * 6000
};
static const char names[COSTUMES][4] = { "AKI", "JAC", "SAR", "KAG", "LAU", "JEF", "PAI", "WOL", "SUI",
    "DUR", "TOU", "AIK", "RIK", "AK2", "JA2", "SA2", "KA2", "LA2", "JE2", "PA2", "WO2", "SU2", "DU2",
    "TO2", "AI2", "RI2" };
static const uint8_t kinds[COSTUMES] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,
                                         0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };

static uint8_t *read_model(const char *assets, unsigned costume, size_t *size)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/ROB_%s.POL", assets, names[costume]);
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    uint8_t *data = calloc(1, FILE_ROOM);
    *size = data ? fread(data, 1, FILE_ROOM, file) : 0;
    fclose(file);
    return data;
}

/* What the game's loader does with the cloth's models: the offsets in the file
 * become addresses, and the table finds each by its number. */
static void place_models(retail_rig *rig, uint32_t base, unsigned costume, const uint8_t *data, size_t size)
{
    memcpy(rig->ram + (base & 0x00FFFFFFu), data, size);
    const uint32_t row = PANEL_LIST + 8u * costume, list = rig_word(rig, row);
    for (uint32_t i = 0; list && i < rig_word(rig, row + 4u); ++i) {
        const uint32_t model = sh4_read(&rig->cpu, rig_word(rig, list + 12u * i + 4u) + 4u, 2);
        vf3_fighter_piece piece;
        if (!vf3_fighter_piece_find(costume, model, &piece)) {
            printf("costume %u has no model %x\n", costume, (unsigned)model);
            continue;
        }
        uint32_t node = rig_word(rig, base + rig_word(rig, base + rig_word(rig, base + 16u) + 4u * piece.slot));
        sh4_write(&rig->cpu, MODELS + 4u * model, base + node, 4);
        while (node) {
            const uint32_t block = rig_word(rig, base + node + 4u), next = rig_word(rig, base + node + 0x2Cu);
            sh4_write(&rig->cpu, base + node + 4u, base + block, 4);
            sh4_write(&rig->cpu, base + block + 4u, base + rig_word(rig, base + block + 4u), 4);
            if (next) sh4_write(&rig->cpu, base + node + 0x2Cu, base + next, 4);
            node = next;
        }
    }
}

static unsigned compare(const vf3_retail *want, const vf3_retail *got, uint32_t at, uint32_t size,
                        const char *what, unsigned frame, float *worst)
{
    unsigned wrong = 0;
    for (uint32_t i = 0; i < size; i += 4u) {
        if (u32(want, at + i) == u32(got, at + i)) continue;
        const float off = fabsf(f32(want, at + i) - f32(got, at + i));
        if (off < 0.0005f) { /* a whole number never differs by this little */
            if (off > *worst) *worst = off;
            continue;
        }
        if (wrong++ < 4u)
            printf("  frame %u %s +%x: %08x %f, here %08x %f\n", frame, what, (unsigned)i,
                   (unsigned)u32(want, at + i), f32(want, at + i), (unsigned)u32(got, at + i), f32(got, at + i));
    }
    return wrong;
}

int main(int argc, char **argv)
{
    static retail_rig rig;
    const unsigned frames = argc > 2 ? (unsigned)atoi(argv[2]) : 200u;
    unsigned failures = 0, steps = 0;
    float worst = 0;
    if (argc < 2) return 2;
    vf3_retail mine = { .ram = calloc(1, VF3_RAM_SIZE) };
    if (!mine.ram || rig_load(&rig, argv[1], "MTAKIJAC.BIN", 1)) return 1;
    const vf3_retail original = { .ram = rig.ram };
    for (unsigned costume = 0; costume < COSTUMES; ++costume) {
        const unsigned costumes[2] = { costume, (costume + 5u) % COSTUMES };
        uint8_t *model[2];
        size_t size[2];
        unsigned wrong = 0, panels = 0;
        if (rig_round(&rig, 0, 1)) return 1;
        const uint32_t state[2] = { STATES, STATES + 0x1000u };
        sh4_write(&rig.cpu, STATE_A, state[0], 4);
        sh4_write(&rig.cpu, STATE_B, state[1], 4);
        for (unsigned i = 0; i < 2u; ++i) {
            const uint32_t f = RIG_FIGHTER(i);
            model[i] = read_model(argv[1], costumes[i], &size[i]);
            if (!model[i]) return 1;
            sh4_write(&rig.cpu, f + F_COSTUME, costumes[i], 1);
            sh4_write(&rig.cpu, f + F_CHARACTER, kinds[costumes[i]], 1);
            place_models(&rig, FILES + i * FILE_ROOM, costumes[i], model[i], size[i]);
            sh4_write(&rig.cpu, state[i], 1, 4);
            sh4_write(&rig.cpu, state[i] + 4u, i, 1);
            sh4_write(&rig.cpu, state[i] + 0x10u, 0, 4);
        }
        for (unsigned frame = 0; frame <= frames && !wrong; ++frame) {
            if (frame) {
                for (unsigned i = 0; i < 2u; ++i) sh4_write(&rig.cpu, RIG_FIGHTER(i) + F_CHARACTER, i, 1);
                if (rig_frame(&rig, frame % 40u < 12u ? 0x41u : 0u, frame % 30u < 10u ? 0x82u : 0u)) return 1;
                for (unsigned i = 0; i < 2u; ++i)
                    sh4_write(&rig.cpu, RIG_FIGHTER(i) + F_CHARACTER, kinds[costumes[i]], 1);
            }
            memcpy(mine.ram, rig.ram, VF3_RAM_SIZE);
            for (unsigned i = 0; i < 2u; ++i) {
                if (sh4_call(&rig.cpu, frame ? 0x0C06F3BAu : 0x0C06EF3Cu, &state[i], 1, 5000000u)) {
                    printf("%s %s frame %u side %u: %s at %08x\n", names[costumes[0]], names[costumes[1]], frame, i,
                           rig.cpu.error, (unsigned)rig.cpu.error_pc);
                    return 1;
                }
                const fight_float last = fight_float_begin();
                if (frame) cloth_step(&mine, RIG_FIGHTER(i));
                else if (!cloth_begin(&mine, RIG_FIGHTER(i), model[i], size[i])) return 1;
                fight_float_end(last);
                const uint32_t count = rig_word(&rig, state[i] + 0x10u);
                wrong += count != u32(&mine, state[i] + 0x10u);
                for (uint32_t k = 0; k < count; ++k) {
                    wrong += compare(&original, &mine, state[i] + 0x14u + k * 0xB8u, 0xB8u, "panel", frame, &worst);
                    ++panels;
                }
            }
            wrong += compare(&original, &mine, POINTS, POINTS_END - POINTS, "points", frame, &worst);
        }
        steps += panels;
        if (panels) printf("costumes %s and %s: %u panel steps, %s\n", names[costumes[0]], names[costumes[1]],
                           panels, wrong ? "DIFFERENT" : "same");
        failures += wrong != 0;
        free(model[0]);
        free(model[1]);
    }
    printf("%u panel steps, farthest %g, %u pairs differ\n", steps, (double)worst, failures);
    free(mine.ram);
    rig_close(&rig);
    return failures != 0;
}
