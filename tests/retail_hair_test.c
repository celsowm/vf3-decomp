/* The readable hair against the game's own 1ST_READ.BIN, for every costume.
 *   retail_hair_test ASSETS [FRAMES] */
#include "retail/fighter_core.h"
#include "retail/fighter_hair.h"
#include "retail_rig.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HAIR_STATE = 0x0C29BBF4, STATE_SIZE = 0x7000, MAX_PIECES = 400, COSTUMES = 26 };

typedef struct {
    unsigned count;
    uint32_t model[MAX_PIECES];
    float matrix[MAX_PIECES][16];
} pieces;

static void take(void *user, uint32_t model, const float matrix[16])
{
    pieces *p = user;
    if (p->count == MAX_PIECES) return;
    p->model[p->count] = model;
    memcpy(p->matrix[p->count++], matrix, 64);
}

static int take_original(sh4_runner *cpu, void *user)
{
    take(user, cpu->r[4] & 0xFFFFu, (const float *)cpu->fr[1]);
    return 1;
}

static float as_float(const uint8_t *at)
{
    float value;
    memcpy(&value, at, 4);
    return value;
}

/* Every field of the state in its own kind: floats by distance, angles by steps. */
static unsigned compare_state(const uint8_t *want, const uint8_t *got, unsigned frame, float *worst)
{
    unsigned wrong = 0;
    for (uint32_t side = 0; side < 2u; ++side) {
        uint32_t link = 0x8F0u + side * 0x3000u;
        for (unsigned n = 0;; ++n) {
            uint16_t flags, other;
            memcpy(&flags, want + link + 0x34u, 2);
            memcpy(&other, got + link + 0x34u, 2);
            int bad = flags != other;
            for (uint32_t i = 0; i < 11u; ++i) {
                const float off = fabsf(as_float(want + link + 4u * i) - as_float(got + link + 4u * i));
                if (!memcmp(want + link + 4u * i, got + link + 4u * i, 4)) continue; /* also what was never set */
                if (!(off <= *worst)) *worst = off;
                if (!(off < 0.0005f)) bad = 1;
            }
            for (uint32_t i = 0; i < 3u; ++i) {
                int16_t a, b;
                memcpy(&a, want + link + 0x2Eu + 2u * i, 2);
                memcpy(&b, got + link + 0x2Eu + 2u * i, 2);
                if (abs((int16_t)(a - b)) > 24) bad = 1;
            }
            if (bad && wrong++ < 3u) {
                printf("  frame %u side %u link %u flags %04x %04x\n", frame, side, n, flags, other);
                for (uint32_t i = 0; i < 9u; ++i)
                    printf("    %u: %f %f\n", i, as_float(want + link + 4u * i), as_float(got + link + 4u * i));
                for (uint32_t i = 0; i < 3u; ++i)
                    printf("    angle %u: %02x%02x %02x%02x\n", i, want[link + 0x2Fu + 2u * i], want[link + 0x2Eu + 2u * i],
                           got[link + 0x2Fu + 2u * i], got[link + 0x2Eu + 2u * i]);
            }
            if (!(flags & 1u)) break;
            link += flags & 2u ? 0x58u : 0x38u;
        }
    }
    return wrong;
}

static unsigned compare_pieces(const pieces *want, const pieces *got, const char *what, unsigned frame)
{
    unsigned wrong = want->count != got->count;
    for (unsigned i = 0; i < want->count && i < got->count; ++i) {
        int bad = want->model[i] != got->model[i];
        for (unsigned j = 0; j < 15u; ++j)
            if (j % 4u != 3u && !(fabsf(want->matrix[i][j] - got->matrix[i][j]) < 0.004f)) bad = 1;
        if (!bad) continue;
        if (wrong++ < 2u) {
            printf("  frame %u %s %u model %x %x\n", frame, what, i, want->model[i], got->model[i]);
            for (unsigned j = 0; j < 16u; ++j) printf("    %f %f\n", want->matrix[i][j], got->matrix[i][j]);
        }
    }
    if (want->count != got->count)
        printf("  frame %u %s: %u pieces, %u here\n", frame, what, want->count, got->count);
    return wrong;
}

int main(int argc, char **argv)
{
    static retail_rig rig;
    static pieces want, got;
    const unsigned frames = argc > 2 ? (unsigned)atoi(argv[2]) : 120u;
    unsigned failures = 0, strands = 0;
    float worst = 0;
    if (argc < 2) return 2;
    vf3_retail mine = { .ram = calloc(1, VF3_RAM_SIZE) };
    if (!mine.ram || rig_load(&rig, argv[1], "MTAKIJAC.BIN", 1)) return 1;
    sh4_write(&rig.cpu, 0x0C29BB60u, 1, 4); /* as the program does when it starts */
    sh4_add_hook(&rig.cpu, 0x0C0A7662u, take_original, &want);
    /* The second time around they are the turning heads of the selection. */
    for (unsigned turn = 0; turn < 2u * COSTUMES; ++turn) {
        const unsigned costume = turn % COSTUMES;
        const int portrait = turn >= COSTUMES;
        const unsigned costumes[2] = { costume, (costume + 5u) % COSTUMES };
        static const uint8_t kinds[COSTUMES] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,
                                                 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 11, 10, 12 };
        unsigned wrong = 0, drawn = 0;
        if (rig_round(&rig, 0, 1)) return 1;
        for (unsigned i = 0; i < 2u; ++i) {
            const uint32_t f = RIG_FIGHTER(i);
            sh4_write(&rig.cpu, f + F_COSTUME, costumes[i], 1);
        }
        const uint32_t state = rig_word(&rig, HAIR_STATE);
        const uint32_t at = state & (VF3_RAM_SIZE - 1u);
        for (unsigned i = 0; i < 2u; ++i) {
            const uint32_t f = RIG_FIGHTER(i);
            sh4_write(&rig.cpu, f + F_CHARACTER, kinds[costumes[i]], 1);
            memcpy(mine.ram, rig.ram, VF3_RAM_SIZE);
            if (sh4_call(&rig.cpu, portrait ? 0x0C0944F2u : 0x0C093B54u, &f, 1, 1000000u)) return 1;
            hair_begin(&mine, f, portrait);
            wrong += compare_state(rig.ram + at, mine.ram + at, 0, &worst);
        }
        for (unsigned frame = 1; frame <= frames && !wrong; ++frame) {
            for (unsigned i = 0; i < 2u; ++i) sh4_write(&rig.cpu, RIG_FIGHTER(i) + F_CHARACTER, i, 1);
            if (rig_frame(&rig, frame % 40u < 12u ? 0x41u : 0u, frame % 30u < 10u ? 0x82u : 0u)) return 1;
            for (unsigned i = 0; i < 2u; ++i)
                sh4_write(&rig.cpu, RIG_FIGHTER(i) + F_CHARACTER, kinds[costumes[i]], 1);
            memcpy(mine.ram, rig.ram, VF3_RAM_SIZE);
            if (sh4_call(&rig.cpu, 0x0C092268u, &state, 1, 5000000u)) {
                printf("%s at %08x\n", rig.cpu.error, rig.cpu.error_pc);
                return 1;
            }
            const fight_float last = fight_float_begin();
            hair_step(&mine);
            fight_float_end(last);
            wrong += compare_state(rig.ram + at, mine.ram + at, frame, &worst);
            for (unsigned i = 0; i < 2u && !wrong; ++i) {
                const uint32_t f = RIG_FIGHTER(i);
                want.count = got.count = 0;
                if (sh4_call(&rig.cpu, 0x0C0940C8u, &f, 1, 5000000u)) return 1;
                hair_draw(&mine, f, take, &got);
                wrong += compare_pieces(&want, &got, "strand", frame);
                drawn += want.count;
                want.count = got.count = 0;
                if (sh4_call(&rig.cpu, 0x0C0B1B7Cu, &f, 1, 1000000u)) return 1;
                accessories_draw(&mine, f, take, &got);
                wrong += compare_pieces(&want, &got, "accessory", frame);
                drawn += want.count;
            }
        }
        strands += drawn;
        printf("%s %u and %u: %u pieces drawn, %s\n", portrait ? "heads" : "costumes", costumes[0], costumes[1], drawn,
               wrong ? "DIFFERENT" : "same");
        failures += wrong != 0;
    }
    printf("%u pieces, farthest %g, %u pairs differ\n", strands, (double)worst, failures);
    return failures != 0;
}
