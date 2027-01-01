/* Compares readable fight code with the game's own, call by call.
 *
 * The original fight runs in the test rig.  At every call of a watched routine
 * the memory that changes during a fight is copied, the readable version runs
 * on the copy, the original runs on, and when it returns the two memories have
 * to be the same. */
#ifndef VF3_TEST_RETAIL_SHADOW_H
#define VF3_TEST_RETAIL_SHADOW_H

#include "retail_rig.h"

typedef struct shadow shadow;

/* ram is the copy; the arguments are the original's.  Returns what the routine
 * returns, compared only when the case says so. */
typedef uint32_t (*shadow_run)(shadow *s, uint8_t *ram, const sh4_runner *cpu);

typedef struct {
    const char *name;
    uint32_t address;
    shadow_run run;
    int result; /* 1: r0 counts, 2: fr0 counts */
} shadow_case;

struct shadow {
    retail_rig *rig;
    const shadow_case *cases;
    unsigned count;
    struct shadow_state *state; /* one per case */
};

int shadow_open(shadow *s, retail_rig *rig, const shadow_case *cases, unsigned count);
/* Prints one line per case; returns the number that differed or never ran. */
unsigned shadow_report(const shadow *s);
void shadow_close(shadow *s);

/* Plays rounds of random pads, the same ones for the same seed.  Returns 0
 * when the original code ran through. */
int shadow_play(retail_rig *rig, unsigned first, unsigned second, unsigned frames, unsigned seed);

#endif
