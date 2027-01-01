/* Whole fights: the readable code alone against the original program alone,
 * with the same pads, compared after every frame.
 *   retail_whole_fight_test ASSETS [PACK FIRST SECOND [ROUNDS [SEED]]] */
#include "retail/retail_fight.h"
#include "retail_shadow.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FRAMES = 900, ROUND = 960, /* the shortest round of the options */
       FIGHTER_BYTES = 0x23A8, HANDS = 0x20C8, HANDS_END = 0x2230 };

static uint32_t word(const uint8_t *ram, uint32_t address)
{
    uint32_t value;
    memcpy(&value, ram + (address & 0x00FFFFFFu), sizeof value);
    return value;
}

static int same(uint32_t a, uint32_t b)
{
    const int numbers = (a & 0x7FFFFFFFu) <= 0x7F800000u || (b & 0x7FFFFFFFu) <= 0x7F800000u;
    return a == b || !numbers || b - (SH4_STACK_TOP - 0x1000u) < 0x1000u;
}

/* The fingers are left out, as the rig has none of the drawing code that moves
 * them, and so is the address of the task's routine. */
static unsigned compare(const uint8_t *ours, const retail_rig *rig)
{
    unsigned wrong = 0;
    for (unsigned side = 0; side < 2u; ++side)
        for (uint32_t at = 0; at < FIGHTER_BYTES; at += 4u) {
            if ((at >= HANDS && at < HANDS_END) || at == 12u) continue;
            const uint32_t f = RIG_FIGHTER(side) + at;
            if (same(word(ours, f), word(rig->ram, f))) continue;
            if (wrong++ < 8u)
                printf("    frame %u, fighter %u +%x is %08x, should be %08x\n", rig->frame, side,
                       at, word(ours, f), word(rig->ram, f));
        }
    return wrong;
}

static int read_file(const char *folder, const char *name, vf3_retail_file *out)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *file = fopen(path, "rb");
    if (!file) return 1;
    fseek(file, 0, SEEK_END);
    const long size = ftell(file);
    rewind(file);
    void *data = malloc((size_t)size);
    *out = (vf3_retail_file){ data, (size_t)size };
    const int bad = !data || fread(data, 1, (size_t)size, file) != (size_t)size;
    fclose(file);
    return bad;
}

int main(int argc, char **argv)
{
    static const uint8_t way[] = { 0, 0, 0x40, 0x80, 0x10, 0x20, 0x50, 0x90, 0x60, 0xA0, 0x40, 0x80 };
    static const uint8_t button[] = { 0, 0, 0, 1, 2, 4, 3, 5, 6, 7, 1, 2, 1, 2, 8, 9 };
    const char *assets = argc > 1 ? argv[1] : "extract/gamedata";
    const char *pack = argc > 4 ? argv[2] : "MTAKIWOL.BIN";
    const uint8_t kinds[2] = { (uint8_t)(argc > 4 ? atoi(argv[3]) : 0), (uint8_t)(argc > 4 ? atoi(argv[4]) : 7) };
    const unsigned rounds = argc > 5 ? (unsigned)atoi(argv[5]) : 4u;
    uint32_t seed = argc > 6 ? (uint32_t)atoi(argv[6]) : 1u;
    static retail_rig rig;
    vf3_retail_files files = { .stage = 8 };
    vf3_retail_fight *fight = vf3_retail_fight_create();
    unsigned bad = 0, moves = 0;
    if (!fight || read_file(assets, "1ST_READ.BIN", &files.program)
        || read_file(assets, "MOTHEAD.BIN", &files.mothead) || read_file(assets, pack, &files.pack)
        || read_file(assets, "ST08.CLI", &files.ground)) {
        fprintf(stderr, "cannot read the disc files in %s\n", assets);
        return 1;
    }
    for (unsigned round = 0; round < rounds && !bad; ++round) {
        uint8_t pads[2] = { 0, 0 };
        unsigned left[2] = { 0, 0 }, health[2] = { 200, 200 }, last[2] = { 0, 0 };
        if (rig_open(&rig, assets, pack, kinds[0], kinds[1]) || !vf3_retail_fight_load(fight, &files)) return 1;
        vf3_retail_fight_round(fight, kinds, kinds, ROUND);
        const uint8_t *ours = vf3_retail_fight_memory(fight)->ram;
        bad += compare(ours, &rig);
        for (unsigned i = 0; i < FRAMES && !bad; ++i) {
            for (unsigned side = 0; side < 2u; ++side) {
                if (left[side]--) continue;
                pads[side] = way[shadow_random(&seed, sizeof way)];
                pads[side] |= button[shadow_random(&seed, sizeof button)];
                left[side] = shadow_random(&seed, 8);
            }
            if (rig_frame(&rig, pads[0], pads[1])) return 1;
            vf3_retail_fight_step(fight, pads);
            bad += compare(ours, &rig);
            for (unsigned side = 0; side < 2u; ++side) {
                vf3_retail_view view;
                vf3_retail_fight_view(fight, side, &view);
                moves += view.motion != last[side];
                last[side] = view.motion;
                health[side] = (unsigned)view.health;
            }
        }
        printf("%s round %u: %u frames, health %u and %u\n", pack, round + 1u, rig.frame, health[0], health[1]);
        rig_close(&rig);
    }
    printf("%u motions, %s\n", moves, bad ? "DIFFERENT" : "the same in every frame");
    vf3_retail_fight_destroy(fight);
    free((void *)files.program.data);
    free((void *)files.mothead.data);
    free((void *)files.pack.data);
    free((void *)files.ground.data);
    return bad != 0;
}
