/* vf3_retail_motion with the game's own MOTHEAD.BIN and motion files.
 *
 * Always: the clips the port shows are started and run, and the phase ends of
 * the two basic strikes agree with the separate parser mt_head_strike.
 *
 * With snapshot files as arguments (captured states of the real machine): each
 * fighter's motion is replayed up to its frame and the words are compared.
 * The model has no hits or movement, so differences are reported, not failed. */

#include "retail_motion.h"
#include "snapshot_ram.h"

#include <stdlib.h>

static uint8_t *slurp(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    uint8_t *data;
    long length;

    if (!file) return NULL;
    fseek(file, 0, SEEK_END);
    length = ftell(file);
    fseek(file, 0, SEEK_SET);
    data = malloc((size_t)length);
    if (data && fread(data, 1, (size_t)length, file) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(file);
    *size = (size_t)length;
    return data;
}

static int failures;

static void check(int condition, unsigned motion, const char *what)
{
    if (condition) return;
    printf("FAIL motion %03x: %s\n", motion, what);
    ++failures;
}

int main(int argc, char **argv)
{
    static const uint16_t clips[] = {
        0x41a, 0x6f1, 0x921, 0x922, 0x93, 0x6c6, 0x6c7, 0x62f, 0x1b3, 0x52b,
        0x783, 0x56a, 0x87b, 0x0a3, 0x60f, 0x1a3,          /* Akira */
        0x5c8, 0x753, 0x6cc, 0x6cd, 0x611, 0x220, 0x7b5, 0x7c6, /* Wolf */
    };
    static const uint16_t strikes[] = { 0x62f, 0x1b3, 0x611, 0x220 };
    size_t mothead_size = 0, motions_size = 0;
    uint8_t *mothead = slurp("extract/gamedata/MOTHEAD.BIN", &mothead_size);
    uint8_t *table = slurp("extract/gamedata/MTAKIWOL.BIN", &motions_size);
    size_t cpu_size = 0;
    uint8_t *cpu_table = slurp("extract/gamedata/MTAKIPAI.BIN", &cpu_size);
    MtFile motions, cpu_motions;
    unsigned unported = 0;

    if (!mothead || !table || mt_parse(table, (uint32_t)motions_size, &motions) != 0 ||
        !cpu_table || mt_parse(cpu_table, (uint32_t)cpu_size, &cpu_motions) != 0) {
        puts("SKIP: extract/gamedata is not here");
        return 77;
    }

    for (unsigned i = 0; i < sizeof clips / sizeof clips[0]; ++i) {
        vf3_retail_motion r;
        vf3_retail_motion_init(&r, mothead, mothead_size, &motions, 0);
        check(vf3_retail_motion_start(&r, clips[i]), clips[i], "does not start");
        check(r.state.frame == 1, clips[i], "does not start at frame 1");
        for (unsigned tick = 0; tick < 400; ++tick)
            vf3_retail_motion_tick(&r, 0x41a);
        unported += r.unported != 0;
    }

    for (unsigned i = 0; i < sizeof strikes / sizeof strikes[0]; ++i) {
        vf3_retail_motion r;
        MtHeadStrike strike;
        unsigned first = 0, end = 0;
        vf3_retail_motion_init(&r, mothead, mothead_size, &motions, 0);
        vf3_retail_motion_start(&r, strikes[i]);
        check(mt_head_strike(mothead, mothead_size, strikes[i], &strike),
              strikes[i], "no strike record");
        for (unsigned tick = 0; tick < 200 && r.state.motion == strikes[i]; ++tick) {
            if (!first && r.state.phase == 2) first = r.state.frame;
            if (!end && r.state.phase == 3) end = r.state.frame;
            vf3_retail_motion_tick(&r, 0x41a);
        }
        check(first == strike.first, strikes[i], "active phase starts elsewhere");
        check(end == strike.end, strikes[i], "active phase ends elsewhere");
    }

    {
        /* Following the port: new clip, advance, hold, restart. */
        vf3_retail_motion r;
        vf3_retail_motion_init(&r, mothead, mothead_size, &motions, 0);
        vf3_retail_motion_follow(&r, 1, 0, 0x62f, 0x41a);
        check(r.state.motion == 0x62f && r.state.frame == 1, 0x62f, "follow does not start");
        vf3_retail_motion_follow(&r, 1, 1, 0x62f, 0x41a);
        check(r.state.frame == 2, 0x62f, "follow does not advance");
        vf3_retail_motion_follow(&r, 1, 1, 0x62f, 0x41a);
        check(r.state.frame == 2, 0x62f, "follow advances while the port holds");
        vf3_retail_motion_follow(&r, 1, 0, 0x62f, 0x41a);
        check(r.state.frame == 1, 0x62f, "follow does not restart");
        vf3_retail_motion_follow(&r, 1, 1, 0x1b3, 0x41a);
        check(r.state.motion == 0x1b3 && r.state.frame == 1, 0x1b3, "follow keeps the old clip");
    }

    ram = argc > 1 ? malloc(RAM_LEN) : NULL;
    unsigned states = 0, same[6] = {0};
    for (int a = 1; ram && a < argc; ++a) {
        uint32_t r15;
        if (!load_snapshot(argv[a], &r15)) continue;
        static const uint32_t actors[2] = { 0x0C1FEFE4u, 0x0C20138Cu };
        for (unsigned slot = 0; slot < 2; ++slot) {
            const uint32_t at = actors[slot];
            const unsigned id = get(at + 60, 2), frame = get(at + 62, 2);
            /* The captured CPU fighter is kind 6, whose motions are in
             * the Akira and Pai package. */
            const MtFile *package = get(at + 0x61, 1) == 6 ? &cpu_motions : &motions;
            MtMotionView view;
            vf3_retail_motion r;
            if (!id || !frame || mt_motion_view(package, id, &view) != 0) continue;
            vf3_retail_motion_init(&r, mothead, mothead_size, package, slot);
            if (!vf3_retail_motion_start(&r, (uint16_t)id)) continue;
            for (unsigned tick = 0; tick < 1000 && r.state.motion == id &&
                 r.state.frame < frame; ++tick)
                vf3_retail_motion_tick(&r, (uint16_t)get(actors[slot ^ 1] + 60, 2));
            if (r.state.motion != id || r.state.frame != frame) continue;
            ++states;
            if (r.state.flags72 != get(at + 72, 4) || r.state.phase != get(at + 99, 1))
                printf("  differs: %s slot %u motion %03x frame %u: phase %u (machine %u), "
                       "flags72 %08x (machine %08x)\n", argv[a], slot, id, frame,
                       r.state.phase, get(at + 99, 1), r.state.flags72, get(at + 72, 4));
            same[0] += r.state.length == get(at + 0x1A00, 2);
            same[1] += r.state.phase == get(at + 99, 1);
            same[2] += r.state.next_motion == get(at + 0x1A02, 2);
            same[3] += r.state.attack_class == get(at + 0x1A21, 1);
            same[4] += r.state.flags72 == get(at + 72, 4);
            same[5] += r.state.flags4c == get(at + 76, 4);
        }
    }
    if (argc > 1)
        printf("real machine: %u fighter states; same length %u, phase %u, next %u, "
               "attack class %u, flags72 %u, flags4c %u\n", states, same[0], same[1],
               same[2], same[3], same[4], same[5]);

    printf("%s: %u clips, %u with script commands still missing\n",
           failures ? "FAIL" : "PASS",
           (unsigned)(sizeof clips / sizeof clips[0]), unported);
    return failures != 0;
}
