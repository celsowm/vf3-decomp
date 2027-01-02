/* Training: the choice of fighters, and a fight that counts and costs nothing.
 * training_test [folder of the disc's files] */
#include "fight.h"
#include "retail/retail_fight.h"
#include "retail/retail_opponent.h"
#include "training.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { printf("training_test: line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static vf3_training_result press(vf3_training_choice *c, uint32_t held, uint32_t pressed)
{
    while (c->wait) vf3_training_choose(c, 0, 0);
    return vf3_training_choose(c, held | pressed, pressed);
}

static int choice(void)
{
    const uint32_t down = VF3_NATIVE_MOVE_FWD, up = VF3_NATIVE_MOVE_BACK, left = VF3_NATIVE_MOVE_LEFT,
                   right = VF3_NATIVE_MOVE_RIGHT, yes = VF3_NATIVE_PUNCH, no = VF3_NATIVE_KICK;
    vf3_training_choice c;
    uint32_t seen = 0;
    vf3_training_open(&c);
    for (unsigned i = 0; i < 12; ++i) {
        press(&c, 0, 0);
        seen |= 1u << c.costume[0];
        press(&c, 0, right);
        if (i == 5) press(&c, 0, down);
    }
    CHECK(seen == 0x1FFFu - (1u << VF3_TRAIN_DURAL));
    vf3_training_open(&c);
    press(&c, 0, left);
    CHECK(c.costume[0] == 3 && press(&c, 0, yes) == VF3_TRAIN_GO_ON && c.page == VF3_TRAIN_COM);
    press(&c, 0, yes); /* the same fighter: the other suit */
    CHECK(c.costume[1] == 16 && c.page == VF3_TRAIN_STAGE);
    press(&c, 0, right); /* the cursor stays where it was: the seventh stage */
    CHECK(c.stage == 2);
    press(&c, 0, down);
    CHECK(c.stage == 13);
    press(&c, 0, no);
    press(&c, 0, down);
    press(&c, 0, up);
    press(&c, 0, right);
    press(&c, 0, left);
    press(&c, 0, VF3_NATIVE_START);
    CHECK(c.costume[1] == VF3_TRAIN_DURAL + VF3_TRAIN_ALTERNATE);
    press(&c, 0, 0);
    CHECK(c.costume[1] == VF3_TRAIN_DURAL);
    press(&c, 0, yes);
    press(&c, 0, yes);
    CHECK(press(&c, 0, 0) == VF3_TRAIN_START);
    vf3_training_open(&c);
    CHECK(press(&c, 0, no) == VF3_TRAIN_LEAVE);

    vf3_training t;
    vf3_training_begin(&t);
    CHECK(vf3_training_lines(&t) == 4 && !vf3_training_change(&t, right) && !t.commands);
    vf3_training_change(&t, down);
    CHECK(vf3_training_change(&t, left) && t.level == VF3_TRAIN_LEVEL_AUTO && vf3_training_lines(&t) == 2);
    return 0;
}

static vf3_retail_file read_file(const char *folder, const char *name)
{
    char path[1024];
    vf3_retail_file file = {0};
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *in = fopen(path, "rb");
    if (!in) return file;
    fseek(in, 0, SEEK_END);
    file.size = (size_t)ftell(in);
    rewind(in);
    void *data = malloc(file.size);
    if (!data || fread(data, 1, file.size, in) != file.size) file.size = 0;
    fclose(in);
    file.data = data;
    return file;
}

/* Thirty seconds against each drill, with a player who walks up and then only stands. */
static int drills(const char *folder)
{
    const vf3_retail_files files = {
        read_file(folder, "1ST_READ.BIN"), read_file(folder, "MOTHEAD.BIN"),
        read_file(folder, "MTAKIWOL.BIN"), read_file(folder, "ST0E.CLI"), 14
    };
    vf3_retail_fight *fight = vf3_retail_fight_create();
    if (!vf3_retail_fight_load(fight, &files)) {
        printf("training_test: cannot read the fight from %s\n", folder);
        return 1;
    }
    vf3_retail_fight_training(fight, true);
    for (unsigned level = 0; level < VF3_TRAIN_LEVELS; level += 5)
        for (unsigned attack = 0; attack < (level ? 1u : VF3_TRAIN_ATTACKS); ++attack) {
            const uint8_t kinds[] = {0, 7};
            vf3_retail_opponent cpu;
            unsigned used = 0, hits = 0, best = 0, last = 0, busy = 0;
            vf3_retail_opponent_drill(fight, &(vf3_retail_drill){(uint8_t)level, (uint8_t)attack, 4, true});
            vf3_retail_fight_round(fight, kinds, kinds, 64000);
            vf3_retail_opponent_start(&cpu, fight, 1, 1, 1);
            for (unsigned i = 0; i < 1800; ++i) {
                vf3_retail_view view;
                uint16_t damage;
                const uint8_t pads[] = {i < 40u ? VF3_PAD_RIGHT : 0u, vf3_retail_opponent_pad(&cpu, fight)};
                used |= pads[1];
                busy += pads[1] != 0;
                vf3_retail_fight_step(fight, pads);
                memcpy(&damage, vf3_retail_fight_memory(fight)->ram
                       + (vf3_retail_fighter(1) - VF3_RAM_BASE) + 0x224A, sizeof damage);
                hits += damage > last;
                if (damage > best) best = damage;
                last = damage;
                vf3_retail_fight_view(fight, 0, &view);
                if (view.out) { /* only the ring ends it */
                    vf3_retail_fight_round(fight, kinds, kinds, 64000);
                    last = 0;
                    continue;
                }
                CHECK(view.health == VF3_RETAIL_HEALTH && !view.down);
            }
            printf("level %2u attack %2u: pad %02x in %4u fields, %3u hits, best %u\n", level, attack, used,
                   busy, hits, best);
        }
    vf3_retail_fight_destroy(fight);
    return 0;
}

int main(int argc, char **argv)
{
    if (choice() || (argc > 1 && drills(argv[1]))) return 1;
    puts("training_test: pass");
    return 0;
}
