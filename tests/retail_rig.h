/* A fight run by the game's own code inside the test interpreter, without
 * graphics, sound or the rest of the program.  It is the reference the
 * readable fight code is compared with.  Needs 1ST_READ.BIN, MOTHEAD.BIN and
 * the animation pack of the pair, from the user's disc files. */
#ifndef VF3_TEST_RETAIL_RIG_H
#define VF3_TEST_RETAIL_RIG_H

#include "sh4_runner.h"

#define RIG_FIGHTER(side) ((side) ? 0x0C20138Cu : 0x0C1FEFE4u)
#define RIG_MOTHEAD 0x0C300000u
#define RIG_PACK 0x0C400000u

enum {
    RIG_INPUT = 0x0C076BFA,
    RIG_CREATE = 0x0C0A95B4,
    RIG_FIGHTER_UPDATE = 0x0C0A99A6,
    RIG_CONTACT_FIRST = 0x0C073850,
    RIG_CONTACT = 0x0C0738EA,
    RIG_PAIR = 0x0C0AFEF4
};

typedef struct {
    sh4_runner cpu;
    uint8_t *ram;
    unsigned frame;
    size_t mothead_size, pack_size;
} retail_rig;

/* Returns 0 when everything loaded and both fighters were created.  The ring
 * is stage 8's, which has no walls. */
int rig_open(retail_rig *rig, const char *assets, const char *pack,
             unsigned first, unsigned second);
/* The same in two steps: the files once, then as many rounds as wanted. */
int rig_load(retail_rig *rig, const char *assets, const char *pack, unsigned stage);
int rig_round(retail_rig *rig, unsigned first, unsigned second);
/* One frame with these pads (+0x1B80); 0 when the original code came back. */
int rig_frame(retail_rig *rig, unsigned pad0, unsigned pad1);
void rig_close(retail_rig *rig);

uint32_t rig_word(retail_rig *rig, uint32_t address);
float rig_float(retail_rig *rig, uint32_t address);

#endif
