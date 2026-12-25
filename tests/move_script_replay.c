/* move_script_replay.c - the readable move command interpreter
 * (src/native/move_script.c) against the retained translation of 0x8C0782E4
 * and its four wrappers, on the real game image.
 *
 * Each case builds one guest RAM state, runs the translation on it, and runs
 * the native code on copies of the same bytes.  Both fighters' records, the
 * marks word, the result word and the answer must match.
 *
 * Usage: vf3movescript [1ST_READ.unsc.bin [MOTHEAD.BIN]]
 * (exit 77 = game files not available) */
#include "move_programs.h"

#include "fight/family_hooks.h"
#include "fight/matrix_family.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define OBJ_BASE 0x0C200000u
#define OBJ_LEN 0x8000u
#define SELF (OBJ_BASE + 0x0000u)
#define OTHER (OBJ_BASE + 0x3000u)
#define STRUCT (OBJ_BASE + 0x6000u)
#define MARKS (OBJ_BASE + 0x6100u)
#define RESULT (OBJ_BASE + 0x6104u)
#define SEED_BASE 0x0C29B000u
#define SEED_LEN 0x1000u
#define GAME_FLAGS 0x0C29B868u
#define STAGE_FLAGS 0x0C29BD5Cu
#define CLOCK 0x0C29BCD8u
#define MOTION_POINTER 0x0C29B9F4u
#define COURSE 0x0C11E50Eu /* in the image */
#define MOTION_BASE 0x0C400000u
#define STACK_BASE 0x0C31C000u
#define STACK_LEN 0x4000u
#define RETURN_PC 0x0C0409DEu
#define ANGLE_HELPER 0x0C06E8A2u
#define ROOT_SCRIPTS 0x0C0F3A88u
#define FIGHTERS 13u

enum { ENTRY_RUN, ENTRY_HELD, ENTRY_NEXT, ENTRY_FRESH, ENTRY_RESUME, ENTRIES };

static const struct {
    const char *name;
    uint32_t address;
} entries[ENTRIES] = {
    { "run", 0x0C0782E4u },
    { "held", 0x0C078170u },
    { "next", 0x0C07829Au },
    { "fresh", 0x0C07825Eu },
    { "resume", 0x0C0781BAu }
};

static uint8_t *image, *motion;
static size_t image_size, motion_size;

typedef struct {
    uint8_t *code; /* the image window */
    uint8_t obj[OBJ_LEN], seed[SEED_LEN], stack[STACK_LEN];
    vf3_ram_win wins[5];
    vf3_ram_map map;
} guest;

/* What one case starts from. */
typedef struct {
    vf3_move_input input;
    uint32_t program, marks, result, angle;
    uint32_t game_flags, stage_flags, clock;
    uint16_t course;
    uint8_t history_end, edge_mask, edge_test, value_locked;
} setup;

static uint32_t wall_angle_value;
static unsigned unrunnable;
static uint8_t *at(guest *g, uint32_t address)
{
    if (address - OBJ_BASE < OBJ_LEN) return g->obj + (address - OBJ_BASE);
    if (address - SEED_BASE < SEED_LEN) return g->seed + (address - SEED_BASE);
    if (address - STACK_BASE < STACK_LEN) return g->stack + (address - STACK_BASE);
    return g->code + (address - IMAGE_BASE);
}

static void put(guest *g, uint32_t address, uint32_t value, unsigned bytes)
{
    memcpy(at(g, address), &value, bytes); /* little-endian host */
}

static uint32_t get32(guest *g, uint32_t address)
{
    uint32_t value;
    memcpy(&value, at(g, address), 4);
    return value;
}

/* The helper that measures the wall: its fifth argument receives the angle. */
static int angle_hook(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram,
                      int *handled)
{
    if (entry != ANGLE_HELPER) return 0;
    for (unsigned w = 0; w < ram->n; ++w) {
        const uint32_t stack = (s->v[15] & 0x1FFFFFFFu) - ram->wins[w].base;
        if (stack >= ram->wins[w].len) continue;
        uint32_t out;
        memcpy(&out, ram->wins[w].data + stack, 4);
        const uint32_t offset = (out & 0x1FFFFFFFu) - ram->wins[w].base;
        if (offset + 4u > ram->wins[w].len) break;
        memcpy(ram->wins[w].data + offset, &wall_angle_value, 4);
        s->pc = s->v[16];
        *handled = 1;
        return 1;
    }
    return 0;
}

static uint32_t native_angle(void *user, const uint8_t *self)
{
    (void)self;
    return *(const uint32_t *)user;
}

/* ---- one case ------------------------------------------------------------ */

static void build(guest *g, uint32_t *random, unsigned entry, int real, setup *c)
{
    uint32_t tails[4];
    unsigned tail_count = 0;

    memset(g->obj, 0, sizeof g->obj);
    memset(g->seed, 0, sizeof g->seed);
    memset(g->stack, 0, sizeof g->stack);

    {
        static const uint8_t diagonals[] = { 0x50, 0x90, 0x60, 0xA0 };
        combo = BELOW(4u) ? 0u : diagonals[BELOW(4u)];
    }
    for (unsigned side = 0; side < 2; ++side) {
        const uint32_t base = side ? OTHER : SELF;
        for (unsigned i = 0; i < VF3_MOVE_ACTOR_SIZE; ++i)
            put(g, base + i, BELOW(4u) ? 0u : mix(random), 1);
        for (unsigned i = 0; i < 64u; ++i) {
            put(g, base + 0x1C00u + 4u * i, held_pattern(random), 1);
            put(g, base + 0x1C01u + 4u * i, pad_pattern(random), 1);
            put(g, base + 0x1C02u + 4u * i, pad_pattern(random), 1);
        }
        put(g, base + 0x1B83u, mix(random), 1);
        put(g, base + 0x1BB6u, mix(random), 1);
        put(g, base + 97u, BELOW(4u), 1);
        put(g, base + 0x3Eu, BELOW(6u), 2);
        put(g, base + 0x40u, BELOW(6u), 2);
        put(g, base + 0x42u, BELOW(6u), 2);
        put(g, base + 0x46u, BELOW(8u), 2);
        put(g, base + 0x64u, BELOW(3u) ? mix(random) : BELOW(64u), 2);
        put(g, base + 0x38u, scattered(random), 4);
        put(g, base + 0x48u, scattered(random), 4);
        put(g, base + 0x4Cu, scattered(random), 4);
        put(g, base + 0x13B8u, BELOW(2u) ? BELOW(4u) : scattered(random), 4);
        put(g, base + 0x1A7Cu, scattered(random), 4);
        put(g, base + 0x1A22u, BELOW(8u), 1);
        put(g, base + 0x1890u, BELOW(2u) ? 0x10u : 0u, 1);
        put(g, base + 0x23A5u, BELOW(3u) ? 0u : BELOW(4u), 1);
        put(g, base + 0x2246u, BELOW(4u) == 0u ? 0xFFFFu : BELOW(3u), 2);
        put(g, base + 0x235Cu, BELOW(4u) == 0u ? 0xFFFFu : BELOW(3u), 2);
        {
            float distance = (float)BELOW(64u) / 16.0f - 1.0f;
            uint32_t bits;
            memcpy(&bits, &distance, 4);
            put(g, base + 0x5Cu, BELOW(10u) == 0u ? any(random) : bits, 4);
        }
    }

    c->input.value = BELOW(4u) ? BELOW(4u) : any(random);
    c->input.allowed = scattered(random);
    c->input.flags = scattered(random);
    c->input.state = scattered(random);
    c->input.back = BELOW(16u) == 0u ? any(random) : (BELOW(2u) ? 0x80u : 0x40u);
    c->input.forward = BELOW(16u) == 0u ? any(random) : c->input.back ^ 0xC0u;
    c->input.held = held_pattern(random);
    c->input.edge = pad_pattern(random);
    c->marks = BELOW(2u) ? 0u : any(random);
    c->result = 0x55555555u;
    c->game_flags = BELOW(8u) == 0u ? any(random) : 0u;
    c->stage_flags = scattered(random);
    c->clock = BELOW(2u) ? BELOW(0x2000u) : any(random);
    c->course = (uint16_t)BELOW(4u);
    c->history_end = (uint8_t)BELOW(64u);
    c->edge_mask = BELOW(2u) ? 0xF4u : (uint8_t)mix(random);
    c->edge_test = BELOW(2u) ? 0xFFu : (uint8_t)mix(random);
    c->value_locked = BELOW(8u) == 0u;
    c->angle = BELOW(3u) == 0u ? 0x4000u : BELOW(3u) == 0u ? 0xFFFFC000u
             : (uint32_t)(int32_t)(int16_t)mix(random);

    if (real) {
        const uint32_t who = BELOW(FIGHTERS);
        memcpy(&c->program, image + (ROOT_SCRIPTS - IMAGE_BASE) + 4u * who, 4);
        put(g, SELF + 97u, who, 1);
        put(g, SELF + 0x1B9Cu, 0u, 4);
        c->game_flags = 0;
        c->value_locked = 0;
    } else {
        if (combo && BELOW(4u) == 0u) {
            c->input.held = combo;
            c->program = repeat_program(g->code, image, random, tails, &tail_count);
        } else {
            c->program = build_program(g->code, image, random, tails, &tail_count);
        }
        put(g, SELF + 0x1B9Cu, BELOW(2u) ? 0u : tails[BELOW(tail_count)], 4);
    }
    /* With a resume point and no root program the wrapper does not retry.
     * With neither, the guest would read address 0, which the game never
     * does. */
    if (entry == ENTRY_RESUME && BELOW(10u) == 0u && get32(g, SELF + 0x1B9Cu))
        c->program = 0;

    put(g, GAME_FLAGS, c->game_flags, 4);
    put(g, STAGE_FLAGS, c->stage_flags, 4);
    put(g, CLOCK, c->clock, 4);
    put(g, MOTION_POINTER, MOTION_BASE, 4);
    put(g, COURSE, c->course, 2);
    memcpy(image + (COURSE - IMAGE_BASE), &c->course, 2); /* so the images stay equal */
    put(g, STRUCT + 24u, c->history_end, 1);
    put(g, STRUCT + 25u, c->edge_mask, 1);
    put(g, STRUCT + 26u, c->edge_test, 1);
    put(g, STRUCT + 27u, c->value_locked, 1);
    put(g, MARKS, c->marks, 4);
    put(g, RESULT, c->result, 4);
}

static void start_state(vf3_matrix_state *s, uint32_t stack, unsigned budget)
{
    memset(s, 0, sizeof *s);
    s->v[4] = STRUCT;
    s->v[5] = SELF;
    s->v[6] = OTHER;
    s->v[7] = RESULT;
    s->v[15] = stack;
    s->v[16] = RETURN_PC;
    s->v[18] = 0x00040001u;
    s->budget = budget;
}

/* VF3_MOVE_TRACE: the commands the original fetches, found by stopping it
 * after every possible number of instructions. */
static void trace_fetches(guest *g, unsigned entry, uint32_t stack)
{
    static guest saved;
    memcpy(&saved, g, sizeof saved);
    for (unsigned budget = 1; budget < 400000u; ++budget) {
        vf3_matrix_state s;
        memcpy(g->obj, saved.obj, sizeof g->obj);
        memcpy(g->seed, saved.seed, sizeof g->seed);
        memcpy(g->stack, saved.stack, sizeof g->stack);
        start_state(&s, stack, budget);
        if (vf3_matrix_family(entries[entry].address, &s, &g->map)) break;
        if ((s.failed_pc & 0x1FFFFFFFu) == 0x0C078376u) {
            const uint32_t sp = s.v[15] & 0x1FFFFFFFu;
            const uint32_t p = get32(g, sp + 0x890u);
            printf("retail p=%08x op=%02x held=%02x edge=%02x previous=%02x "
                   "wanted=%02x repeats=%d\n", p, *at(g, p & 0x1FFFFFFFu),
                   get32(g, sp + 0x8acu), get32(g, sp + 0x8b0u), get32(g, sp + 88u),
                   get32(g, sp + 84u), (int)get32(g, sp + 92u));
        }
    }
    memcpy(g->obj, saved.obj, sizeof g->obj);
    memcpy(g->seed, saved.seed, sizeof g->seed);
    memcpy(g->stack, saved.stack, sizeof g->stack);
}

/* `expected` keeps the report of a failed translation quiet when the port has
 * already flagged the case. */
static int translate(guest *g, unsigned entry, const setup *c, uint32_t *answer,
                     int expected)
{
    vf3_matrix_state s;
    const uint32_t stack = STACK_BASE + STACK_LEN - 0x100u;
    const uint32_t words[10] = {
        c->input.value, c->program, c->input.allowed, MARKS, c->input.flags,
        c->input.state, c->input.back, c->input.forward, c->input.held, c->input.edge
    };

    for (unsigned i = 0; i < 10u; ++i) put(g, stack + 4u * i, words[i], 4);
    wall_angle_value = c->angle;
    if (getenv("VF3_MOVE_TRACE")) trace_fetches(g, entry, stack);
    start_state(&s, stack, 8000000u);
    g->map.oob = 0;
    if (!vf3_matrix_family(entries[entry].address, &s, &g->map) || g->map.oob) {
        if (!expected)
            printf("  translation failed: pc %08x lost %08x oob %u\n",
                   s.pc, s.failed_pc, g->map.oob);
        return 0;
    }
    *answer = s.v[0];
    return 1;
}

static int compare(const char *what, const uint8_t *reference, const uint8_t *port,
                   size_t length)
{
    for (size_t i = 0; i < length; ++i) {
        if (reference[i] == port[i]) continue;
        printf("  %s +0x%zx: retail %02x port %02x\n", what, i, reference[i], port[i]);
        return 0;
    }
    return 1;
}

static int run_case(guest *g, unsigned entry, int real, uint32_t seed,
                    unsigned *asked_count)
{
    static uint8_t self[VF3_MOVE_ACTOR_SIZE], other[VF3_MOVE_ACTOR_SIZE];
    uint32_t random = seed, answer = 0;
    setup c;

    build(g, &random, entry, real, &c);
    memcpy(self, at(g, SELF), sizeof self);
    memcpy(other, at(g, OTHER), sizeof other);

    uint32_t marks = c.marks;
    int32_t result = (int32_t)c.result;
    vf3_move_env env = {
        .image = image, .image_size = image_size,
        .motion = motion, .motion_size = motion_size,
        .self = self, .other = other,
        .history_end = c.history_end, .edge_mask = c.edge_mask,
        .edge_test = c.edge_test, .value_locked = c.value_locked,
        .game_flags = c.game_flags, .stage_flags = c.stage_flags,
        .clock = c.clock, .course = c.course,
        .wall_angle = native_angle, .user = &c.angle
    };
    int asked = 0;
    switch (entry) {
    case ENTRY_RUN:
        asked = vf3_move_script_run(&env, c.program, &c.input, &marks, &result);
        break;
    case ENTRY_HELD:
        asked = vf3_move_script_held(&env, c.program, &c.input, &marks, &result);
        break;
    case ENTRY_NEXT:
        asked = vf3_move_script_next(&env, c.program, &c.input, &marks, &result);
        break;
    case ENTRY_FRESH:
        asked = vf3_move_script_fresh(&env, c.program, &c.input, &marks, &result);
        break;
    default:
        asked = vf3_move_script_resume(&env, c.program, &c.input, &marks, &result);
        break;
    }

    if (!translate(g, entry, &c, &answer, env.errors != 0)) {
        if (env.errors) {
            ++unrunnable;
            return 1;
        }
        goto failed;
    }
    if (env.errors) {
        printf("  native errors %u\n", env.errors);
        goto failed;
    }
    if (answer != (uint32_t)asked) {
        printf("  answer: retail %08x port %d\n", answer, asked);
        goto failed;
    }
    if (!compare("fighter", at(g, SELF), self, sizeof self) ||
        !compare("opponent", at(g, OTHER), other, sizeof other)) goto failed;
    if (get32(g, MARKS) != marks || get32(g, RESULT) != (uint32_t)result) {
        printf("  marks retail %08x port %08x, result retail %08x port %08x\n",
               get32(g, MARKS), marks, get32(g, RESULT), (uint32_t)result);
        goto failed;
    }
    if (*at(g, STRUCT + 24u) != env.history_end || *at(g, STRUCT + 25u) != env.edge_mask ||
        *at(g, STRUCT + 26u) != env.edge_test) {
        printf("  history window: retail %02x %02x %02x port %02x %02x %02x\n",
               *at(g, STRUCT + 24u), *at(g, STRUCT + 25u), *at(g, STRUCT + 26u),
               env.history_end, env.edge_mask, env.edge_test);
        goto failed;
    }
    *asked_count += (unsigned)asked;
    return 1;
failed:
    printf("FAIL %s %s program, seed %u\n", entries[entry].name,
           real ? "retail" : "random", seed);
    return 0;
}

static uint8_t *load(const char *path, size_t *size)
{
    FILE *file = fopen(path, "rb");
    if (!file) return NULL;
    fseek(file, 0, SEEK_END);
    const long length = ftell(file);
    rewind(file);
    uint8_t *data = malloc((size_t)length);
    if (data && fread(data, 1, (size_t)length, file) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(file);
    *size = (size_t)length;
    return data;
}

int main(int argc, char **argv)
{
    static guest g;
    const char *image_path = argc > 1 ? argv[1] : "extract/exe/1ST_READ.unsc.bin";
    const char *motion_path = argc > 2 ? argv[2] : "extract/gamedata/MOTHEAD.BIN";
    unsigned cases = 0, failed = 0, asked[2] = { 0, 0 }, total[2] = { 0, 0 };

    image = load(image_path, &image_size);
    motion = load(motion_path, &motion_size);
    if (!image || !motion) {
        printf("SKIP: game files not available\n");
        return 77;
    }
    g.code = malloc(image_size);
    if (!g.code) return 1;
    memcpy(g.code, image, image_size);
    g.wins[0] = (vf3_ram_win){ .base = IMAGE_BASE, .len = (uint32_t)image_size, .data = g.code };
    g.wins[1] = (vf3_ram_win){ .base = OBJ_BASE, .len = OBJ_LEN, .data = g.obj };
    g.wins[2] = (vf3_ram_win){ .base = SEED_BASE, .len = SEED_LEN, .data = g.seed };
    g.wins[3] = (vf3_ram_win){ .base = STACK_BASE, .len = STACK_LEN, .data = g.stack };
    g.wins[4] = (vf3_ram_win){ .base = MOTION_BASE, .len = (uint32_t)motion_size, .data = motion };
    g.map.wins = g.wins;
    g.map.n = 5;
    vf3_family_override = angle_hook;

    if (getenv("VF3_MOVE_CASE")) { /* entry,retail,seed: one case alone */
        unsigned entry, real, seed;
        if (sscanf(getenv("VF3_MOVE_CASE"), "%u,%u,%u", &entry, &real, &seed) == 3)
            return !run_case(&g, entry, (int)real, seed, &asked[real]);
    }
    for (int real = 0; real < 2; ++real)
        for (unsigned entry = 0; entry < ENTRIES; ++entry) {
            const unsigned count = real ? 20000u : 60000u;
            for (unsigned n = 0; n < count && failed < 8u; ++n, ++cases, ++total[real])
                if (!run_case(&g, entry, real, n * 2654435761u + entry * 7u + (unsigned)real,
                              &asked[real]))
                    ++failed;
        }
    if (memcmp(g.code, image, image_size)) {
        printf("FAIL: the image was written\n");
        ++failed;
    }
    printf("move script: %u cases, %u failed, %u with a motion entry that has no "
           "end; a motion was asked in %u of %u random and %u of %u "
           "retail-program cases\n",
           cases, failed, unrunnable, asked[0], total[0], asked[1], total[1]);
    return failed != 0;
}
