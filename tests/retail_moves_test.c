/* Every attack and throw of every fighter, done with the pad in a real round.
 *
 *   retail_moves_test ASSETS [FIGHTER|all [OPPONENT|all [TRIES [check]]]]
 *
 * For each motion of the move list it plays the command, in many situations
 * and timings, until the readable fight starts that motion; the rare ones have
 * their pads written down in retail_moves_known.h.  With "check", the
 * pads that did it are then played on the original program as well, and both
 * fighters are compared after every frame until the move is over. */
#include "retail/move_list.h"
#include "retail_bench.h"
#include "retail_shadow.h"
#include "retail_moves_known.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { MOVES = 256, WAYS = 48, LENGTH = BENCH_LENGTH, AFTER = 70, FLAGS = 0x48, FLAGS2 = 0x4C,
       RANGE = 0x50, SEEN_RANGE = 0x13B8, OPEN_RING = 8, WALLED = 4, /* stages */
       SHUN = 8, DURAL = 9, SITUATIONS = 128, KEPT = 16, LATEST_START = 380 };
/* ---- writing pads ------------------------------------------------------- */

static void hold(recording *r, unsigned side, unsigned *at, uint8_t pad, unsigned frames)
{
    while (frames-- && *at < LENGTH) r->pads[side][(*at)++] = pad;
}

/* What a command given during another motion needs first: 1 to 4 a jump, from
 * down to up, 5 a run.  Returns the lever to keep with the buttons. */
static uint8_t lead_in(bench *b, recording *r, unsigned side, unsigned *at, unsigned context, bool mirrored)
{
    static const uint8_t ways[] = { 0, VF3_WAY_FORWARD, VF3_WAY_BACK };
    if (context >= 1 && context <= 4) {
        const uint8_t way = ways[shadow_random(&b->seed, 3)];
        if (shadow_random(&b->seed, 4)) hold(r, side, at, VF3_PAD_DOWN, 1u + shadow_random(&b->seed, 5));
        const uint8_t up = bench_lever(VF3_WAY_UP | way, mirrored);
        /* 13 frames of crouching, then the jump; letting go before is a low one. */
        hold(r, side, at, up, (context == 3 ? 13u : 1u) + shadow_random(&b->seed, 10));
        if (context == 1) return up;
        if (context >= 3) hold(r, side, at, 0, (context == 4 ? 8u : 0u) + shadow_random(&b->seed, 45));
    } else if (context == 5) {
        const uint8_t way = bench_lever(VF3_WAY_FORWARD, mirrored);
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
            pad = bench_lever(step->ways[w], mirrored);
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

/* One round; notes the moves and situations it came by. */
static void play(bench *b, repertoire *own, const recording *r)
{
    bench_restart(b, r);
    const uint8_t *ram = vf3_retail_fight_memory(b->fight)->ram;
    const uint32_t f = vf3_retail_fighter(0);
    uint32_t last[4] = { 0 };
    uint16_t last_motion = 0;
    for (unsigned i = 0; i < r->count; ++i) {
        const uint8_t pads[2] = { r->pads[0][i], r->pads[1][i] };
        vf3_retail_fight_step(b->fight, pads);
        const uint16_t motion = (uint16_t)bench_word(ram, f + BENCH_MOTION);
        const uint32_t now[4] = { bench_word(ram, f + RANGE), bench_word(ram, f + SEEN_RANGE),
                                  bench_word(ram, f + FLAGS2), bench_word(ram, vf3_retail_fighter(1) + FLAGS) };
        if (motion != last_motion) note(own, r, i + 1u, motion);
        last_motion = motion;
        for (unsigned w = 0; w < 4u; ++w) {
            for (uint32_t fresh = now[w] & ~last[w]; fresh && i < LATEST_START; fresh &= fresh - 1u) {
                unsigned bit = 0;
                while (!(fresh >> bit & 1u)) ++bit;
                keep_situation(b, r, i + 1u, 32u * w + 31u - bit);
            }
            last[w] = now[w];
        }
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
        if (b->kinds[0] == SHUN || b->kinds[0] == DURAL) r.drinks = (uint8_t)shadow_random(&b->seed, 41);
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
    play(b, own, &r);
}

/* ---- */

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
    if (!bench_open_pair(b, assets, fighter, opponent, stage, original) || !open_moves(b, opponent, &other)) {
        fprintf(stderr, "cannot start %s against %s\n", bench_codes[fighter], bench_codes[opponent]);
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
            && bench_check(b, &own->done[i], own->done[i].at + AFTER, move_name(fighter, &own->moves[i]), own->moves[i].motion)) ++wrong;
    bench_close_pair(b, original);
    return wrong;
}

/* "PAD*FRAMES PAD*FRAMES ...", the pads in hexadecimal. */
static unsigned read_pads(const char *text, uint8_t *pads)
{
    unsigned at = 0;
    while (*text) {
        char *end;
        const uint8_t pad = (uint8_t)strtoul(text, &end, 16);
        if (*end != '*') break;
        for (unsigned long n = strtoul(end + 1, &end, 10); n && at < LENGTH; --n) pads[at++] = pad;
        text = end;
    }
    return at;
}

/* Plays the written pads of what is still missing; returns how many differ, or -1. */
static int known(bench *b, const char *assets, unsigned fighter, int opponent, bool original, repertoire *own)
{
    static recording r;
    bool had[MOVES];
    int wrong = 0;
    for (unsigned k = 0; k < sizeof known_ways / sizeof known_ways[0]; ++k) {
        const known_way *way = &known_ways[k];
        bool missing = false;
        if (way->fighter != fighter || (opponent >= 0 && way->opponent != (unsigned)opponent)) continue;
        for (int i = 0; i < own->count; ++i) missing |= own->moves[i].motion == way->motion && !own->done[i].at;
        if (!missing) continue;
        if (!bench_open_pair(b, assets, fighter, way->opponent, way->stage, original)) return -1;
        memset(&r, 0, sizeof r);
        r.shift = way->shift;
        r.drinks = way->drinks;
        const unsigned a = read_pads(way->pads[0], r.pads[0]), c = read_pads(way->pads[1], r.pads[1]);
        r.count = (a > c ? a : c) + AFTER;
        if (r.count > LENGTH) r.count = LENGTH;
        for (int i = 0; i < own->count; ++i) had[i] = own->done[i].at != 0;
        play(b, own, &r);
        for (int i = 0; i < own->count; ++i) {
            if (own->moves[i].motion != way->motion) { /* only its own move counts, as only that is compared */
                if (own->done[i].at && !had[i]) {
                    own->done[i].at = 0;
                    --own->found;
                }
                continue;
            }
            if (!own->done[i].at) {
                printf("    %03X %s: the written pads do not start it\n", way->motion,
                       move_name(fighter, &own->moves[i]));
                ++wrong;
            } else if (original && bench_check(b, &own->done[i], own->done[i].at + AFTER,
                                               move_name(fighter, &own->moves[i]), way->motion)) {
                ++wrong;
            }
        }
        bench_close_pair(b, original);
    }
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
    /* Last, so that the written pads do not change what chance meets. */
    const int bad = known(b, assets, fighter, opponent, original, &own);
    if (bad < 0) return 1;
    wrong += bad;
    for (int i = 0; i < own.count; ++i)
        if (!own.done[i].at)
            printf("    %03X %s: never started\n", own.moves[i].motion, move_name(fighter, &own.moves[i]));
    printf("%s: %d of %d moves started", bench_codes[fighter], own.found, own.count);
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
    if (!bench_open(&b, assets)) {
        fprintf(stderr, "cannot read the disc files in %s\n", assets);
        return 1;
    }
    for (unsigned fighter = 0; fighter < BENCH_FIGHTERS; ++fighter) {
        if (only >= 0 && fighter != (unsigned)only) continue;
        b.seed = 1u + fighter;
        wrong += test(&b, assets, fighter, opponent, tries, original);
    }
    return wrong != 0;
}
