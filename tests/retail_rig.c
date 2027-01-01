#include "retail_rig.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    TASK_BLOCKS = 0x0C250000, /* free memory for the tasks around the fighters */
    GROUND = 0x0CBCE800, /* STxx.CLI: the ring's outline grid and heights */
    OUTLINES = 0x0C119B78, /* halves: how far before this each stage's walls are */
    STAGE_RECORDS = 0x0C110B88, /* 0x40 bytes each, the flags first */
    PHASE_FIGHT = 0x00400000,
    MODE_NORMAL = 0x01000000
};

static int skip(sh4_runner *cpu, void *user)
{
    (void)cpu;
    (void)user;
    return 1;
}

static int load(retail_rig *rig, const char *folder, const char *name, uint32_t address,
                size_t *size)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *file = fopen(path, "rb");
    if (!file) {
        fprintf(stderr, "missing %s\n", path);
        return 1;
    }
    *size = fread(rig->ram + (address - SH4_RAM_BASE), 1,
                  SH4_RAM_SIZE - (address - SH4_RAM_BASE), file);
    fclose(file);
    return *size == 0;
}

uint32_t rig_word(retail_rig *rig, uint32_t address) { return sh4_read(&rig->cpu, address, 4); }

float rig_float(retail_rig *rig, uint32_t address)
{
    const uint32_t bits = rig_word(rig, address);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static int call(retail_rig *rig, uint32_t address, uint32_t a, uint32_t b, uint32_t c)
{
    const uint32_t args[3] = { a, b, c };
    if (sh4_call(&rig->cpu, address, args, 3, 50000000u) == 0) return 0;
    fprintf(stderr, "frame %u, routine %08x: %s at pc %08x, address %08x, pr %08x\n",
            rig->frame, address, rig->cpu.error ? rig->cpu.error : "?", rig->cpu.error_pc,
            rig->cpu.error_address, rig->cpu.pr);
    return 1;
}

/* 0x0C068E0E: height of the ground under a point; the map's z is mirrored */
static uint32_t ground_height(retail_rig *rig, uint32_t x, uint32_t z)
{
    rig->cpu.fr[0][4] = x;
    rig->cpu.fr[0][5] = z ^ 0x80000000u;
    return call(rig, 0x0C068E0Eu, 0, 0, 0) ? 0 : rig->cpu.fr[0][0];
}

/* 0x0C0C7E1C without the loading it starts, as 0x0C096F2E calls it. */
static void place(retail_rig *rig, unsigned side, unsigned character)
{
    static const uint32_t from[2] = { 0xBF800000u, 0x3F800000u };
    static const uint32_t angle[2] = { 0xC000u, 0x4000u };
    enum { POINT = TASK_BLOCKS - 0x1800 }; /* free */
    sh4_runner *cpu = &rig->cpu;
    const uint32_t f = RIG_FIGHTER(side);

    memset(rig->ram + (f - SH4_RAM_BASE), 0, 0x23A8);
    sh4_write(cpu, f, 1, 4);
    sh4_write(cpu, f + 4, side, 1);
    /* 0x0C09553C turns the point by the stage's angle. */
    const uint32_t yaw = sh4_read(cpu, rig_word(rig, 0x0C29C160u) + 50u, 2);
    sh4_write(cpu, POINT, from[side], 4);
    sh4_write(cpu, POINT + 4, 0, 4);
    call(rig, 0x0C09553Cu, yaw, POINT, POINT + 4);
    const uint32_t x = rig_word(rig, POINT), z = rig_word(rig, POINT + 4);
    sh4_write(cpu, POINT, 0, 4);
    sh4_write(cpu, POINT + 4, 0, 4);
    sh4_write(cpu, f + 0x10, x, 4);
    sh4_write(cpu, f + 0x18, z, 4);
    sh4_write(cpu, f + 0x430, x, 4);
    sh4_write(cpu, f + 0x438, z, 4);
    const uint32_t height = ground_height(rig, x, z);
    sh4_write(cpu, f + 0x14, height, 4);
    sh4_write(cpu, f + 0x434, height, 4);
    sh4_write(cpu, f + 0x1E, angle[side] + yaw, 2);
    sh4_write(cpu, f + 0x60, character, 1);
    sh4_write(cpu, f + 0x61, character, 1);
    sh4_write(cpu, f + 0x1BB8, 0x80000000u >> character, 4);
    sh4_write(cpu, f + 0xFFA, 200, 2); /* full health */
    sh4_write(cpu, f + 0x46, 200, 2);
    sh4_write(cpu, f + 0x23A6, character, 1);
    sh4_write(cpu, f + 0x1890, 4, 4); /* stands inside the ring */
    sh4_write(cpu, f + 0x1B88, 0x10000000u, 4); /* forget the input history */
}

/* 0x0C09F1AC tests a word of its stack that it has not always written.  Here
 * it is never the zero that means a quick start. */
static void settle_blend(sh4_runner *cpu, void *user)
{
    (void)user;
    sh4_write(cpu, cpu->r[15] - 32u, 1, 4);
}

int rig_open(retail_rig *rig, const char *assets, const char *pack,
             unsigned first, unsigned second)
{
    return rig_load(rig, assets, pack, 8) || rig_round(rig, first, second);
}

int rig_round(retail_rig *rig, unsigned first, unsigned second)
{
    sh4_write(&rig->cpu, 0x0C29BCC4u + 20, 960, 4); /* the round clock: the shortest option */
    place(rig, 0, first);
    place(rig, 1, second);
    for (unsigned side = 0; side < 2; ++side)
        if (call(rig, RIG_CREATE, RIG_FIGHTER(side), 0, 0)) return 1;
    return call(rig, RIG_CONTACT_FIRST, rig_word(rig, 0x0C29BBA0u), 0, 0);
}

int rig_load(retail_rig *rig, const char *assets, const char *pack, unsigned stage)
{
    /* each task block, by its pointer in the table at 0x0C29BB84 */
    static const uint32_t blocks[] = {
        0x0C29BB9Cu, 0x0C29BBA0u, 0x0C29BBA4u, 0x0C29BBA8u, 0x0C29BBACu, 0x0C29BBB0u,
        0x0C29BBB4u, 0x0C29BBB8u, 0x0C29BBBCu, 0x0C29BBC0u, 0x0C29BBC4u, 0x0C29BBC8u,
        0x0C29BBCCu, 0x0C29BBD0u, 0x0C29BBD4u, 0x0C29BBD8u, 0x0C29BBE0u, 0x0C29BBE4u,
        0x0C29BBE8u, 0x0C29BBECu, 0x0C29BBF0u, 0x0C29BBF4u, 0x0C29BBF8u, 0x0C29BBFCu
    };
    char path[1024];
    size_t ground = 0;
    memset(rig, 0, sizeof *rig);
    rig->ram = calloc(1, SH4_RAM_SIZE);
    if (!rig->ram) return 1;
    sh4_runner *cpu = &rig->cpu;
    sh4_init(cpu, rig->ram);
    snprintf(path, sizeof path, "%s/1ST_READ.BIN", assets);
    if (!sh4_load_image(cpu, path)) return 1;
    if (load(rig, assets, "MOTHEAD.BIN", RIG_MOTHEAD, &rig->mothead_size)) return 1;
    if (load(rig, assets, pack, RIG_PACK, &rig->pack_size)) return 1;

    snprintf(path, sizeof path, "ST%02X.CLI", stage);
    if (load(rig, assets, path, GROUND, &ground)) return 1;
    sh4_write(cpu, 0x0C29BEB4u, GROUND + rig_word(rig, GROUND), 4);
    sh4_write(cpu, 0x0C1B9610u, GROUND + rig_word(rig, GROUND + 4), 4);

    sh4_add_watch(cpu, 0x0C09F1ACu, settle_blend, NULL, NULL);
    sh4_add_hook(cpu, 0x0C0C5D86u, skip, NULL); /* plays a sound */

    for (unsigned i = 0; i < sizeof blocks / sizeof *blocks; ++i)
        sh4_write(cpu, blocks[i], TASK_BLOCKS + i * 0x8000u, 4);
    /* the library's matrix stack: depth, limit, base, top */
    sh4_write(cpu, 0x0C19D2E4u, 0, 2);
    sh4_write(cpu, 0x0C19D2E6u, 32, 2);
    sh4_write(cpu, 0x0C19D2E8u, TASK_BLOCKS - 0x1000u, 4);
    sh4_write(cpu, 0x0C19D2ECu, TASK_BLOCKS - 0x1000u, 4);
    for (unsigned i = 0; i < 4; ++i) cpu->fr[1][5 * i] = 0x3F800000u;
    sh4_write(cpu, 0x0C29BB94u, RIG_FIGHTER(0), 4);
    sh4_write(cpu, 0x0C29BB98u, RIG_FIGHTER(1), 4);
    sh4_write(cpu, 0x0C29B9F4u, RIG_MOTHEAD, 4);
    sh4_write(cpu, 0x0C29B9F8u, RIG_PACK, 4);
    sh4_write(cpu, 0x0C29BA30u, 1, 4);          /* everything is loaded */
    sh4_write(cpu, 0x0C29B864u, MODE_NORMAL, 4);
    sh4_write(cpu, 0x0C29B868u, PHASE_FIGHT, 4);
    sh4_write(cpu, 0x0C29BCC4u, 0x3B32674Fu, 4); /* gravity per frame */
    sh4_write(cpu, 0x0C29BD74u, 1, 4);

    sh4_write(cpu, 0x0C29B880u, stage, 1);
    sh4_write(cpu, rig_word(rig, 0x0C29BBA4u) + 0x3C4,
              OUTLINES - sh4_read(cpu, OUTLINES + 2 * stage, 2), 4);
    sh4_write(cpu, 0x0C29C160u, STAGE_RECORDS + 0x40 * stage, 4);
    sh4_write(cpu, 0x0C29BD5Cu, rig_word(rig, STAGE_RECORDS + 0x40 * stage), 4);
    return 0;
}

int rig_frame(retail_rig *rig, unsigned pad0, unsigned pad1)
{
    const uint32_t f0 = RIG_FIGHTER(0), f1 = RIG_FIGHTER(1);
    const uint32_t input = rig_word(rig, 0x0C29BB9Cu);
    ++rig->frame;
    sh4_write(&rig->cpu, 0x0C29B881u, 0, 1); /* the sounds of this frame */
    sh4_write(&rig->cpu, f0 + 0x1B80, pad0, 1);
    sh4_write(&rig->cpu, f1 + 0x1B80, pad1, 1);
    if (call(rig, RIG_INPUT, input, f0, f1)) return 1;
    if (call(rig, RIG_INPUT, input, f1, f0)) return 1;
    if (call(rig, RIG_FIGHTER_UPDATE, f0, 0, 0)) return 1;
    if (call(rig, RIG_FIGHTER_UPDATE, f1, 0, 0)) return 1;
    if (call(rig, RIG_CONTACT, rig_word(rig, 0x0C29BBA0u), 0, 0)) return 1;
    if (call(rig, RIG_PAIR, rig_word(rig, 0x0C29BBA8u), 0, 0)) return 1;
    sh4_write(&rig->cpu, 0x0C29BCC4u + 20, rig_word(rig, 0x0C29BCC4u + 20) - 1, 4);
    return 0;
}

void rig_close(retail_rig *rig)
{
    free(rig->ram);
    rig->ram = NULL;
}
