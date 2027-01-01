#include "retail_bench.h"

#include "retail/move_list.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { RECORD = 0x23A8, HANDS = 0x20C8, HANDS_END = 0x2230, WORKING = 0x300000, ROUND = 960 };

const char *const bench_codes[BENCH_FIGHTERS] = {
    "AKI", "JAC", "SAR", "KAG", "LAU", "JEF", "PAI", "WOL", "SUI", "DUR", "TOU", "AIK", "RIK"
};

uint32_t bench_word(const uint8_t *ram, uint32_t address)
{
    uint32_t value;
    memcpy(&value, ram + (address & 0x00FFFFFFu), sizeof value);
    return value;
}

static bool read_file(const char *folder, const char *name, vf3_retail_file *out)
{
    char path[1024];
    snprintf(path, sizeof path, "%s/%s", folder, name);
    FILE *file = fopen(path, "rb");
    if (!file) return false;
    fseek(file, 0, SEEK_END);
    const long size = ftell(file);
    rewind(file);
    void *data = malloc((size_t)size);
    *out = (vf3_retail_file){ data, (size_t)size };
    const bool good = data && fread(data, 1, (size_t)size, file) == (size_t)size;
    fclose(file);
    return good;
}

/* Changes the round before its first frame; the ring is flat there. */
static void prepare(uint8_t *ram, float by, uint8_t drinks)
{
    enum { DRINKS = 0x201C };
    ram[(vf3_retail_fighter(0) + DRINKS) & 0x00FFFFFFu] = drinks;
    static const uint32_t places[] = { 0x10, 0x430 };
    for (unsigned side = 0; side < 2u; ++side)
        for (unsigned i = 0; i < 2u; ++i) {
            uint8_t *place = ram + ((vf3_retail_fighter(side) + places[i]) & 0x00FFFFFFu);
            float x;
            memcpy(&x, place, sizeof x);
            x += by;
            memcpy(place, &x, sizeof x);
        }
}

void bench_restart(bench *b, const recording *r)
{
    vf3_retail_fight_load(b->fight, &b->files);
    memcpy(vf3_retail_fight_memory(b->fight)->ram, b->loaded, WORKING);
    vf3_retail_fight_round(b->fight, b->kinds, b->kinds, ROUND);
    prepare(vf3_retail_fight_memory(b->fight)->ram, r->shift, r->drinks);
}

uint8_t bench_lever(uint8_t way, bool mirrored)
{
    uint8_t pad = (uint8_t)((way & VF3_WAY_DOWN ? VF3_PAD_DOWN : 0) | (way & VF3_WAY_UP ? VF3_PAD_UP : 0));
    if (way & VF3_WAY_FORWARD) pad |= mirrored ? VF3_PAD_LEFT : VF3_PAD_RIGHT;
    if (way & VF3_WAY_BACK) pad |= mirrored ? VF3_PAD_RIGHT : VF3_PAD_LEFT;
    return pad;
}

bool bench_open_pair(bench *b, const char *assets, unsigned fighter, unsigned opponent,
                      unsigned stage, bool original)
{
    char ground[16];
    snprintf(ground, sizeof ground, "ST%02X.CLI", stage);
    b->files.stage = (uint8_t)stage;
    if (!read_file(assets, ground, &b->files.ground)) return false;
    b->kinds[0] = (uint8_t)fighter;
    b->kinds[1] = (uint8_t)opponent;
    snprintf(b->pack_name, sizeof b->pack_name, "MT%s%s.BIN", bench_codes[fighter], bench_codes[opponent]);
    if (!read_file(assets, b->pack_name, &b->files.pack)) {
        snprintf(b->pack_name, sizeof b->pack_name, "MT%s%s.BIN", bench_codes[opponent], bench_codes[fighter]);
        if (!read_file(assets, b->pack_name, &b->files.pack)) return false;
    }
    if (!vf3_retail_fight_load(b->fight, &b->files)) return false;
    memcpy(b->loaded, vf3_retail_fight_memory(b->fight)->ram, WORKING);
    if (original) {
        if (rig_load(&b->rig, assets, b->pack_name, b->files.stage)) return false;
        memcpy(b->rig_loaded, b->rig.ram, WORKING);
    }
    return true;
}

bool bench_open(bench *b, const char *assets)
{
    b->fight = vf3_retail_fight_create();
    b->loaded = malloc(WORKING);
    b->rig_loaded = malloc(WORKING);
    return b->fight && b->loaded && b->rig_loaded && read_file(assets, "1ST_READ.BIN", &b->files.program)
        && read_file(assets, "MOTHEAD.BIN", &b->files.mothead);
}

void bench_close_pair(bench *b, bool original)
{
    free((void *)b->files.pack.data);
    free((void *)b->files.ground.data);
    if (original) rig_close(&b->rig);
}

/* ---- the original ------------------------------------------------------- */

static bool same(uint32_t a, uint32_t b)
{
    const bool numbers = (a & 0x7FFFFFFFu) > 0x7F800000u && (b & 0x7FFFFFFFu) > 0x7F800000u;
    return a == b || numbers || b - (SH4_STACK_TOP - 0x1000u) < 0x1000u;
}

int bench_check(bench *b, const recording *r, unsigned end, const char *name, unsigned motion)
{
    bench_restart(b, r);
    memcpy(b->rig.ram, b->rig_loaded, WORKING);
    b->rig.frame = 0;
    if (rig_round(&b->rig, b->kinds[0], b->kinds[1])) return -1;
    sh4_write(&b->rig.cpu, 0x0C29BCC4u + 20, ROUND, 4);
    prepare(b->rig.ram, r->shift, r->drinks);
    const uint8_t *ours = vf3_retail_fight_memory(b->fight)->ram;
    if (end > r->count) end = r->count;
    for (unsigned i = 0; i < end; ++i) {
        const uint8_t pads[2] = { r->pads[0][i], r->pads[1][i] };
        vf3_retail_fight_step(b->fight, pads);
        if (rig_frame(&b->rig, pads[0], pads[1])) return -1;
        for (unsigned side = 0; side < 2u; ++side)
            for (uint32_t at = 0; at < RECORD; at += 4u) {
                if ((at >= HANDS && at < HANDS_END) || at == 12u) continue;
                const uint32_t f = RIG_FIGHTER(side) + at;
                if (same(bench_word(ours, f), bench_word(b->rig.ram, f))) continue;
                printf("    %03X %s: frame %u, fighter %u +%x is %08x, should be %08x\n", motion, name,
                       i + 1u, side, at, bench_word(ours, f), bench_word(b->rig.ram, f));
                return 1;
            }
    }
    return 0;
}
