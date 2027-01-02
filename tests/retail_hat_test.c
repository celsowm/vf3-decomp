/* The readable hat against the game's own 1ST_READ.BIN: knocked off at once,
 * it has to fly, bounce, lie and be pushed alike in every frame.
 *   retail_hat_test ASSETS [FRAMES] */
#include "retail/fighter_core.h"
#include "retail/fighter_hat.h"
#include "retail_rig.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HATS = 0x0C2F0000, HATS_SIZE = 0xC8, THINGS = 0x0C29BBC8, F_HAT = 0x2070, COSTUMES = 26 };

typedef struct { uint32_t model; float matrix[16]; } drawn;
typedef struct { unsigned count; drawn piece[4]; } drawing;

static void take(void *user, uint32_t model, const float matrix[16])
{
    drawing *d = user;
    if (d->count == 4u) return;
    d->piece[d->count].model = model;
    memcpy(d->piece[d->count++].matrix, matrix, 64);
}

static int take_original(sh4_runner *cpu, void *user)
{
    take(user, cpu->r[4] & 0xFFFFu, (const float *)cpu->fr[1]);
    return 1;
}

static int plain_view(sh4_runner *cpu, void *user)
{
    (void)user;
    float *m = (float *)cpu->fr[1];
    for (unsigned i = 0; i < 16u; ++i) m[i] = i % 5u == 0;
    return 1;
}

static unsigned compare_hats(const uint8_t *want, const uint8_t *got, unsigned frame, float *worst)
{
    unsigned wrong = 0;
    for (uint32_t at = 0x10; at < HATS_SIZE; at += 4u) {
        const uint32_t in = (at - 0x28u) % 0x50u;
        float a, b;
        if (!memcmp(want + at, got + at, 4)) continue;
        memcpy(&a, want + at, 4);
        memcpy(&b, got + at, 4);
        const int angles = at >= 0x28u && in >= 0x24u && in < 0x38u;
        if (!angles) {
            const float off = fabsf(a - b);
            if (!(off <= *worst)) *worst = off;
            if (off < 0.0005f) continue;
        }
        if (wrong++ < 4u) printf("  frame %u at %02x: %08x %08x, %f %f\n", frame, at,
                                 *(const uint32_t *)(want + at), *(const uint32_t *)(got + at), a, b);
    }
    return wrong;
}

int main(int argc, char **argv)
{
    static retail_rig rig;
    static const uint8_t kinds[COSTUMES] = { 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12,
                                             0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12 };
    static drawing want;
    const unsigned frames = argc > 2 ? (unsigned)atoi(argv[2]) : 400u;
    unsigned failures = 0, flown = 0;
    float worst = 0;
    if (argc < 2) return 2;
    vf3_retail mine = { .ram = calloc(1, VF3_RAM_SIZE) };
    if (!mine.ram || rig_load(&rig, argv[1], "MTAKIJAC.BIN", 1)) return 1;
    sh4_add_hook(&rig.cpu, 0x0C0A7662u, take_original, &want);
    sh4_add_hook(&rig.cpu, 0x0C0A756Cu, take_original, &want);
    sh4_add_hook(&rig.cpu, 0x0C03CCB0u, plain_view, NULL);
    for (unsigned costume = 0; costume < COSTUMES; ++costume) {
        const uint32_t hats = HATS, at = HATS & (VF3_RAM_SIZE - 1u);
        unsigned wrong = 0, lay = 0;
        if (!sh4_read(&rig.cpu, 0x0C0F36F8u + costume, 1)) continue;
        if (rig_round(&rig, 0, 1)) return 1;
        const uint32_t things = rig_word(&rig, THINGS);
        sh4_write(&rig.cpu, things + 0x6Cu, hats, 4);
        sh4_write(&rig.cpu, things + 0x14u, 0, 4);
        memset(rig.ram + at, 0, HATS_SIZE);
        memcpy(mine.ram, rig.ram, VF3_RAM_SIZE);
        if (sh4_call(&rig.cpu, 0x0C08640Cu, &hats, 1, 100000u)) return 1;
        hats_begin(&mine);
        wrong += compare_hats(rig.ram + at, mine.ram + at, 0, &worst);
        for (unsigned frame = 1; frame <= frames && !wrong; ++frame) {
            /* Both walk over it and hit each other. */
            if (rig_frame(&rig, frame % 40u < 12u ? 0x41u : 2u, frame % 90u < 10u ? 0x82u : 1u)) return 1;
            for (unsigned i = 0; i < 2u; ++i) {
                const uint32_t f = RIG_FIGHTER(i);
                sh4_write(&rig.cpu, f + F_COSTUME, costume, 1);
                sh4_write(&rig.cpu, f + F_CHARACTER, kinds[costume], 1);
                if (frame == 5u + 20u * i) {
                    for (uint32_t k = 0; k < 3u; ++k) {
                        static const float blows[3] = { 0.05f, 0.09f, -0.03f };
                        uint32_t bits;
                        const float blow = blows[k] * (i ? -1.0f : 1.0f) * (k == 1u && i ? -1.0f : 1.0f);
                        memcpy(&bits, &blow, 4);
                        sh4_write(&rig.cpu, f + 0x1000u + 4u * k, bits, 4);
                    }
                    sh4_write(&rig.cpu, f + F_HAT, 1, 4);
                } else if (frame < 5u + 20u * i) sh4_write(&rig.cpu, f + F_HAT, 0, 4);
            }
            memcpy(mine.ram, rig.ram, VF3_RAM_SIZE);
            if (sh4_call(&rig.cpu, 0x0C08648Cu, &hats, 1, 1000000u)) {
                printf("%s at %08x\n", rig.cpu.error, rig.cpu.error_pc);
                return 1;
            }
            const fight_float last = fight_float_begin();
            hats_step(&mine);
            wrong += compare_hats(rig.ram + at, mine.ram + at, frame, &worst);
            for (unsigned i = 0; i < 2u && !wrong; ++i) {
                const uint32_t f = RIG_FIGHTER(i);
                drawing got = {0};
                want.count = 0;
                if (sh4_read(&rig.cpu, f + F_HAT, 4) != u32(&mine, f + F_HAT)) ++wrong;
                lay += (u32(&mine, f + F_HAT) & 4u) != 0;
                if (sh4_call(&rig.cpu, 0x0C0869BCu, &f, 1, 100000u)) {
                    printf("%s at %08x\n", rig.cpu.error, rig.cpu.error_pc);
                    return 1;
                }
                hat_draw(&mine, f, take, &got);
                hat_shadow_draw(&mine, f, take, &got);
                int bad = got.count != want.count;
                for (unsigned p = 0; p < got.count && p < want.count; ++p) {
                    bad |= got.piece[p].model != want.piece[p].model;
                    for (unsigned j = 0; j < 15u; ++j)
                        if (j % 4u != 3u && !(fabsf(got.piece[p].matrix[j] - want.piece[p].matrix[j]) < 0.0005f)) bad |= 2;
                }
                flown += got.count;
                if (bad && !wrong++) {
                    printf("  frame %u side %u: %u and %u pieces, models %x %x\n", frame, i, want.count, got.count,
                           want.piece[0].model, got.piece[0].model);
                    for (unsigned p = 0; p < 2u; ++p)
                        for (unsigned j = 0; j < 16u; ++j)
                            printf("   %f %f\n", want.piece[p].matrix[j], got.piece[p].matrix[j]);
                }
            }
            fight_float_end(last);
        }
        printf("costume %u: on the floor in %u frames, %s\n", costume, lay, wrong ? "DIFFERENT" : "same");
        failures += wrong != 0 || !lay;
    }
    printf("%u pieces, farthest %g, %u costumes differ\n", flown, (double)worst, failures);
    return failures != 0;
}
