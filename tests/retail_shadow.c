#include "retail_shadow.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* What a fight writes.  The stack and the tables of the program stay out. */
static const struct { uint32_t start, size; } areas[] = {
    { 0x0C19D000u, 0x3000u },  /* matrix stack */
    { 0x0C1B9000u, 0x1000u },
    { 0x0C1FD000u, 0x2B000u }, /* fighters and their pose tracks */
    { 0x0C250000u, 0x50000u }, /* the other tasks, the game's globals */
    { 0x0C2A0000u, 0x1000u },
};
enum { AREAS = sizeof areas / sizeof *areas, NOTES = 4 };

struct shadow_state {
    shadow *owner;
    unsigned index;
    uint8_t *ram;
    uint32_t result;
    unsigned calls, wrong, notes;
    int busy;
};

static void before(sh4_runner *cpu, void *user)
{
    struct shadow_state *state = user;
    if (state->busy++) return; /* only the outer call of a routine that nests */
    for (unsigned i = 0; i < AREAS; ++i) {
        const uint32_t at = areas[i].start - SH4_RAM_BASE;
        memcpy(state->ram + at, cpu->ram + at, areas[i].size);
    }
    state->result = state->owner->cases[state->index].run(state->owner, state->ram, cpu);
}

static uint32_t word(const uint8_t *p)
{
    return p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static void note(struct shadow_state *state, uint32_t at, uint32_t ours, uint32_t theirs)
{
    if (state->notes++ >= NOTES) return;
    const uint32_t a = RIG_FIGHTER(0), b = RIG_FIGHTER(1);
    printf("    %s, call %u, frame %u: ", state->owner->cases[state->index].name, state->calls,
           state->owner->rig->frame);
    if (at >= a && at < a + 0x23A8u) printf("fighter 0 +%x", at - a);
    else if (at >= b && at < b + 0x23A8u) printf("fighter 1 +%x", at - b);
    else printf("%08x", at);
    printf(" is %08x, should be %08x\n", ours, theirs);
}

static void after(sh4_runner *cpu, void *user)
{
    struct shadow_state *state = user;
    const shadow_case *c = &state->owner->cases[state->index];
    int wrong = 0;
    if (--state->busy) return;
    ++state->calls;
    for (unsigned i = 0; i < AREAS; ++i) {
        const uint32_t start = areas[i].start - SH4_RAM_BASE;
        if (!memcmp(state->ram + start, cpu->ram + start, areas[i].size)) continue;
        for (uint32_t at = start; at < start + areas[i].size; at += 4u) {
            const uint32_t ours = word(state->ram + at), theirs = word(cpu->ram + at);
            if (ours == theirs) continue;
            /* addresses of the original's own stack mean nothing here */
            if (theirs - (SH4_STACK_TOP - 0x1000u) < 0x1000u) continue;
            note(state, at + SH4_RAM_BASE, ours, theirs);
            wrong = 1;
        }
    }
    const uint32_t theirs = c->result == 2 ? cpu->fr[0][0] : cpu->r[0];
    if (c->result && state->result != theirs) {
        note(state, 0, state->result, theirs);
        wrong = 1;
    }
    state->wrong += (unsigned)wrong;
}

int shadow_open(shadow *s, retail_rig *rig, const shadow_case *cases, unsigned count)
{
    s->rig = rig;
    s->cases = cases;
    s->count = count;
    s->state = calloc(count, sizeof *s->state);
    if (!s->state) return 1;
    for (unsigned i = 0; i < count; ++i) {
        struct shadow_state *state = &s->state[i];
        state->owner = s;
        state->index = i;
        state->ram = malloc(SH4_RAM_SIZE);
        if (!state->ram) return 1;
        memcpy(state->ram, rig->ram, SH4_RAM_SIZE);
        sh4_add_watch(&rig->cpu, cases[i].address, before, after, state);
    }
    return 0;
}

unsigned shadow_report(const shadow *s)
{
    unsigned bad = 0;
    for (unsigned i = 0; i < s->count; ++i) {
        const struct shadow_state *state = &s->state[i];
        printf("  %-28s %7u calls, %u differ\n", s->cases[i].name, state->calls, state->wrong);
        bad += state->wrong != 0 || state->calls == 0;
    }
    return bad;
}

void shadow_close(shadow *s)
{
    for (unsigned i = 0; s->state && i < s->count; ++i) free(s->state[i].ram);
    free(s->state);
    s->state = NULL;
}

static unsigned next(uint32_t *seed)
{
    *seed = *seed * 1103515245u + 12345u;
    return *seed >> 16 & 0x7FFFu;
}

int shadow_play(retail_rig *rig, unsigned first, unsigned second, unsigned frames, unsigned seed)
{
    static const uint8_t way[] = { 0, 0, 0x40, 0x80, 0x10, 0x20, 0x50, 0x90, 0x60, 0xA0, 0x40, 0x80 };
    static const uint8_t button[] = { 0, 0, 0, 1, 2, 4, 3, 5, 6, 7, 1, 2, 1, 2 };
    uint32_t state = seed;
    unsigned pad[2] = { 0, 0 }, left[2] = { 0, 0 };
    for (unsigned i = 0; i < frames; ++i) {
        if (i % 500u == 0 && rig_round(rig, first, second)) return 1;
        for (unsigned side = 0; side < 2; ++side) {
            if (left[side]--) continue;
            pad[side] = way[next(&state) % sizeof way];
            pad[side] |= button[next(&state) % sizeof button];
            left[side] = next(&state) % 8u;
        }
        if (rig_frame(rig, pad[0], pad[1])) return 1;
    }
    return 0;
}
