/* move_task_replay.c - the readable move selection (src/native/move_task.c)
 * against the retained translation of 0x8C076BFA and everything it calls, on
 * the real game image.
 *
 * Each case builds two fighter records, runs the translation on them and the
 * native code on copies.  Both records and the four bytes the game keeps in
 * its shared structure must come out the same.
 *
 * Usage: vf3movetask [1ST_READ.unsc.bin [MOTHEAD.BIN]]
 * (exit 77 = game files not available) */
#include "move_task.h"
#include "move_programs.h"

#include "fight/family_hooks.h"
#include "fight/matrix_family.h"

#include <stdio.h>
#include <stdlib.h>

#define OBJ_BASE 0x0C200000u
#define OBJ_LEN 0x8000u
#define SELF (OBJ_BASE + 0x0000u)
#define OTHER (OBJ_BASE + 0x3000u)
#define STRUCT (OBJ_BASE + 0x6000u)
#define STRUCT_LEN 32u
#define VIEW (OBJ_BASE + 0x6200u)
#define SEED_BASE 0x0C29B000u
#define SEED_LEN 0x1000u
#define GAME_FLAGS 0x0C29B868u
#define STAGE_FLAGS 0x0C29BD5Cu
#define CLOCK 0x0C29BCD8u
#define MOTION_POINTER 0x0C29B9F4u
#define VIEW_POINTER 0x0C29BBA4u
#define COURSE 0x0C11E50Eu /* in the image */
#define MOTION_BASE 0x0C400000u
#define STACK_BASE 0x0C31C000u
#define STACK_LEN 0x4000u
#define RETURN_PC 0x0C0409DEu
#define MOVE_TASK 0x0C076BFAu
#define ANGLE_HELPER 0x0C06E8A2u
#define ROOT_SCRIPTS 0x0C0F3A88u
#define FIGHTERS 13u

static uint8_t *image, *motion;
static size_t image_size, motion_size;

typedef struct {
    uint8_t *code; /* the image window */
    uint8_t obj[OBJ_LEN], seed[SEED_LEN], stack[STACK_LEN];
    vf3_ram_win wins[5];
    vf3_ram_map map;
} guest;

/* What one case starts from, beside the two records. */
typedef struct {
    uint32_t game_flags, stage_flags, clock, angle;
    uint16_t course, view_angle;
    uint8_t history_end, edge_mask, edge_test, value_locked;
} setup;

static uint32_t wall_angle_value;
static unsigned unrunnable;
/* how often the two sides asked for a motion, to see that paths are reached */
static unsigned requests;

static uint8_t *at(guest *g, uint32_t address)
{
    if (address - OBJ_BASE < OBJ_LEN) return g->obj + (address - OBJ_BASE);
    if (address - SEED_BASE < SEED_LEN) return g->seed + (address - SEED_BASE);
    return g->code + (address - IMAGE_BASE);
}

static void put(guest *g, uint32_t address, uint32_t value, unsigned bytes)
{
    memcpy(at(g, address), &value, bytes); /* little-endian host */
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

/* ---- one case ----------------------------------------------------------- */

/* One of the named bits with probability 1/n. */
static void chance(uint32_t *random, uint32_t *value, uint32_t bit, unsigned n)
{
    *value &= ~bit;
    if (BELOW(n) == 0u) *value |= bit;
}

static uint32_t near_newest(uint32_t *random, uint32_t newest)
{
    return BELOW(8u) == 0u ? BELOW(64u) : (newest - BELOW(18u)) & 63u;
}

static void build_fighter(guest *g, uint32_t *random, uint32_t base)
{
    for (unsigned i = 0; i < VF3_MOVE_ACTOR_SIZE; ++i)
        put(g, base + i, BELOW(4u) ? 0u : mix(random), 1);
    for (unsigned i = 0; i < 64u; ++i) {
        put(g, base + 0x1C00u + 4u * i, held_pattern(random), 1);
        put(g, base + 0x1C01u + 4u * i, pad_pattern(random), 1);
        put(g, base + 0x1C02u + 4u * i, pad_pattern(random), 1);
    }

    uint32_t flags0 = BELOW(2u) ? 0u : scattered(random);
    chance(random, &flags0, 0x08000000u, 8u);
    chance(random, &flags0, 0x40000000u, 2u);
    chance(random, &flags0, 0x00040000u, 4u);
    put(g, base + 0x00u, flags0, 4);

    uint32_t state = BELOW(2u) ? 0u : scattered(random);
    chance(random, &state, 0x00080000u, 4u);
    chance(random, &state, 0x00800000u, 4u);
    chance(random, &state, 0x80000000u, 4u);
    chance(random, &state, 0x00002000u, 8u);
    chance(random, &state, 0x08000000u, 8u);
    chance(random, &state, 0x20000000u, 4u);
    chance(random, &state, 0x40u, 8u);
    chance(random, &state, 0x20u, 8u);
    chance(random, &state, 0x80u, 4u);
    put(g, base + 0x48u, state, 4);

    uint32_t stance = BELOW(2u) ? 0u : scattered(random);
    chance(random, &stance, 0x00200000u, 8u);
    chance(random, &stance, 0x00100000u, 8u);
    chance(random, &stance, 0x00040000u, 4u);
    chance(random, &stance, 0x2000u, 4u);
    chance(random, &stance, 0x800u, 4u);
    chance(random, &stance, 0x400u, 4u);
    put(g, base + 0x4Cu, stance, 4);

    uint32_t strings = BELOW(2u) ? 0u : scattered(random);
    chance(random, &strings, 0x00040000u, 3u);
    put(g, base + 0x38u, strings, 4);
    put(g, base + 0x50u, scattered(random), 4);

    put(g, base + 0x64u, BELOW(2u) ? 0u : BELOW(4u), 2);
    put(g, base + 0x208Au, BELOW(3u) ? 0u : BELOW(5u) - 2u, 2);
    put(g, base + 0x1BD0u, BELOW(6u) == 0u, 4);
    put(g, base + 0x1BD4u, BELOW(6u) == 0u, 4);

    const uint32_t frame = BELOW(40u);
    put(g, base + 0x3Eu, frame, 2);
    put(g, base + 0x3Cu, BELOW(2u) ? 0u : 1u + BELOW(40u), 2);
    put(g, base + 0x1A65u, BELOW(40u), 1);
    put(g, base + 0x1A12u, BELOW(40u), 2);
    put(g, base + 0x23A5u, BELOW(3u) ? 0u : BELOW(4u), 1);
    {
        const uint32_t countdown[] = { 0u, 0x7FFFu, 0x7FFEu, frame,
                                       frame + 1u, frame + 2u, BELOW(64u) };
        put(g, base + 0x1B90u, countdown[BELOW(7u)], 2);
    }
    put(g, base + 0x1BA0u, BELOW(3u), 2);

    put(g, base + 97u, BELOW(8u) == 0u ? 8u : BELOW(8u) == 0u ? 12u : BELOW(FIGHTERS), 1);
    {
        const uint32_t motion_kind[] = { 11u, 11u, 16u, 17u, 18u, 19u, 0u, BELOW(256u) };
        put(g, base + 0x3Bu, motion_kind[BELOW(8u)], 1);
    }
    put(g, base + 0x62u, BELOW(8u), 1);
    put(g, base + 0x1394u, mix(random), 2);
    put(g, base + 0x203Au, BELOW(2u), 1);
    put(g, base + 0x1B8Cu, BELOW(2u) ? BELOW(16u) : mix(random), 1);

    /* the history ring and its marks */
    const uint32_t newest = BELOW(64u);
    put(g, base + 0x1B82u, newest, 1);
    put(g, base + VF3_MOVE_LATEST,
        BELOW(3u) == 0u ? (newest - 1u) & 63u : near_newest(random, newest), 1);
    put(g, base + VF3_MOVE_SINCE, near_newest(random, newest), 1);
    put(g, base + VF3_MOVE_HELD_SINCE, near_newest(random, newest), 1);
    put(g, base + VF3_MOVE_MATCHED, near_newest(random, newest), 1);
    put(g, base + 0x1BB0u, BELOW(2u) ? 0u : 1u + BELOW(3u), 1);
    put(g, base + 0x1BB1u, BELOW(3u) == 0u, 1);
    {
        const uint32_t buttons[] = { 1u, 2u, 4u, 6u, 8u, BELOW(16u) };
        put(g, base + 0x1BB2u, buttons[BELOW(6u)], 1);
        put(g, base + 0x1BB3u, buttons[BELOW(6u)], 1);
    }
    for (unsigned i = 0x1BB4u; i <= 0x1BB6u; ++i) put(g, base + i, BELOW(64u), 1);
    put(g, base + VF3_MOVE_PAD, pad_pattern(random), 1);

    /* guard held alone for a few entries, pressed somewhere among them */
    if (BELOW(4u) == 0u) {
        const uint32_t length = 1u + BELOW(12u), pressed = BELOW(length + 2u);
        for (unsigned i = 0; i < length; ++i) {
            const uint32_t entry = base + 0x1C00u + 4u * ((newest - 1u - i) & 63u);
            put(g, entry, 4u | (BELOW(2u) ? 0u : BELOW(16u) << 4), 1);
            put(g, entry + 2u, (i == pressed ? 4u : 0u) | (BELOW(8u) ? 0u : mix(random) & 0xFBu), 1);
        }
        if (BELOW(2u)) put(g, base + VF3_MOVE_PAD, pad_pattern(random) & ~4u, 1);
    }

    uint32_t marks = BELOW(4u) == 0u ? 0u : any(random);
    chance(random, &marks, 0x10000000u, 16u);
    chance(random, &marks, 0x40000000u, 2u);
    chance(random, &marks, 0x20000000u, 3u);
    chance(random, &marks, 0x80000000u, 4u);
    chance(random, &marks, 0x08000000u, 4u);
    put(g, base + VF3_MOVE_MARKS, marks, 4);
}

/* Non-zero for a case that runs the fighter's own retail script. */
static int build(guest *g, uint32_t *random, setup *c, uint32_t *root_slot,
                 uint32_t *root_was)
{
    uint32_t tails[4];
    unsigned tail_count = 0;
    uint32_t resume = 0, pending = 0;

    memset(g->obj, 0, sizeof g->obj);
    memset(g->seed, 0, sizeof g->seed);
    memset(g->stack, 0, sizeof g->stack);

    {
        static const uint8_t diagonals[] = { 0x50, 0x90, 0x60, 0xA0 };
        combo = BELOW(4u) ? 0u : diagonals[BELOW(4u)];
    }
    build_fighter(g, random, SELF);
    build_fighter(g, random, OTHER);

    const uint32_t who = *at(g, SELF + 97u);
    *root_slot = ROOT_SCRIPTS + 4u * who;
    memcpy(root_was, at(g, *root_slot), 4);

    const int retail = BELOW(4u) == 0u;
    if (!retail) {
        uint32_t program;
        if (combo && BELOW(4u) == 0u)
            program = repeat_program(g->code, image, random, tails, &tail_count);
        else
            program = build_program(g->code, image, random, tails, &tail_count);
        memcpy(at(g, *root_slot), &program, 4);
        memcpy(image + (*root_slot - IMAGE_BASE), &program, 4);
        resume = BELOW(2u) ? 0u : tails[BELOW(tail_count)];
        pending = BELOW(2u) ? 0u : tails[BELOW(tail_count)];
    }
    put(g, SELF + VF3_MOVE_RESUME, resume, 4);
    put(g, SELF + VF3_MOVE_PENDING, pending, 4);

    c->game_flags = BELOW(8u) == 0u ? any(random) : 0u;
    c->stage_flags = scattered(random);
    c->clock = BELOW(2u) ? BELOW(0x2000u) : any(random);
    c->course = (uint16_t)BELOW(4u);
    c->view_angle = (uint16_t)mix(random);
    c->history_end = (uint8_t)BELOW(64u);
    c->edge_mask = BELOW(2u) ? 0xF4u : (uint8_t)mix(random);
    c->edge_test = BELOW(2u) ? 0xFFu : (uint8_t)mix(random);
    c->value_locked = BELOW(8u) == 0u;
    c->angle = BELOW(3u) == 0u ? 0x4000u : BELOW(3u) == 0u ? 0xFFFFC000u
             : (uint32_t)(int32_t)(int16_t)mix(random);

    put(g, GAME_FLAGS, c->game_flags, 4);
    put(g, STAGE_FLAGS, c->stage_flags, 4);
    put(g, CLOCK, c->clock, 4);
    put(g, MOTION_POINTER, MOTION_BASE, 4);
    put(g, VIEW_POINTER, VIEW, 4);
    put(g, VIEW + 30u, c->view_angle, 2);
    put(g, COURSE, c->course, 2);
    memcpy(image + (COURSE - IMAGE_BASE), &c->course, 2); /* so the images stay equal */
    for (unsigned i = 0; i < STRUCT_LEN; ++i) put(g, STRUCT + i, mix(random), 1);
    put(g, STRUCT + 24u, c->history_end, 1);
    put(g, STRUCT + 25u, c->edge_mask, 1);
    put(g, STRUCT + 26u, c->edge_test, 1);
    put(g, STRUCT + 27u, c->value_locked, 1);
    return retail;
}

static int translate(guest *g, int expected)
{
    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    s.v[4] = STRUCT;
    s.v[5] = SELF;
    s.v[6] = OTHER;
    s.v[15] = STACK_BASE + STACK_LEN - 0x100u;
    s.v[16] = RETURN_PC;
    s.v[18] = 0x00040001u;
    s.budget = 8000000u;
    g->map.oob = 0;
    if (!vf3_matrix_family(MOVE_TASK, &s, &g->map) || g->map.oob) {
        if (!expected)
            printf("  translation failed: pc %08x lost %08x oob %u\n",
                   s.pc, s.failed_pc, g->map.oob);
        return 0;
    }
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

static int run_case(guest *g, uint32_t seed, unsigned *retail_count)
{
    static uint8_t self[VF3_MOVE_ACTOR_SIZE], other[VF3_MOVE_ACTOR_SIZE];
    uint8_t shared[STRUCT_LEN], words[SEED_LEN];
    uint32_t random = seed, root_slot = 0, root_was = 0, request, request_was;
    setup c;
    int ok = 0;

    const int retail = build(g, &random, &c, &root_slot, &root_was);
    *retail_count += (unsigned)retail;
    memcpy(self, at(g, SELF), sizeof self);
    memcpy(other, at(g, OTHER), sizeof other);
    memcpy(shared, at(g, STRUCT), sizeof shared);
    memcpy(words, g->seed, sizeof words);
    memcpy(&request_was, self + VF3_MOVE_REQUEST, 4);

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
    wall_angle_value = c.angle;
    vf3_move_task(&env, c.view_angle);

    if (!translate(g, env.errors != 0)) {
        if (env.errors) {
            ++unrunnable;
            ok = 1;
        }
        goto out;
    }
    if (env.errors) {
        printf("  native errors %u\n", env.errors);
        goto out;
    }
    if (!compare("fighter", at(g, SELF), self, sizeof self) ||
        !compare("opponent", at(g, OTHER), other, sizeof other)) goto out;
    shared[24] = env.history_end;
    shared[25] = env.edge_mask;
    shared[26] = env.edge_test;
    shared[27] = env.value_locked;
    /* +20: the interpreter leaves a pointer to its own stack frame there
     * (mov.l r3,@(20,r12) at 0x8C07831C); it is dead after the return. */
    memcpy(shared + 20, at(g, STRUCT) + 20, 4);
    if (!compare("shared", at(g, STRUCT), shared, sizeof shared) ||
        !compare("globals", g->seed, words, sizeof words)) goto out;
    memcpy(&request, self + VF3_MOVE_REQUEST, 4);
    requests += request != request_was;
    ok = 1;
out:
    /* give the fighter their own script back */
    memcpy(at(g, root_slot), &root_was, 4);
    memcpy(image + (root_slot - IMAGE_BASE), &root_was, 4);
    if (!ok) printf("FAIL %s program, seed %u\n", retail ? "retail" : "random", seed);
    return ok;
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
    const unsigned count = 400000u;
    unsigned cases = 0, failed = 0, retail = 0;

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
    keep_pointers = 1;

    if (getenv("VF3_MOVE_CASE")) { /* one case alone */
        unsigned seed;
        if (sscanf(getenv("VF3_MOVE_CASE"), "%u", &seed) == 1)
            return !run_case(&g, seed, &retail);
    }
    for (unsigned n = 0; n < count && failed < 8u; ++n, ++cases)
        if (!run_case(&g, n * 2654435761u + 11u, &retail)) ++failed;
    if (memcmp(g.code, image, image_size)) {
        printf("FAIL: the image was written\n");
        ++failed;
    }
    printf("move task: %u cases (%u with retail scripts), %u failed, %u with a "
           "motion entry that has no end; a motion was asked in %u\n",
           cases, retail, failed, unrunnable, requests);
    return failed != 0;
}
