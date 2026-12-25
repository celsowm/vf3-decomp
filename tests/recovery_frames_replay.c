/* recovery_frames_replay.c - src/native/recovery_frames.c against the retained
 * translation of 0x8C0B06A6, over random fighter states.
 *
 * Usage: vf3recoveryframes [snapshot]           (exit 77 = no snapshot) */
#include "recovery_frames.h"

#include "fight/matrix_family.h"
#include "snapshot_ram.h"

#include <stdlib.h>

extern int vf3_family_tail_retry;

#define ENTRY 0x0C0B06A6u
#define RETURN_PC 0x0C0409DEu
#define ACTOR_LEN 0x2400u
#define CASES 200000u

/* A flag word: often empty, sometimes dense, mostly a few bits. */
static uint32_t flags(uint32_t *r)
{
    const uint32_t a = mix(r) ^ (mix(r) << 16), b = mix(r) ^ (mix(r) << 16);
    const uint32_t c = mix(r) ^ (mix(r) << 16);
    switch (mix(r) % 4u) {
    case 0: return 0;
    case 1: return a;
    case 2: return a & b;
    default: return a & b & c;
    }
}

/* A frame count: mostly small, sometimes any halfword. */
static uint32_t count(uint32_t *r)
{
    return mix(r) % 16u ? mix(r) % 24u : mix(r) & 0xFFFFu;
}

/* The same around zero, for the signed fields. */
static uint32_t offset(uint32_t *r)
{
    return mix(r) % 16u ? (uint32_t)((int)(mix(r) % 16u) - 8)
                        : mix(r) & 0xFFFFu;
}

static void scramble(uint32_t a, uint32_t *r)
{
    static const uint8_t states[] = { 0, 26, 26, 20, 5 };
    put(a, flags(r), 4);
    put(a + 72, flags(r), 4);
    put(a + 76, flags(r), 4);
    put(a + 60, mix(r) % 4u ? 95u : 0x638u, 2);
    put(a + 62, count(r), 2);
    put(a + 0x1A00, count(r), 2);
    put(a + 0x1A10, mix(r) % 4u ? count(r) : 0u, 2);
    put(a + 102, mix(r) % 3u ? 0u : offset(r), 2);
    put(a + 0x2006, offset(r), 2);
    put(a + 0x208A, mix(r) % 8u ? 0u : offset(r), 2);
    put(a + 0x3B, states[mix(r) % 5u], 1);
    put(a + 0x1A22, mix(r) & 0xFFu, 1);
    put(a + 0x1A66, mix(r) & 0xFFu, 1);
    put(a + 0x1A67, mix(r) & 0xFFu, 1);
    put(a + 0x1BCD, mix(r) & 0xFFu, 1);
    put(a + 0x1BCE, mix(r) & 0xFFFFu, 2);
}

static void load(vf3_recovery_input *in, uint32_t a)
{
    in->flags0 = get(a, 4);
    in->flags72 = get(a + 72, 4);
    in->flags4c = get(a + 76, 4);
    in->motion = (uint16_t)get(a + 60, 2);
    in->frame = (uint16_t)get(a + 62, 2);
    in->length = (uint16_t)get(a + 0x1A00, 2);
    in->end_recovery = (uint16_t)get(a + 0x1A10, 2);
    in->word102 = (int16_t)get(a + 102, 2);
    in->word2006 = (int16_t)get(a + 0x2006, 2);
    in->word208a = (int16_t)get(a + 0x208A, 2);
    in->state3b = (uint8_t)get(a + 0x3B, 1);
    in->byte1a22 = (uint8_t)get(a + 0x1A22, 1);
    in->byte1a66 = (uint8_t)get(a + 0x1A66, 1);
    in->byte1a67 = (uint8_t)get(a + 0x1A67, 1);
}

static int run(uint32_t sp, uint32_t actor)
{
    vf3_ram_win win = { ram, RAM_BASE, RAM_LEN };
    vf3_ram_map map;
    vf3_matrix_state s;

    memset(&map, 0, sizeof map);
    map.wins = &win;
    map.n = 1;
    memset(&s, 0, sizeof s);
    s.v[4] = actor;
    s.v[15] = sp;
    s.v[16] = RETURN_PC;
    s.v[18] = 0x00040001u;
    s.budget = 1000000u;
    return vf3_matrix_family(ENTRY, &s, &map) && !map.oob;
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : DEFAULT_SNAPSHOT;
    uint32_t sp = 0, random = 29u;
    unsigned paths[16] = { 0 }, bad = 0;
    static uint8_t before[ACTOR_LEN];

    ram = malloc(RAM_LEN);
    if (!ram) return 1;
    vf3_family_tail_retry = 1;
    if (!load_snapshot(path, &sp)) {
        fprintf(stderr, "recovery_frames: cannot load %s\n", path);
        return 77;
    }
    sp = (sp & 0x1FFFFFFFu) - 0x100u;
    const uint32_t actor = get(0x0C29BB94u, 4);
    uint8_t *at = ram + ((actor & 0x1FFFFFFFu) - RAM_BASE);

    for (unsigned n = 0; n < CASES && bad <= 8u; ++n) {
        vf3_recovery_input in;
        uint8_t path_byte = 0xAAu;

        scramble(actor, &random);
        load(&in, actor);
        memcpy(before, at, ACTOR_LEN);
        const uint16_t frames = vf3_recovery_frames(&in, &path_byte);
        if (!run(sp, actor)) {
            fprintf(stderr, "recovery_frames %u: no reference\n", n);
            return 1;
        }
        const uint16_t want = (uint16_t)get(actor + 0x1BCE, 2);
        const uint8_t want_path = (uint8_t)get(actor + 0x1BCD, 1);
        if (frames != want || path_byte != want_path) {
            fprintf(stderr, "recovery_frames %u: %u path %u, want %u path %u\n",
                    n, frames, path_byte, want, want_path);
            ++bad;
        }
        /* nothing else of the fighter changes */
        memcpy(before + 0x1BCD, at + 0x1BCD, 3);
        if (memcmp(before, at, ACTOR_LEN)) {
            fprintf(stderr, "recovery_frames %u: another field changed\n", n);
            ++bad;
        }
        if (want_path < 16u) ++paths[want_path];
    }
    static const uint8_t reached[] = { 0, 1, 2, 3, 4, 5, 7, 8, 9, 10, 12, 13 };
    for (unsigned i = 0; i < sizeof reached; ++i)
        if (!paths[reached[i]]) {
            fprintf(stderr, "recovery_frames: path %u never taken\n", reached[i]);
            ++bad;
        }
    printf("recovery_frames: %u states, %u differ - %s\n", CASES, bad,
           bad ? "FAIL" : "PASS");
    return bad ? 1 : 0;
}
