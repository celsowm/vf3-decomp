/* Every attack and throw of every fighter, done with the pad in a real round.
 *
 *   retail_moves_test ASSETS [FIGHTER|all [OPPONENT|all [TRIES [check]]]]
 *
 * For each motion of the move list it plays the command, in many situations
 * and timings, until the readable fight starts that motion.  With "check", the
 * pads that did it are then played on the original program as well, and both
 * fighters are compared after every frame until the move is over. */
#include "retail/move_list.h"
#include "retail/retail_fight.h"
#include "retail_shadow.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { FIGHTERS = 13, MOVES = 256, WAYS = 48, LENGTH = 560, AFTER = 70, RECORD = 0x23A8,
       HANDS = 0x20C8, HANDS_END = 0x2230, WORKING = 0x300000,
       MOTION = 0x3C, FLAGS = 0x48, FLAGS2 = 0x4C, RANGE = 0x50, SEEN_RANGE = 0x13B8,
       OPEN_RING = 8, WALLED = 4, /* stages */ SHUN = 8, SITUATIONS = 128, ROUND = 960, KEPT = 16, LATEST_START = 380 };

static const char *const codes[FIGHTERS] = {
    "AKI", "JAC", "SAR", "KAG", "LAU", "JEF", "PAI", "WOL", "SUI", "DUR", "TOU", "AIK", "RIK"
};

typedef struct {
    uint8_t pads[2][LENGTH];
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

static uint32_t word(const uint8_t *ram, uint32_t address)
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

static void restart(bench *b, const recording *r)
{
    vf3_retail_fight_load(b->fight, &b->files);
    memcpy(vf3_retail_fight_memory(b->fight)->ram, b->loaded, WORKING);
    vf3_retail_fight_round(b->fight, b->kinds, b->kinds, ROUND);
    prepare(vf3_retail_fight_memory(b->fight)->ram, r->shift, r->drinks);
}

/* ---- writing pads ------------------------------------------------------- */

static void hold(recording *r, unsigned side, unsigned *at, uint8_t pad, unsigned frames)
{
    while (frames-- && *at < LENGTH) r->pads[side][(*at)++] = pad;
}

static uint8_t lever(uint8_t way, bool mirrored)
{
    uint8_t pad = (uint8_t)((way & VF3_WAY_DOWN ? VF3_PAD_DOWN : 0) | (way & VF3_WAY_UP ? VF3_PAD_UP : 0));
    if (way & VF3_WAY_FORWARD) pad |= mirrored ? VF3_PAD_LEFT : VF3_PAD_RIGHT;
    if (way & VF3_WAY_BACK) pad |= mirrored ? VF3_PAD_RIGHT : VF3_PAD_LEFT;
    return pad;
}

/* What a command given during another motion needs first: 1 to 4 a jump, from
 * down to up, 5 a run.  Returns the lever to keep with the buttons. */
static uint8_t lead_in(bench *b, recording *r, unsigned side, unsigned *at, unsigned context, bool mirrored)
{
    static const uint8_t ways[] = { 0, VF3_WAY_FORWARD, VF3_WAY_BACK };
    if (context >= 1 && context <= 4) {
        const uint8_t way = ways[shadow_random(&b->seed, 3)];
        if (shadow_random(&b->seed, 4)) hold(r, side, at, VF3_PAD_DOWN, 1u + shadow_random(&b->seed, 5));
        const uint8_t up = lever(VF3_WAY_UP | way, mirrored);
        /* 13 frames of crouching, then the jump; letting go before is a low one. */
        hold(r, side, at, up, (context == 3 ? 13u : 1u) + shadow_random(&b->seed, 10));
        if (context == 1) return up;
        if (context >= 3) hold(r, side, at, 0, (context == 4 ? 8u : 0u) + shadow_random(&b->seed, 45));
    } else if (context == 5) {
        const uint8_t way = lever(VF3_WAY_FORWARD, mirrored);
        hold(r, side, at, way, 1u + shadow_random(&b->seed, 4));
        hold(r, side, at, 0, 1u + shadow_random(&b->seed, 4));
        hold(r, side, at, way, 5u + shadow_random(&b->seed, 40));
        return way;
    }
    return 0;
}

/* A command as a player would do it, with loose timing. */
static void command(bench *b, recording *r, unsigned side, unsigned *at, const vf3_move *move)
{
    const bool mirrored = (side != 0) != (shadow_random(&b->seed, 8) == 0);
    for (unsigned s = 0; s < move->step_count; ++s) {
        const vf3_move_step *step = &move->steps[s];
        uint8_t pad = 0, kept;
        if (s) hold(r, side, at, 0, 1u + shadow_random(&b->seed, shadow_random(&b->seed, 2) ? 12 : 50));
        kept = lead_in(b, r, side, at, step->running ? 5 : step->context, mirrored);
        if (step->crouching) hold(r, side, at, VF3_PAD_DOWN, 8u + shadow_random(&b->seed, 12));
        for (unsigned w = 0; w < step->way_count; ++w) {
            pad = lever(step->ways[w], mirrored);
            hold(r, side, at, pad, step->ways[w] & VF3_WAY_HELD ? 1u + shadow_random(&b->seed, 14)
                                                                : 1u + shadow_random(&b->seed, 4));
        }
        if (!step->way_count) pad = kept;
        if (step->let_go) {
            hold(r, side, at, pad | step->buttons, 1);
            hold(r, side, at, pad | VF3_PAD_KICK, 4);
        } else {
            hold(r, side, at, pad | step->buttons, 1u + shadow_random(&b->seed, 4));
        }
        if (step->context == 1) hold(r, side, at, kept, 15);
    }
}

static void any_command(bench *b, recording *r, unsigned side, unsigned *at, const vf3_move *moves,
                        int count)
{
    command(b, r, side, at, &moves[shadow_random(&b->seed, (uint32_t)count)]);
    hold(r, side, at, 0, shadow_random(&b->seed, 40));
}

/* ---- trying ------------------------------------------------------------- */

typedef struct {
    vf3_move moves[MOVES];
    int count;
    recording *done;  /* one per move */
    int found;
} repertoire;

/* Ways into each situation the commands ask about, met by chance earlier: the
 * bits of the range word, then those of the attack that could be reversed,
 * then those of the second word of flags, then the opponent's flags. */
static recording situations[SITUATIONS][KEPT];
static uint32_t situations_seen[SITUATIONS];

static void keep_situation(bench *b, const recording *r, unsigned frame, unsigned which)
{
    const uint32_t seen = situations_seen[which]++;
    const unsigned slot = seen < KEPT ? seen : shadow_random(&b->seed, seen < 0x7FFFu ? seen : 0x7FFFu);
    if (slot >= KEPT) return;
    situations[which][slot] = *r;
    situations[which][slot].at = frame;
}

static const recording *situation(bench *b, unsigned which)
{
    const uint32_t count = situations_seen[which] < KEPT ? situations_seen[which] : KEPT;
    return count ? &situations[which][shadow_random(&b->seed, count)] : NULL;
}

/* One that the command's first step asks for. */
static const recording *wanted_situation(bench *b, const vf3_move *way)
{
    const vf3_move_step *step = &way->steps[0];
    unsigned choices[SITUATIONS + 2], count = 0;
    if (!shadow_random(&b->seed, 5)) return NULL;
    for (unsigned bit = 0; bit < 32u; ++bit)
        if (step->facing >> (31u - bit) & 1u) choices[count++] = bit;
    for (unsigned bit = 0; bit < 32u; ++bit)
        if (step->reverses >> (31u - bit) & 1u) choices[count++] = 32u + bit;
    for (unsigned bit = 0; bit < 32u; ++bit)
        if (step->other_does >> (31u - bit) & 1u) choices[count++] = 96u + bit;
    if (step->context == 6) choices[count++] = 64u + 10u;
    if (step->context == 7) choices[count++] = 64u + 11u;
    return count ? situation(b, choices[shadow_random(&b->seed, count)]) : NULL;
}

static void note(repertoire *own, const recording *r, unsigned frame, uint16_t motion)
{
    for (int i = 0; i < own->count; ++i) {
        if (own->moves[i].motion != motion || own->done[i].at) continue;
        own->done[i] = *r;
        own->done[i].at = frame;
        ++own->found;
    }
}

static void attempt(bench *b, repertoire *own, const repertoire *other, const vf3_move *way)
{
    static recording r;
    static const uint8_t stances[] = { 0, 0, VF3_PAD_GUARD, VF3_PAD_DOWN, VF3_PAD_DOWN | VF3_PAD_GUARD,
                                       VF3_PAD_UP, VF3_PAD_RIGHT, VF3_PAD_LEFT };
    unsigned at = 0, there = 0;
    const recording *start = wanted_situation(b, way);
    memset(&r, 0, sizeof r);
    if (start) {
        r = *start;
        r.at = 0;
        at = start->at;
        if (shadow_random(&b->seed, 2)) at += shadow_random(&b->seed, 60);
        else at -= shadow_random(&b->seed, at < 9u ? at : 9u);
        memset(r.pads[0] + at, 0, LENGTH - at);
        there = r.count;
    } else {
        /* Walk, perhaps fight a little, then the command. */
        const bool away = way->steps[0].farther > 0 || (way->steps[0].running && shadow_random(&b->seed, 2));
        if (b->kinds[0] == SHUN) r.drinks = (uint8_t)shadow_random(&b->seed, 41);
        if (b->files.stage == WALLED) r.shift = (float)shadow_random(&b->seed, 500) / 100.0f;
        hold(&r, 0, &at, !away && shadow_random(&b->seed, 4) ? VF3_PAD_RIGHT : VF3_PAD_LEFT,
             away ? 60u + shadow_random(&b->seed, 160) : shadow_random(&b->seed, 90));
        hold(&r, 0, &at, 0, 2u + shadow_random(&b->seed, 20));
        for (unsigned i = shadow_random(&b->seed, 4); i > 1u && at < 200u; --i) {
            any_command(b, &r, 0, &at, own->moves, own->count);
            hold(&r, 0, &at, 0, shadow_random(&b->seed, 60));
        }
    }
    command(b, &r, 0, &at, way);
    r.count = at + AFTER < LENGTH ? at + AFTER : LENGTH;
    switch (shadow_random(&b->seed, 3)) {
    case 0:
        while (there < r.count) any_command(b, &r, 1, &there, other->moves, other->count);
        break;
    case 1: { /* the same attack, again and again */
        const vf3_move *attack = &other->moves[shadow_random(&b->seed, (uint32_t)other->count)];
        const unsigned rest = 10u + shadow_random(&b->seed, 50);
        while (there < r.count) {
            command(b, &r, 1, &there, attack);
            hold(&r, 1, &there, 0, rest);
        }
        break;
    }
    default:
        while (there < r.count)
            hold(&r, 1, &there, stances[shadow_random(&b->seed, sizeof stances)],
                 20u + shadow_random(&b->seed, 200));
    }
    restart(b, &r);
    const uint8_t *ram = vf3_retail_fight_memory(b->fight)->ram;
    const uint32_t f = vf3_retail_fighter(0);
    uint32_t last[4] = { 0 };
    uint16_t last_motion = 0;
    for (unsigned i = 0; i < r.count; ++i) {
        const uint8_t pads[2] = { r.pads[0][i], r.pads[1][i] };
        vf3_retail_fight_step(b->fight, pads);
        const uint16_t motion = (uint16_t)word(ram, f + MOTION);
        const uint32_t now[4] = { word(ram, f + RANGE), word(ram, f + SEEN_RANGE),
                                  word(ram, f + FLAGS2), word(ram, vf3_retail_fighter(1) + FLAGS) };
        if (motion != last_motion) note(own, &r, i + 1u, motion);
        last_motion = motion;
        for (unsigned w = 0; w < 4u; ++w) {
            for (uint32_t fresh = now[w] & ~last[w]; fresh && i < LATEST_START; fresh &= fresh - 1u) {
                unsigned bit = 0;
                while (!(fresh >> bit & 1u)) ++bit;
                keep_situation(b, &r, i + 1u, 32u * w + 31u - bit);
            }
            last[w] = now[w];
        }
    }
}

/* ---- the original ------------------------------------------------------- */

static bool same(uint32_t a, uint32_t b)
{
    const bool numbers = (a & 0x7FFFFFFFu) > 0x7F800000u && (b & 0x7FFFFFFFu) > 0x7F800000u;
    return a == b || numbers || b - (SH4_STACK_TOP - 0x1000u) < 0x1000u;
}

static int check(bench *b, const recording *r, const char *name, unsigned motion)
{
    restart(b, r);
    memcpy(b->rig.ram, b->rig_loaded, WORKING);
    b->rig.frame = 0;
    if (rig_round(&b->rig, b->kinds[0], b->kinds[1])) return -1;
    sh4_write(&b->rig.cpu, 0x0C29BCC4u + 20, ROUND, 4);
    prepare(b->rig.ram, r->shift, r->drinks);
    const uint8_t *ours = vf3_retail_fight_memory(b->fight)->ram;
    const unsigned end = r->at + AFTER < r->count ? r->at + AFTER : r->count;
    for (unsigned i = 0; i < end; ++i) {
        const uint8_t pads[2] = { r->pads[0][i], r->pads[1][i] };
        vf3_retail_fight_step(b->fight, pads);
        if (rig_frame(&b->rig, pads[0], pads[1])) return -1;
        for (unsigned side = 0; side < 2u; ++side)
            for (uint32_t at = 0; at < RECORD; at += 4u) {
                if ((at >= HANDS && at < HANDS_END) || at == 12u) continue;
                const uint32_t f = RIG_FIGHTER(side) + at;
                if (same(word(ours, f), word(b->rig.ram, f))) continue;
                printf("    %03X %s: frame %u, fighter %u +%x is %08x, should be %08x\n", motion, name,
                       i + 1u, side, at, word(ours, f), word(b->rig.ram, f));
                return 1;
            }
    }
    return 0;
}

/* ---- */

static bool open_pair(bench *b, const char *assets, unsigned fighter, unsigned opponent,
                      unsigned stage, bool original)
{
    char ground[16];
    snprintf(ground, sizeof ground, "ST%02X.CLI", stage);
    b->files.stage = (uint8_t)stage;
    if (!read_file(assets, ground, &b->files.ground)) return false;
    b->kinds[0] = (uint8_t)fighter;
    b->kinds[1] = (uint8_t)opponent;
    snprintf(b->pack_name, sizeof b->pack_name, "MT%s%s.BIN", codes[fighter], codes[opponent]);
    if (!read_file(assets, b->pack_name, &b->files.pack)) {
        snprintf(b->pack_name, sizeof b->pack_name, "MT%s%s.BIN", codes[opponent], codes[fighter]);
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

static bool open_moves(const bench *b, unsigned fighter, repertoire *out)
{
    out->count = vf3_move_list(b->files.program.data, b->files.program.size, b->files.mothead.data,
                               b->files.mothead.size, fighter, out->moves, MOVES);
    out->found = 0;
    if (out->count <= 0) return false;
    if (!out->done) out->done = malloc(MOVES * sizeof *out->done);
    if (out->done) memset(out->done, 0, MOVES * sizeof *out->done);
    return out->done != NULL;
}

static const char *move_name(unsigned fighter, const vf3_move *move)
{
    const char *name = vf3_move_name(fighter, move->motion);
    return name ? name : "";
}

/* Looks for what is still missing; returns how many differ, or -1. */
static int against(bench *b, const char *assets, unsigned fighter, unsigned opponent, unsigned stage,
                   unsigned tries, bool original, repertoire *own)
{
    static repertoire other;
    static vf3_move ways[WAYS];
    bool had[MOVES];
    int wrong = 0;
    memset(situations_seen, 0, sizeof situations_seen);
    for (int i = 0; i < own->count; ++i) had[i] = own->done[i].at != 0;
    if (!open_pair(b, assets, fighter, opponent, stage, original) || !open_moves(b, opponent, &other)) {
        fprintf(stderr, "cannot start %s against %s\n", codes[fighter], codes[opponent]);
        return -1;
    }
    for (int i = 0; i < own->count; ++i) {
        if (own->done[i].at) continue;
        int count = 0;
        const int all = vf3_move_ways(b->files.program.data, b->files.program.size,
                                      b->files.mothead.data, b->files.mothead.size, fighter,
                                      own->moves[i].motion, ways, WAYS);
        for (int w = 0; w < all; ++w) {
            const uint32_t only = ways[w].steps[0].against;
            if (!only || only & 0x80000000u >> opponent) ways[count++] = ways[w];
        }
        for (unsigned t = 0; t < tries && !own->done[i].at && count > 0; ++t)
            attempt(b, own, &other, &ways[shadow_random(&b->seed, (uint32_t)count)]);
    }
    for (int i = 0; original && i < own->count; ++i)
        if (own->done[i].at && !had[i]
            && check(b, &own->done[i], move_name(fighter, &own->moves[i]), own->moves[i].motion)) ++wrong;
    free((void *)b->files.pack.data);
    free((void *)b->files.ground.data);
    if (original) rig_close(&b->rig);
    return wrong;
}

static int test(bench *b, const char *assets, unsigned fighter, int opponent, unsigned tries,
                bool original)
{
    /* The heavy ones first: some throws are only for Taka-Arashi, and Wolf and
     * Taka-Arashi hold the others. */
    static const uint8_t order[] = { 7, 12, 7, 12, 0, 5, 6, 1, 11, 9, 8, 4, 3, 2, 10 };
    static repertoire own;
    int wrong = 0;
    if (!open_moves(b, fighter, &own)) return 1;
    for (unsigned i = 0; i < sizeof order && own.found < own.count; ++i) {
        const unsigned other = opponent < 0 ? order[i] : (unsigned)opponent;
        const int bad = against(b, assets, fighter, other, i == 2 || i == 3 || (i > 4 && i % 2) ? WALLED : OPEN_RING,
                                tries, original, &own);
        if (bad < 0) return 1;
        wrong += bad;
        if (opponent >= 0 && i == 2) break;
    }
    for (int i = 0; i < own.count; ++i)
        if (!own.done[i].at)
            printf("    %03X %s: never started\n", own.moves[i].motion, move_name(fighter, &own.moves[i]));
    printf("%s: %d of %d moves started", codes[fighter], own.found, own.count);
    if (original) printf(", %d the same as the original in every frame", own.found - wrong);
    printf("\n");
    fflush(stdout);
    return wrong;
}

int main(int argc, char **argv)
{
    static bench b;
    const char *assets = argc > 1 ? argv[1] : "extract/gamedata";
    const int only = argc > 2 && strcmp(argv[2], "all") ? atoi(argv[2]) : -1;
    const int opponent = argc > 3 && strcmp(argv[3], "all") ? atoi(argv[3]) : -1;
    const unsigned tries = argc > 4 ? (unsigned)atoi(argv[4]) : 150u;
    const bool original = argc > 5 && !strcmp(argv[5], "check");
    int wrong = 0;
    b.fight = vf3_retail_fight_create();
    b.loaded = malloc(WORKING);
    b.rig_loaded = malloc(WORKING);
    if (!b.fight || !b.loaded || !b.rig_loaded || !read_file(assets, "1ST_READ.BIN", &b.files.program)
        || !read_file(assets, "MOTHEAD.BIN", &b.files.mothead)) {
        fprintf(stderr, "cannot read the disc files in %s\n", assets);
        return 1;
    }
    for (unsigned fighter = 0; fighter < FIGHTERS; ++fighter) {
        if (only >= 0 && fighter != (unsigned)only) continue;
        b.seed = 1u + fighter;
        wrong += test(&b, assets, fighter, opponent, tries, original);
    }
    return wrong != 0;
}
