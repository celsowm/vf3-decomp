/* pair_flags_replay.c - src/native/pair_flags.c against the retained
 * translation of 0x8C0B08A4, over random fighter states, and with
 * --snapshots against passes captured from the original machine.
 *
 * Usage: vf3pairflags [snapshot]           (exit 77 = no snapshot)
 *        vf3pairflags --snapshots <capture directory> */
#include "pair_flags.h"

#include "fight/matrix_family.h"
#include "snapshot_ram.h"

#include <stdlib.h>

extern int vf3_family_tail_retry;

#define ENTRY 0x0C0B08A4u
#define RETURN_PC 0x0C0409DEu
#define ACTOR_LEN 0x2400u
#define CASES 200000u

static uint32_t physical(uint32_t a) { return (a & 0x1FFFFFFFu) - RAM_BASE; }

static float getf(uint32_t a)
{
    const uint32_t u = get(a, 4);
    float f;
    memcpy(&f, &u, 4);
    return f;
}

static void putf(uint32_t a, float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    put(a, u, 4);
}

static void load(vf3_pair_fighter *f, uint32_t a)
{
    memset(f, 0, sizeof *f);
    f->flags0 = get(a, 4);
    f->flags72 = get(a + 72, 4);
    f->flags4c = get(a + 76, 4);
    f->flags1a38 = get(a + 0x1A38, 4);
    f->motion = (uint16_t)get(a + 60, 2);
    f->frame = (uint16_t)get(a + 62, 2);
    f->facing = (uint16_t)get(a + 0x1394, 2);
    f->face = (uint16_t)get(a + 0x1494, 2);
    f->bearing1942 = (uint16_t)get(a + 0x1942, 2);
    f->end_startup = (uint16_t)get(a + 0x1A0C, 2);
    f->end_active = (uint16_t)get(a + 0x1A0E, 2);
    f->timer1a40 = (int16_t)get(a + 0x1A40, 2);
    f->timer1a76 = (int16_t)get(a + 0x1A76, 2);
    f->word100 = (uint16_t)get(a + 100, 2);
    f->byte55 = (uint8_t)get(a + 55, 1);
    f->byte59 = (uint8_t)get(a + 59, 1);
    f->byte96 = (uint8_t)get(a + 96, 1);
    f->byte97 = (uint8_t)get(a + 97, 1);
    f->byte23a5 = (uint8_t)get(a + 0x23A5, 1);
    for (unsigned i = 0; i < 3; ++i) f->body[i] = getf(a + 0x430 + 4 * i);
    f->root_x = getf(a + 0x1F0);
    f->root_z = getf(a + 0x1F8);
    f->range_near = getf(a + 0x14E4);
    f->range_mid = getf(a + 0x14E8);
    f->range_far = getf(a + 0x14EC);
    f->distance3d = getf(a + 0x1944);
    f->distance = getf(a + 0x5C);
    f->bearing = (uint16_t)get(a + 0x6A, 2);
    f->flags80 = get(a + 80, 4);
    f->value13b8 = get(a + 0x13B8, 4);
    f->flags1a7c = get(a + 0x1A7C, 4);
    f->value1a78 = get(a + 0x1A78, 4);
}

static void environment(vf3_pair_env *env)
{
    env->global_b864 = get(0x0C29B864u, 4);
    env->stage_byte52 = (uint8_t)get(get(0x0C29BBA0u, 4) + 52u, 1);
    env->image = ram + physical(0x0C010000u);
    env->image_bytes = 0x200000u;
}

static int compare(const char *what, unsigned case_id,
                   const vf3_pair_fighter *self, const vf3_pair_fighter *foe,
                   uint32_t self_at, uint32_t foe_at)
{
    vf3_pair_fighter want, other;
    int differs = 0;
    load(&want, self_at);
    load(&other, foe_at);
#define SAME(a, b, name) \
    if (memcmp(&a->name, &b.name, sizeof b.name)) { \
        uint32_t x = 0, y = 0; \
        memcpy(&x, &a->name, sizeof b.name); \
        memcpy(&y, &b.name, sizeof b.name); \
        if (!differs) fprintf(stderr, "%s %u:", what, case_id); \
        fprintf(stderr, " " #name " %x/%x", (unsigned)x, (unsigned)y); \
        differs = 1; \
    }
    SAME(self, want, distance3d) SAME(self, want, distance)
    SAME(self, want, bearing) SAME(self, want, flags80)
    SAME(self, want, value13b8) SAME(self, want, flags1a7c)
    SAME(foe, other, value1a78)
#undef SAME
    if (differs) fputc('\n', stderr);
    return differs;
}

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

/* An angle within or around the windows the code tests. */
static uint16_t near_angle(uint32_t *r, uint16_t from)
{
    static const int16_t at[] = { 0, 0x1554, -0x1554, 0x2AA8, -0x2AA8, 0x4000,
                                  -0x4000, -32768, 27300, -27300 };
    const unsigned k = mix(r) % 12u;
    if (k >= 10u) return (uint16_t)mix(r);
    return (uint16_t)(from + at[k] + (int)(mix(r) % 5u) - 2);
}

static void scramble(uint32_t a, uint32_t *r, uint16_t angle)
{
    static const uint32_t words[] = { 0, 72, 76, 0x1A38, 0x13B8, 80, 0x1A7C,
                                      0x1A78 };
    for (unsigned i = 0; i < sizeof words / sizeof words[0]; ++i)
        put(a + words[i], flags(r), 4);
    static const uint16_t motions[] = { 95, 1515, 1, 200 };
    put(a + 60, motions[mix(r) % 4u], 2);
    put(a + 62, mix(r) % 8u, 2);
    put(a + 0x1394, near_angle(r, angle), 2);
    put(a + 0x1494, near_angle(r, angle), 2);
    put(a + 0x1942, angle, 2);
    put(a + 0x1A0C, mix(r) % 16u, 2);
    put(a + 0x1A0E, mix(r) % 10u, 2);
    put(a + 0x1A40, (uint32_t)((int)(mix(r) % 12u) - 2), 2);
    put(a + 0x1A76, (uint32_t)((int)(mix(r) % 12u) - 2), 2);
    put(a + 100, mix(r) & 1u, 2);
    put(a + 55, mix(r) & 1u ? 12u : 3u, 1);
    put(a + 59, mix(r) & 1u ? 20u : 3u, 1);
    put(a + 96, mix(r) & 1u ? 20u : 2u, 1);
    put(a + 97, mix(r) & 1u ? 12u : 5u, 1);
    put(a + 0x23A5, mix(r) % 3u ? 0u : 1u, 1);
    for (unsigned i = 0; i < 3; ++i) {
        putf(a + 0x430 + 4 * i, (float)((int)(mix(r) % 4001u) - 2000) / 1111.0f);
        putf(a + 0x1F0 + 4 * i, (float)((int)(mix(r) % 4001u) - 2000) / 977.0f);
    }
    putf(a + 0x14E4, (float)(mix(r) % 3000u) / 1000.0f);
    putf(a + 0x14E8, (float)(mix(r) % 3000u) / 1000.0f);
    putf(a + 0x14EC, (float)(mix(r) % 3000u) / 1000.0f);
}

static int run(uint32_t sp, uint32_t self, uint32_t foe)
{
    vf3_ram_win win = { ram, RAM_BASE, RAM_LEN };
    vf3_ram_map map;
    vf3_matrix_state s;

    memset(&map, 0, sizeof map);
    map.wins = &win;
    map.n = 1;
    memset(&s, 0, sizeof s);
    s.v[4] = self;
    s.v[5] = foe;
    s.v[15] = sp;
    s.v[16] = RETURN_PC;
    s.v[18] = 0x00040001u;
    s.budget = 2000000u;
    return vf3_matrix_family(ENTRY, &s, &map) && !map.oob;
}

static int random_states(const char *path)
{
    uint32_t sp = 0, random = 17u;
    unsigned checked = 0, special = 0, bad = 0;

    if (!load_snapshot(path, &sp)) {
        fprintf(stderr, "pair_flags: cannot load %s\n", path);
        return 77;
    }
    sp = (sp & 0x1FFFFFFFu) - 0x100u;
    const uint32_t first = get(0x0C29BB94u, 4), second = get(0x0C29BB98u, 4);
    const uint32_t stage = get(0x0C29BBA0u, 4);
    static uint8_t clean[2][ACTOR_LEN];
    memcpy(clean[0], ram + physical(first), ACTOR_LEN);
    memcpy(clean[1], ram + physical(second), ACTOR_LEN);

    for (unsigned n = 0; n < CASES; ++n) {
        const uint32_t self_at = n & 1u ? first : second;
        const uint32_t foe_at = n & 1u ? second : first;
        const uint16_t angle = (uint16_t)mix(&random);
        memcpy(ram + physical(first), clean[0], ACTOR_LEN);
        memcpy(ram + physical(second), clean[1], ACTOR_LEN);
        scramble(self_at, &random, angle);
        scramble(foe_at, &random, angle);
        put(0x0C29B864u, flags(&random), 4);
        put(stage + 52u, mix(&random) & 1u, 1);

        vf3_pair_fighter self, foe;
        vf3_pair_env env;
        load(&self, self_at);
        load(&foe, foe_at);
        environment(&env);
        const int extra = vf3_pair_flags(&self, &foe, &env);
        if (!run(sp, self_at, foe_at)) {
            /* the special case needs a move script the random state lacks */
            if (extra) { ++special; continue; }
            fprintf(stderr, "pair_flags %u: no reference\n", n);
            return 1;
        }
        ++checked;
        special += extra != 0;
        if (compare("pair_flags", n, &self, &foe, self_at, foe_at) &&
            ++bad > 8u)
            break;
    }
    printf("pair_flags: %u states (%u special), %u differ - %s\n", checked,
           special, bad, bad ? "FAIL" : "PASS");
    return bad ? 1 : 0;
}

static int captured(const char *directory)
{
    unsigned checked = 0, bad = 0;
    for (unsigned n = 0; ; n += 47u) { /* the capture keeps every 47th hit */
        char before[600], after[600];
        uint32_t sp = 0;
        snprintf(before, sizeof before, "%s/reference_state.bin.8c0b08a6.%06u",
                 directory, n);
        snprintf(after, sizeof after, "%s/reference_state.bin.8c0b0f26.%06u",
                 directory, n);
        FILE *file = fopen(before, "rb");
        if (!file) break;
        uint64_t header[SNAPSHOT_HEADER];
        const int got = fread(header, 8, SNAPSHOT_HEADER, file) == SNAPSHOT_HEADER;
        fclose(file);
        if (!got || !load_snapshot(before, &sp)) break;
        const uint32_t self_at = (uint32_t)header[5];
        const uint32_t foe_at = (uint32_t)header[6];
        vf3_pair_fighter self, foe;
        vf3_pair_env env;
        load(&self, self_at);
        load(&foe, foe_at);
        environment(&env);
        (void)vf3_pair_flags(&self, &foe, &env);
        if (!load_snapshot(after, &sp)) break;
        ++checked;
        if (compare("pass", n, &self, &foe, self_at, foe_at) && ++bad > 8u)
            break;
    }
    printf("pair_flags: %u captured passes, %u differ - %s\n", checked, bad,
           bad || !checked ? "FAIL" : "PASS");
    return bad || !checked;
}

int main(int argc, char **argv)
{
    ram = malloc(RAM_LEN);
    if (!ram) return 1;
    vf3_family_tail_retry = 1;
    if (argc > 2 && !strcmp(argv[1], "--snapshots")) return captured(argv[2]);
    return random_states(argc > 1 ? argv[1] : DEFAULT_SNAPSHOT);
}
