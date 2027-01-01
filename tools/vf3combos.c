/* Finds combos by fighting, with the game's own rules.
 *
 *   vf3combos ASSETS [FIGHTER|all [OUTPUT.inc]]
 *
 * The disc has no list of them.  The game does count them, though: a fighter
 * that was hit keeps the number of blows until it is free to act again
 * (+0x201D and +0x2365).  This starts a move on an opponent who stands still
 * and, from the state each blow leaves, tries every other move at several
 * moments; a blow that lands while the count still runs goes on with the
 * combo.  The first blow also gets a try as a counter, while the other one is
 * starting a kick.  What it finds is then played again
 *   - against an opponent who holds guard from the first blow on, or taps
 *     P+K+G to roll away;
 *   - against a light, a heavy and the heaviest fighter;
 *   - on the original program, compared after every frame.
 * With OUTPUT.inc it appends the rows that src/native/retail/combos.c has. */
#include "retail/fighter_record.h"
#include "retail/move_list.h"
#include "retail_bench.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { WAYS = 48, MOVES = 256, COMMANDS = 1024, LINKS = 6, KEPT = 4, MOMENTS = 9, FOUND = 4096, SHOWN = 32,
       PATIENCE = 110, /* frames to wait for the next blow */
       OPEN_RING = 8, MORE_HITS = 0x2365, NONE = 0xFFFF,
       LOW = 0x1FD000, LOW_SIZE = 0xD4000, FIRST = 0xE000, FIRST_SIZE = 0x1000,
       STATE_SIZE = LOW_SIZE + FIRST_SIZE };

enum { ROLLS = 1, LIGHT = 2, HEAVY = 4, HEAVIEST = 8, COUNTER = 16 };

typedef struct {
    vf3_move way;
    uint16_t motion;
} entry;

typedef struct {
    recording play;       /* at: the frame of the last blow */
    unsigned first;       /* the frame of the first */
    uint8_t *state;       /* the changing memory after the last blow */
    uint16_t links[LINKS];
    unsigned count, hits;
    int damage;
    bool counter;         /* the first blow caught an attack */
} combo;

static bench b;
static entry commands[COMMANDS];
static int command_count;
static uint8_t *ram;
static combo found[FOUND];
static int found_count;

static uint32_t own(uint32_t at) { return bench_word(ram, vf3_retail_fighter(0) + at); }
static uint32_t other(uint32_t at) { return bench_word(ram, vf3_retail_fighter(1) + at); }
static unsigned hits(void) { return (other(F_JUGGLE_HITS) & 0xFFu) + (other(MORE_HITS) & 0xFFu); }
static int damage(void) { return VF3_RETAIL_HEALTH - (int)(other(F_HEALTH) & 0xFFFFu); }

static uint8_t *save(void)
{
    uint8_t *state = malloc(STATE_SIZE);
    if (!state) exit(1);
    memcpy(state, ram + LOW, LOW_SIZE);
    memcpy(state + LOW_SIZE, ram + FIRST, FIRST_SIZE);
    return state;
}

static void back_to(const uint8_t *state)
{
    memcpy(ram + LOW, state, LOW_SIZE);
    memcpy(ram + FIRST, state + LOW_SIZE, FIRST_SIZE);
}

static void step(uint8_t pad)
{
    const uint8_t pads[2] = { pad, 0 };
    vf3_retail_fight_step(b.fight, pads);
}

/* ---- commands ----------------------------------------------------------- */

static bool same_steps(const vf3_move *a, const vf3_move *c, unsigned count)
{
    return !memcmp(a->steps, c->steps, count * sizeof a->steps[0]);
}

static bool plain(const vf3_move *way)
{
    for (unsigned s = 0; s < way->step_count; ++s) {
        const vf3_move_step *at = &way->steps[s];
        if (at->context || at->running || at->own_wall || at->other_wall || at->drinks
            || at->reverses || at->against || at->let_go) return false;
    }
    return !way->throws;
}

/* All the plain ways to each strike; two at most for those of one step. */
static void read_commands(unsigned fighter)
{
    static vf3_move moves[MOVES], ways[WAYS];
    const vf3_retail_file *program = &b.files.program, *mothead = &b.files.mothead;
    const int count = vf3_move_list(program->data, program->size, mothead->data, mothead->size,
                                    fighter, moves, MOVES);
    command_count = 0;
    for (int i = 0; i < count; ++i) {
        const int all = vf3_move_ways(program->data, program->size, mothead->data, mothead->size,
                                      fighter, moves[i].motion, ways, WAYS);
        int single = 0;
        for (int w = 0; w < all && command_count < COMMANDS; ++w) {
            if (!plain(&ways[w]) || (ways[w].step_count == 1 && single++ > 1)) continue;
            commands[command_count].way = ways[w];
            commands[command_count++].motion = moves[i].motion;
        }
    }
}

static bool listed(uint16_t motion)
{
    for (int i = 0; i < command_count; ++i)
        if (commands[i].motion == motion) return true;
    return false;
}

/* `c` goes on from a motion that the steps before its last one start. */
static bool follows(const vf3_move *way, uint16_t motion)
{
    if (way->step_count < 2) return false;
    for (int i = 0; i < command_count; ++i)
        if (commands[i].motion == motion && commands[i].way.step_count + 1u == way->step_count
            && same_steps(&commands[i].way, way, way->step_count - 1u)) return true;
    return false;
}

/* The last step of a command as pads, as quick as the game still reads it. */
static unsigned write_step(const vf3_move_step *at, uint8_t *pads, unsigned limit)
{
    unsigned n = 0;
    uint8_t pad = 0;
    for (unsigned i = 0; at->crouching && i < 9u && n < limit; ++i) pads[n++] = VF3_PAD_DOWN;
    for (unsigned w = 0; w < at->way_count; ++w) {
        pad = bench_lever(at->ways[w], false);
        const unsigned frames = w + 1u == at->way_count ? 1 : at->ways[w] & VF3_WAY_HELD ? 4 : 2;
        for (unsigned i = 0; i < frames && n < limit; ++i) pads[n++] = pad;
    }
    for (unsigned i = 0; i < 3u && n < limit; ++i) pads[n++] = pad | at->buttons;
    return n;
}

/* ---- the search --------------------------------------------------------- */

/* Whether anything lands within the time, with the pads from `at` on.  The
 * count must go on from `before`, or start when that is 0. */
static unsigned run(const uint8_t *pads, unsigned at, unsigned end, unsigned before)
{
    for (unsigned i = at; i < end; ++i) {
        step(i < BENCH_LENGTH ? pads[i] : 0);
        const unsigned now = hits();
        if (now > before) return i + 1u;
        if (now < before) return 0;
    }
    return 0;
}

static void add(combo *list, int *count, int limit, const combo *c)
{
    for (int i = 0; i < *count; ++i) {
        if (list[i].counter != c->counter || list[i].count != c->count || memcmp(list[i].links, c->links, c->count * sizeof c->links[0])) continue;
        if (list[i].damage >= c->damage) return;
        free(list[i].state);
        list[i] = *c;
        list[i].state = NULL;
        return;
    }
    if (*count == limit) return;
    list[*count] = *c;
    list[(*count)++].state = NULL;
}

/* Lets the last move finish: all its blows, and when the other one is free. */
static void finish(combo *c, unsigned *ready, unsigned *free_again)
{
    unsigned now = c->hits;
    *ready = *free_again = PATIENCE;
    back_to(c->state);
    for (unsigned i = 0; i < PATIENCE; ++i) {
        step(0);
        if (*ready == PATIENCE && !(own(F_FLAGS) & M_BUSY)) *ready = i + 1u;
        if (hits() < now) {
            *free_again = i + 1u;
            break;
        }
        now = hits();
        c->damage = damage();
    }
    c->hits = now;
}

static int by_damage(const void *a, const void *c)
{
    const combo *x = a, *y = c;
    return y->damage != x->damage ? y->damage - x->damage : (int)x->play.at - (int)y->play.at;
}

static void extend(const combo *from, unsigned depth)
{
    static const int moments[MOMENTS] = { -6, 0, 3, 7, 11, 16, 21, 27, 34 };
    static const int in_string[MOMENTS] = { 0, 2, 4, 7, 10, 14, 18, 23, 30 };
    combo here = *from, *next;
    unsigned ready, free_again;
    int count = 0;
    finish(&here, &ready, &free_again);
    const unsigned counted = (back_to(from->state), hits());
    here.state = NULL;
    if (here.hits > 1) add(found, &found_count, FOUND, &here);
    if (depth == LINKS) return;
    enum { NEXT = 64 };
    next = calloc(NEXT, sizeof *next);
    if (!next) exit(1);
    for (int i = 0; i < command_count; ++i) {
        const vf3_move *way = &commands[i].way;
        const bool string = follows(way, from->links[from->count - 1u]);
        uint8_t pads[64];
        if (way->step_count > 1 && !string) continue;
        if (!string && ready >= free_again) continue;
        const unsigned length = write_step(&way->steps[way->step_count - 1u], pads, sizeof pads);
        for (unsigned m = 0; m < MOMENTS; ++m) {
            combo c = *from;
            int start = string ? in_string[m] : (int)ready - (int)length + moments[m];
            if (start < 0) {
                if (m) continue;
                start = 0;
            }
            if ((unsigned)start >= free_again || c.play.at + (unsigned)start + length >= BENCH_LENGTH - PATIENCE) break;
            memset(c.play.pads[0] + c.play.at, 0, BENCH_LENGTH - c.play.at);
            memcpy(c.play.pads[0] + c.play.at + start, pads, length);
            back_to(from->state);
            unsigned at = c.play.at, before = counted, end = at + free_again + 2u;
            uint16_t motion = from->links[from->count - 1u];
            /* More blows of the move before this one do not end the try. */
            while ((at = run(c.play.pads[0], at, end, before)) != 0) {
                before = hits();
                end = at + PATIENCE;
                if (at > from->play.at + (unsigned)start && (uint16_t)own(F_MOTION) != motion) break;
            }
            if (!at) continue;
            motion = (uint16_t)own(F_MOTION);
            if (motion == from->links[from->count - 1u] || !listed(motion)) continue;
            c.links[c.count++] = motion;
            c.play.at = at;
            c.play.count = at + PATIENCE;
            c.hits = before;
            c.damage = damage();
            int same = -1;
            for (int n = 0; n < count; ++n)
                if (next[n].links[c.count - 1u] == motion) same = n;
            if (same >= 0 && next[same].damage >= c.damage) continue;
            if (same < 0 && count == NEXT) continue;
            if (same < 0) same = count++;
            else free(next[same].state);
            next[same] = c;
            next[same].state = save();
        }
    }
    qsort(next, (size_t)count, sizeof *next, by_damage);
    for (int i = 0; i < count; ++i) {
        if (i < (depth < 2 ? 2 * KEPT : KEPT)) extend(&next[i], depth + 1u);
        free(next[i].state);
    }
    free(next);
}

/* The start of a combo in `c`: plays both pads up to the first blow. */
static bool first_blow(combo *c, unsigned end)
{
    bench_restart(&b, &c->play);
    for (unsigned i = 0; i < end; ++i) {
        const uint8_t pads[2] = { c->play.pads[0][i], c->play.pads[1][i] };
        vf3_retail_fight_step(b.fight, pads);
        if (!hits()) continue;
        c->links[0] = (uint16_t)own(F_MOTION);
        c->count = 1;
        c->first = c->play.at = i + 1u;
        c->hits = hits();
        c->damage = damage();
        c->play.count = c->play.at + PATIENCE;
        return listed(c->links[0]);
    }
    return false;
}

static void search_from(combo *c)
{
    c->state = save();
    extend(c, 1);
    free(c->state);
    c->state = NULL;
}

static void search(void)
{
    static const unsigned walks[] = { 0, 18, 45 };
    for (int i = 0; i < command_count; ++i) {
        const vf3_move *way = &commands[i].way;
        if (way->step_count != 1 || way->steps[0].facing || way->steps[0].other_does) continue;
        for (unsigned w = 0; w < 3u; ++w) {
            combo c;
            memset(&c, 0, sizeof c);
            unsigned at = 30;
            memset(c.play.pads[0] + 10, VF3_PAD_RIGHT, walks[w]);
            at += walks[w];
            at += write_step(&way->steps[0], c.play.pads[0] + at, 64);
            if (!first_blow(&c, at + PATIENCE)) continue;
            const combo standing = c;
            search_from(&c);
            /* The same while the other one is about to kick. */
            c = standing;
            if (c.first < 9u) continue;
            memset(c.play.pads[1] + c.first - 8u, VF3_PAD_KICK, 2);
            c.counter = true;
            if (first_blow(&c, at + PATIENCE) && c.links[0] == standing.links[0]
                && c.damage > standing.damage) search_from(&c);
        }
    }
}

/* ---- proving ------------------------------------------------------------ */

enum { GUARDS, GUARDS_LOW, TAPS, OPPONENTS_TRICKS };

static void answer(recording *r, unsigned first, unsigned trick)
{
    for (unsigned i = first; i < BENCH_LENGTH; ++i)
        r->pads[1][i] = trick == GUARDS ? VF3_PAD_GUARD
                      : trick == GUARDS_LOW ? VF3_PAD_GUARD | VF3_PAD_DOWN
                      : i / 2u % 2u ? VF3_PAD_PUNCH | VF3_PAD_KICK | VF3_PAD_GUARD : 0;
}

/* The most blows in one count, and the damage at its end. */
static unsigned replay(const recording *r, int *hurt)
{
    unsigned most = 0;
    *hurt = 0;
    bench_restart(&b, r);
    for (unsigned i = 0; i < r->count && i < BENCH_LENGTH; ++i) {
        const uint8_t pads[2] = { r->pads[0][i], r->pads[1][i] };
        vf3_retail_fight_step(b.fight, pads);
        if (hits() >= most && hits()) {
            most = hits();
            *hurt = damage();
        }
    }
    return most;
}

static void print(unsigned fighter, const combo *c, unsigned flags)
{
    printf("  %3d damage %2u hits%s%s%s%s%s ", c->damage, c->hits, flags & COUNTER ? " counter" : "", flags & ROLLS ? " rolls" : "",
           flags & LIGHT ? " L" : "", flags & HEAVY ? " H" : "", flags & HEAVIEST ? " T" : "");
    for (unsigned i = 0; i < c->count; ++i) {
        const char *name = vf3_move_name(fighter, c->links[i]);
        printf("%s%03X %s", i ? " > " : " ", c->links[i], name ? name : "?");
    }
    printf("\n");
}

static int find(const char *assets, unsigned fighter, FILE *out)
{
    /* The middle weight first; Jacky, or Lau for Jacky himself. */
    const unsigned middle = fighter == 1 ? 4 : 1;
    static const uint8_t others[] = { 6, 5, 12 };
    static unsigned flags[FOUND];
    int shown = 0, wrong = 0, kept = 0;
    found_count = 0;
    if (!bench_open_pair(&b, assets, fighter, middle, OPEN_RING, true)) return -1;
    ram = vf3_retail_fight_memory(b.fight)->ram;
    read_commands(fighter);
    search();
    for (int i = 0; i < found_count; ++i) { /* only what guarding does not stop */
        combo *c = &found[i];
        bool good = true;
        flags[i] = 0;
        for (unsigned trick = 0; trick < OPPONENTS_TRICKS && good; ++trick) {
            int hurt;
            answer(&c->play, c->first, trick);
            const unsigned most = replay(&c->play, &hurt);
            if (trick == TAPS) flags[i] = most < c->hits;
            else good = most >= c->hits;
        }
        if (good) {
            answer(&c->play, c->first, GUARDS);
            found[kept] = *c;
            flags[kept++] = flags[i];
        }
    }
    printf("%s: %d combos, %d against a guarding opponent\n", bench_codes[fighter], found_count, kept);
    found_count = kept;
    qsort(found, (size_t)found_count, sizeof *found, by_damage);
    /* The best of each start, then the second best. */
    static combo best[SHOWN];
    for (unsigned round = 1; round <= 2u; ++round)
        for (int i = 0; i < found_count && shown < SHOWN; ++i) {
            unsigned before = 0;
            bool again = false;
            for (int n = 0; n < shown; ++n) {
                before += best[n].links[0] == found[i].links[0] && best[n].counter == found[i].counter;
                again |= best[n].counter == found[i].counter && best[n].count == found[i].count && !memcmp(best[n].links, found[i].links, sizeof best[n].links);
            }
            if (!again && before < round) best[shown++] = found[i];
        }
    qsort(best, (size_t)shown, sizeof *best, by_damage);
    for (int i = 0; i < shown; ++i) {
        int hurt;
        wrong += bench_check(&b, &best[i].play, best[i].play.count, "combo", best[i].links[0]) != 0;
        answer(&best[i].play, best[i].first, TAPS);
        flags[i] = replay(&best[i].play, &hurt) < best[i].hits ? ROLLS : 0;
        if (best[i].counter) flags[i] |= COUNTER;
        answer(&best[i].play, best[i].first, GUARDS);
    }
    bench_close_pair(&b, true);
    for (unsigned n = 0; n < 3u; ++n) {
        if (!bench_open_pair(&b, assets, fighter, others[n], OPEN_RING, false)) return -1;
        for (int i = 0; i < shown; ++i) {
            int hurt;
            if (replay(&best[i].play, &hurt) >= best[i].hits) flags[i] |= LIGHT << n;
        }
        bench_close_pair(&b, false);
    }
    for (int i = 0; i < shown; ++i) {
        print(fighter, &best[i], flags[i]);
        if (!out) continue;
        fprintf(out, "    { %u, %d, %u, 0x%X, {", fighter, best[i].damage, best[i].hits, flags[i]);
        for (unsigned l = 0; l < best[i].count; ++l) fprintf(out, " 0x%03X,", best[i].links[l]);
        fprintf(out, " } },\n");
    }
    printf("%s: %d shown, %d differ from the original\n", bench_codes[fighter], shown, wrong);
    fflush(stdout);
    return wrong;
}

int main(int argc, char **argv)
{
    const char *assets = argc > 1 ? argv[1] : "extract/gamedata";
    const int only = argc > 2 && strcmp(argv[2], "all") ? atoi(argv[2]) : -1;
    FILE *out = argc > 3 ? fopen(argv[3], "a") : NULL;
    int wrong = 0;
    if (!bench_open(&b, assets)) {
        fprintf(stderr, "cannot read the disc files in %s\n", assets);
        return 1;
    }
    for (unsigned fighter = 0; fighter < BENCH_FIGHTERS; ++fighter)
        if (only < 0 || fighter == (unsigned)only) wrong += find(assets, fighter, out) != 0;
    if (out) fclose(out);
    return wrong != 0;
}
