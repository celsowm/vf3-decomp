/* Real rounds on the readable fight, and the same pads on the original.
 * retail_moves_test and tools/vf3combos.c work on this. */
#ifndef VF3_TEST_RETAIL_BENCH_H
#define VF3_TEST_RETAIL_BENCH_H

#include "retail/retail_fight.h"
#include "retail_rig.h"

enum { BENCH_FIGHTERS = 13, BENCH_LENGTH = 560, BENCH_MOTION = 0x3C };

extern const char *const bench_codes[BENCH_FIGHTERS]; /* in the pack names */

typedef struct {
    uint8_t pads[2][BENCH_LENGTH];
    unsigned count;  /* frames written */
    unsigned at;     /* the frame the motion started, from 1; 0 for never */
    float shift;     /* both start this much further along the ring */
    uint8_t drinks;  /* Shun Di had already */
} recording;

typedef struct {
    vf3_retail_files files;
    vf3_retail_fight *fight;
    uint8_t *loaded;      /* our memory before the round */
    uint8_t *rig_loaded;  /* and the original's */
    retail_rig rig;
    uint8_t kinds[2];
    uint32_t seed;
    char pack_name[16];
} bench;

/* The program and the motion headers; false when they are not there. */
bool bench_open(bench *b, const char *assets);
/* A pair on a stage, and the original too when asked for. */
bool bench_open_pair(bench *b, const char *assets, unsigned fighter, unsigned opponent,
                     unsigned stage, bool original);
void bench_close_pair(bench *b, bool original);
/* A new round of the pair, as the recording wants it. */
void bench_restart(bench *b, const recording *r);
/* Plays the recording on both programs up to the frame `end`: 0 when both
 * fighters are the same after every frame, 1 when not (and prints where), -1
 * when the original stopped. */
int bench_check(bench *b, const recording *r, unsigned end, const char *name, unsigned motion);

uint32_t bench_word(const uint8_t *ram, uint32_t address);
/* The pad for VF3_WAY_... directions; mirrored for the fighter on the right. */
uint8_t bench_lever(uint8_t way, bool mirrored);

#endif
