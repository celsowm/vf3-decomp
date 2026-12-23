/* Root travel of a strike clip against the fighter positions captured in
 * retail (motion 0x2cd, frames 10..24, actor 1 of the Normal Mode fight in
 * docs/re/cpu_ai_recon.md).  Usage: vf3attacktravel MTAKIPAI.BIN */
#include "motion_pose.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

int main(int argc, char **argv)
{
    static const float retail[][2] = {
        {0.101f, 2.016f}, {0.079f, 1.944f}, {0.060f, 1.882f}, {0.047f, 1.825f},
        {0.029f, 1.751f}, {0.008f, 1.660f}, {-0.018f, 1.552f}, {-0.048f, 1.431f},
        {-0.081f, 1.300f}, {-0.115f, 1.162f}, {-0.151f, 1.019f}, {-0.188f, 0.874f},
        {-0.226f, 0.731f}, {-0.263f, 0.592f}, {-0.300f, 0.459f}
    };
    const char *path = argc > 1 ? argv[1] : "extract/gamedata/MTAKIPAI.BIN";
    FILE *file = fopen(path, "rb");
    if (!file) {
        fprintf(stderr, "attack_travel: cannot open %s\n", path);
        return 2;
    }
    fseek(file, 0, SEEK_END);
    const size_t size = (size_t)ftell(file);
    rewind(file);
    void *data = malloc(size);
    MtFile motions;
    vf3_native_move_motion motion;
    if (!data || fread(data, 1, size, file) != size ||
        mt_parse(data, (uint32_t)size, &motions) != 0 ||
        vf3_native_motion_load(&motions, 0x2cd, 0, &motion.view, &motion.stream) != 0) {
        fprintf(stderr, "attack_travel: cannot read motion 0x2cd\n");
        return 2;
    }
    fclose(file);
    motion.stream.cycle = motion.view.initial_cycle;
    motion.impact_frame = 0;

    static vf3_native_motion_bank bank;
    vf3_native_fighter fighter = {.action = VF3_NATIVE_ACTION_KICK, .active_preview_motion = &motion};
    const unsigned count = sizeof retail / sizeof retail[0];
    float travel = 0.0f, worst = 0.0f, captured = 0.0f;
    for (unsigned i = 1; i < count; ++i) {
        fighter.action_frame = (int)(9u + i); /* clip frame 10 + i */
        travel += vf3_native_motion_attack_travel(&bank, &fighter);
        captured = hypotf(retail[i][0] - retail[0][0], retail[i][1] - retail[0][1]);
        worst = fmaxf(worst, fabsf(travel - captured));
    }
    const float end = fabsf(travel - captured);
    fighter.action = VF3_NATIVE_ACTION_THROW;
    const float other = vf3_native_motion_attack_travel(&bank, &fighter);
    fighter.action = VF3_NATIVE_ACTION_KICK;
    fighter.action_frame = 0;
    const float first = vf3_native_motion_attack_travel(&bank, &fighter);
    free(data);
    printf("attack_travel: clip %.3f, retail %.3f, worst frame %.3f\n", travel, captured, worst);
    if (end > 0.02f || worst > 0.06f || other != 0.0f || first != 0.0f) {
        puts("attack_travel: FAIL");
        return 1;
    }
    puts("attack_travel: PASS");
    return 0;
}
