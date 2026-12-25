/* cpu_ai_replay.c - the readable CPU AI (src/native/cpu_ai*.c) against the
 * retained translation of the retail routines, on the real game image.
 *
 * Each case builds one guest RAM state, runs the translation on it, and runs
 * the native code on structs read from a second copy.  The structs are written
 * back and all RAM below the stack must match byte for byte.
 *
 * Usage: vf3cpuai [1ST_READ.unsc.bin]   (exit 77 = image not available) */
#include "motion_header.h"
#include "cpu_ai.h"
#include "cpu_ai_guest.h"

#include "fight/family_hooks.h"
#include "fight/matrix_family.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define IMAGE_BASE 0x0C010000u
#define OBJ_BASE 0x0C200000u
#define OBJ_LEN 0x8000u
#define SEED_BASE 0x0C29B000u
#define SEED_LEN 0x1000u
#define SEED 0x0C29BD74u
#define STACK_BASE 0x0C31F000u
#define STACK_LEN 0x1000u
#define RETURN_PC 0x0C0409DEu

/* Fixed in the randomised frames, read from the RAM of a real snapshot. */
static struct { uint32_t brain, context, self, opponent, control0, control1; } bases = {
    OBJ_BASE + 0x100u, OBJ_BASE + 0x200u, OBJ_BASE + 0x1000u, OBJ_BASE + 0x4000u,
    OBJ_BASE + 0x80u, OBJ_BASE + 0x84u
};
#define BRAIN bases.brain
#define CTX bases.context
#define SELF bases.self
#define OPPONENT bases.opponent
#define STAGE 0x0C29BB7Au
#define COURSE 0x0C29BB7Cu
#define RANK 0x0C29BCEFu
#define PHASE 0x0C29B864u
#define SETTING 0x0C11E506u    /* in the image */
#define GLOBALS 0x0C29BB84u    /* +16/+20 fighters, +40/+44 control words */
#define STEP_ENTRY 0x0C08B7EAu /* first fighter; 0x0C08B832 the second */
#define STEP_ENTRY_1 0x0C08B832u
#define SOUND_ENTRY 0x0C0C5D86u
#define STEP_CASES 60000u
#define RAM_BASE 0x0C000000u
#define RAM_LEN 0x01000000u

typedef struct {
    const char *name;
    uint32_t entry;
    vf3_cpu_behaviour *run; /* NULL: the generator or the step reader */
} routine_info;

static const routine_info routines[] = {
    { "random", 0x0C0C9CE6u, 0 },
    { "read_step", 0x0C08D158u, 0 },
    { "reset", 0x0C08C80Eu, vf3_cpu_reset },
    { "idle", 0x0C08C82Au, vf3_cpu_idle },
    { "react", 0x0C08C82Eu, vf3_cpu_react },
    { "random_move", 0x0C08C902u, vf3_cpu_random_move },
    { "answer", 0x0C08C990u, vf3_cpu_answer },
    { "spacing", 0x0C08CAD4u, vf3_cpu_spacing },
    { "move_15f", 0x0C08CC3Eu, vf3_cpu_move_15f },
    { "move_161", 0x0C08CC8Eu, vf3_cpu_move_161 },
    { "move_161_b", 0x0C08D3FCu, vf3_cpu_move_161 },
    { "timed", 0x0C08CCF0u, vf3_cpu_timed },
    { "two_part", 0x0C08CDB4u, vf3_cpu_two_part },
    { "versus", 0x0C08CE66u, vf3_cpu_versus },
    { "one_of_twelve", 0x0C08CF2Au, vf3_cpu_one_of_twelve },
    { "move_16e", 0x0C08CF90u, vf3_cpu_move_16e },
    { "close_guard", 0x0C08D000u, vf3_cpu_close_guard },
    { "move_e9", 0x0C08D0AAu, vf3_cpu_move_e9 },
    { "advance", 0x0C08D0EEu, vf3_cpu_advance },
    { "variant", 0x0C08D240u, vf3_cpu_variant },
    { "course", 0x0C08D460u, vf3_cpu_course },
    { "pressure", 0x0C08D512u, vf3_cpu_pressure },
    { "rate", 0x0C08D60Au, 0 },
    { "init_first", 0x0C08B644u, 0 },
    { "init_second", 0x0C08B664u, 0 }
};
#define ROUTINES (sizeof routines / sizeof routines[0])
#define CASES 1000u

static uint8_t *image;
static size_t image_size;

typedef struct {
    uint8_t *code;
    uint8_t *ram; /* a whole-RAM snapshot, in place of the windows */
    uint8_t obj[OBJ_LEN], seed[SEED_LEN], stack[STACK_LEN];
    vf3_ram_win wins[4];
    vf3_ram_map map;
    unsigned side; /* which fighter `self` is */
} guest;

static uint8_t *at(guest *g, uint32_t address)
{
    if (g->ram) return g->ram + (address - RAM_BASE);
    if (address - OBJ_BASE < OBJ_LEN) return g->obj + (address - OBJ_BASE);
    if (address - IMAGE_BASE < image_size) return g->code + (address - IMAGE_BASE);
    return g->seed + (address - SEED_BASE);
}

/* The sound the translation asks for, in place of the sound code. */
static uint16_t heard;

static int sound_hook(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram,
                      int *handled)
{
    (void)ram;
    if (entry != SOUND_ENTRY) return 0;
    heard = (uint16_t)s->v[4];
    s->pc = s->v[16];
    *handled = 1;
    return 1;
}

static void put(guest *g, uint32_t address, uint32_t value, unsigned bytes)
{
    memcpy(at(g, address), &value, bytes);
}

static uint8_t *guest_byte(void *context, uint32_t address)
{
    return at(context, address);
}

/* Read or write every field the handlers see: the brain, the fighters and the
 * globals through the table the engine also uses (cpu_ai_guest.c), then the
 * task's stack context. */
static void transfer(guest *g, int write, vf3_cpu_brain *b, vf3_cpu_context *c,
                     vf3_cpu_fighter *self, vf3_cpu_fighter *opponent, vf3_cpu_env *env)
{
    const vf3_cpu_guest_bases where = {
        BRAIN, SELF, OPPONENT, bases.control0, bases.control1
    };

    vf3_cpu_guest_transfer(guest_byte, g, write, &where, b, self, opponent, env);
#define FIELD(field, address) \
    do { \
        if (write) memcpy(at(g, address), &(field), sizeof(field)); \
        else memcpy(&(field), at(g, address), sizeof(field)); /* little-endian host */ \
    } while (0)
    FIELD(c->flags, CTX + 0u);
    FIELD(c->character, CTX + 8u);
    FIELD(c->flags16, CTX + 16u);
    FIELD(c->flags20, CTX + 20u);
    FIELD(c->flags28, CTX + 28u);
    FIELD(c->value36, CTX + 36u);
    FIELD(c->value44, CTX + 44u);
    FIELD(c->move, CTX + 52u);
    FIELD(c->buttons, CTX + 56u);
    FIELD(c->duration, CTX + 60u);
    FIELD(c->step, CTX + 64u);
#undef FIELD
}

static void put_float(guest *g, uint32_t address, float value)
{
    memcpy(at(g, address), &value, sizeof value);
}

static uint32_t mix(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state >> 8;
}

/* Snapshots of the original machine: a 59-word register header, then main RAM,
 * every word stored in 64 bits (see tools/cpu_ai_snapshot.py). */
#define SNAPSHOT_HEADER 59u

static int load_snapshot(const char *path, uint8_t *ram, uint32_t *r4)
{
    FILE *file = fopen(path, "rb");
    uint64_t header[SNAPSHOT_HEADER], block[4096];
    uint32_t at_ = 0;

    if (!file) return 0;
    if (fread(header, 8, SNAPSHOT_HEADER, file) != SNAPSHOT_HEADER) at_ = RAM_LEN + 1u;
    while (at_ < RAM_LEN) {
        const size_t got = fread(block, 8, 4096, file);
        if (!got) break;
        for (size_t i = 0; i < got && at_ < RAM_LEN; ++i, at_ += 4u) {
            const uint32_t word = (uint32_t)block[i];
            memcpy(ram + at_, &word, 4); /* little-endian host */
        }
    }
    fclose(file);
    if (r4) *r4 = (uint32_t)header[5];
    return at_ == RAM_LEN;
}

static uint32_t word_at(const uint8_t *ram, uint32_t address)
{
    uint32_t value;
    memcpy(&value, ram + ((address & 0x1FFFFFFFu) - RAM_BASE), 4);
    return value;
}

/* 0x8C08B832 steps the second fighter: what the port's step writes must be
 * what the original machine wrote between its entry and its epilogue. */
static int run_snapshots(const char *directory)
{
    static guest entry;
    uint8_t *exit_ram = malloc(RAM_LEN);
    unsigned pairs = 0, bad = 0, pressed = 0, behaviours = 0;

    static uint8_t mothead[0x40000];
    size_t mothead_size = 0;
    unsigned fighters = 0, strays = 0;
    FILE *table = fopen("extract/gamedata/MOTHEAD.BIN", "rb");

    if (table) {
        mothead_size = fread(mothead, 1, sizeof mothead, table);
        fclose(table);
    }
    entry.ram = malloc(RAM_LEN);
    if (!entry.ram || !exit_ram || !mothead_size) return 1;
    for (unsigned hit = 0; hit < 100000u; ++hit) {
        char path[1024];
        uint32_t brain_at = 0;
        vf3_cpu_brain brain;
        vf3_cpu_context context;
        vf3_cpu_fighter self, opponent;
        vf3_cpu_env env = { .rom = { image, image_size, 0 } };
        struct { const char *name; uint32_t base, len; } checked[4];

        snprintf(path, sizeof path, "%s/reference_state.bin.8c08b834.%06u", directory, hit);
        if (!load_snapshot(path, entry.ram, &brain_at)) continue;
        snprintf(path, sizeof path, "%s/reference_state.bin.8c08b884.%06u", directory, hit);
        if (!load_snapshot(path, exit_ram, 0)) continue;

        bases.brain = brain_at & 0x1FFFFFFFu;
        bases.self = word_at(entry.ram, 0x0C29BB98u) & 0x1FFFFFFFu;
        bases.opponent = word_at(entry.ram, 0x0C29BB94u) & 0x1FFFFFFFu;
        bases.control0 = word_at(entry.ram, 0x0C29BBACu) & 0x1FFFFFFFu;
        bases.control1 = word_at(entry.ram, 0x0C29BBB0u) & 0x1FFFFFFFu;
        bases.context = RAM_BASE; /* the guest keeps it on its stack */

        memset(&context, 0, sizeof context);
        env.side = 1;
        transfer(&entry, 0, &brain, &context, &self, &opponent, &env);
        vf3_cpu_step(&brain, &self, &opponent, &env);
        transfer(&entry, 1, &brain, &context, &self, &opponent, &env);
        ++pairs;
        behaviours |= 1u << (brain.behaviour & 31u);
        pressed += self.pad != 0;

        /* The motion's record explains both fighters' transition words. */
        for (unsigned f = 0; f < 2; ++f) {
            const uint32_t actor = f ? bases.opponent : bases.self;
            const uint16_t motion = (uint16_t)word_at(entry.ram, actor + 60u);
            vf3_motion_header header;
            if (!vf3_motion_header_read(mothead, mothead_size, motion,
                                        word_at(entry.ram, 0x0C29B868u), &header))
                continue;
            ++fighters;
            if (header.transition != word_at(entry.ram, actor + 0x1A04u)) ++strays;
        }

        checked[0].name = "brain"; checked[0].base = bases.brain; checked[0].len = 0x88u;
        checked[1].name = "self"; checked[1].base = bases.self; checked[1].len = 0x23A8u;
        checked[2].name = "foe"; checked[2].base = bases.opponent; checked[2].len = 0x23A8u;
        checked[3].name = "seed"; checked[3].base = SEED; checked[3].len = 4u;
        for (unsigned w = 0; w < 4; ++w) {
            unsigned i = 0;
            const uint8_t *ours = entry.ram + (checked[w].base - RAM_BASE);
            const uint8_t *want = exit_ram + (checked[w].base - RAM_BASE);
            while (i < checked[w].len && ours[i] == want[i]) ++i;
            if (i == checked[w].len) continue;
            fprintf(stderr, "cpu_ai: snapshot %u: %s +0x%x is %02x, want %02x (rom errors %u)\n",
                    hit, checked[w].name, i, ours[i], want[i], env.rom.errors);
            ++bad;
            break;
        }
    }
    printf("cpu_ai: %u snapshot pairs, %u differ, pad held in %u, behaviour mask %04x - %s\n",
           pairs, bad, pressed, behaviours, pairs && !bad ? "PASS" : "FAIL");
    printf("cpu_ai: motion record gives +0x1A04 in %u of %u fighter states\n",
           fighters - strays, fighters);
    if (strays || !fighters) bad += 1;
    free(exit_ram);
    free(entry.ram);
    return !pairs || bad;
}

/* Random memory everywhere, then the fields that steer a branch are drawn
 * from values on both sides of it. */
static void build(guest *g, unsigned routine, unsigned n)
{
    static const uint16_t moves[] = { 0x00E9, 0x00EB, 0x0001, 0x0093 };
    static const uint16_t motions[] = { 0x062D, 0x062E, 0x0631, 0x0632, 0x0336,
                                        0x0337, 0x033C, 0x033D, 0x0630, 0x033A };
    static const uint8_t classes[] = { 0, 0, 1, 2, 5, 6 };
    static const float distances[] = { 1.0f, 2.0f, 2.5f, 5.0f, 5.5f, 9.0f };
    static const int16_t healths[] = { -3, 0, 9, 10, 11, 12, 13, 200 };
    uint32_t random = n * 2654435761u + routine;
#define ONE_OF(list) (list[mix(&random) % (sizeof list / sizeof list[0])])
#define BELOW(limit) (mix(&random) % (limit))

    for (unsigned i = 0; i < OBJ_LEN; ++i) g->obj[i] = (uint8_t)mix(&random);
    memset(g->seed, 0, sizeof g->seed);
    memset(g->stack, 0, sizeof g->stack);
    put(g, SEED, mix(&random) * 977u, 4);
    put(g, STAGE, 1u + BELOW(6u), 1); /* 1..3 force the hold */
    const uint32_t course = BELOW(12u);
    const int period = (int8_t)image[0x0C0FA71Eu - IMAGE_BASE + course];
    put(g, COURSE, course, 1);
    put(g, RANK, BELOW(8u) == 7u ? 0x80u : BELOW(7u), 1);
    put(g, BRAIN + 38, BELOW(2u) ? (uint32_t)(period * ((int)BELOW(5u) - 2)) : BELOW(25u) - 12u, 2);
    put(g, BRAIN + 44, BELOW(20u), 1);
    put(g, BRAIN + 48, 1u + BELOW(n % 7 ? 4u : 255u), 1);
    put(g, BRAIN + 72, BELOW(3u), 1);
    put(g, BRAIN + 74, ONE_OF(moves), 2);
    put(g, BRAIN + 78, BELOW(4u) == 3u ? 43u : BELOW(3u), 1); /* 43 * 6 wraps to row 2 */
    put(g, BRAIN + 79, BELOW(6u) - 2u, 1);
    /* 0x3F and 0x46 also end by either marker alone */
    put(g, BRAIN + 40, BELOW(2u) ? ONE_OF(moves) : BELOW(2u) ? 0x3Fu : 0x46u, 2);
    put(g, CTX + 8, BELOW(12u), 1);
    put_float(g, CTX + 36, ONE_OF(distances));
    put(g, CTX + 52, ONE_OF(moves), 4);
    put(g, CTX + 64, BELOW(4u), 4);
    put(g, CTX + 72, SELF, 4);
    put(g, CTX + 76, OPPONENT, 4);
    put(g, SELF + 97, BELOW(12u), 1);
    put_float(g, SELF + 0x140C, ONE_OF(distances));
    put_float(g, SELF + 0x1410, ONE_OF(distances));
    if (BELOW(2u)) put(g, SELF + 0x1A7C, mix(&random) & ~0xCC00u, 4);
    put(g, OPPONENT + 0x3C, BELOW(3u) ? ONE_OF(motions) : 0x0100u, 2);
    put(g, OPPONENT + 97, BELOW(12u), 1);
    put(g, OPPONENT + 100, BELOW(30u), 2);
    put(g, OPPONENT + 102, BELOW(30u) - 4u, 2);
    put(g, OPPONENT + 0x1A21u, ONE_OF(classes), 1);
    put(g, OPPONENT + 0x1BCEu, (uint16_t)ONE_OF(healths), 2);
#undef ONE_OF
#undef BELOW

    g->wins[0] = (vf3_ram_win){ .base = IMAGE_BASE, .len = (uint32_t)image_size, .data = g->code };
    g->wins[1] = (vf3_ram_win){ .base = OBJ_BASE, .len = OBJ_LEN, .data = g->obj };
    g->wins[2] = (vf3_ram_win){ .base = SEED_BASE, .len = SEED_LEN, .data = g->seed };
    g->wins[3] = (vf3_ram_win){ .base = STACK_BASE, .len = STACK_LEN, .data = g->stack };
    memset(&g->map, 0, sizeof g->map);
    g->map.wins = g->wins;
    g->map.n = 4;
    g->side = 0;
}

/* Sparse random bits: the rules test single flags, most of them "not set". */
static uint32_t sparse(uint32_t *random)
{
    uint32_t value = (mix(random) << 16) ^ mix(random);
    const uint32_t thin = mix(random) % 4u;
    for (uint32_t i = 0; i < thin; ++i) value &= (mix(random) << 16) ^ mix(random);
    return value;
}

/* The state behind the adaptive level and the difficulty row, on top of
 * build(). */
static void build_level(guest *g, unsigned n)
{
    static const uint16_t values[] = { 0, 1, 84, 85, 100, 101, 119, 120, 121,
                                       200, 0x7FFF, 0x8000, 0xFFFF };
    static const uint8_t runs[] = { 0, 0, 0, 1, 0x80, 0xFF };
    static const uint8_t sessions[] = { 0, 0, 1, 1, 2, 0xFF };
    uint32_t random = n * 3266489917u + 5u;
#define ONE_OF(list) (list[mix(&random) % (sizeof list / sizeof list[0])])
#define BELOW(limit) (mix(&random) % (limit))

    g->side = BELOW(2u);
    put(g, GLOBALS + 16u, g->side ? OPPONENT : SELF, 4);
    put(g, GLOBALS + 20u, g->side ? SELF : OPPONENT, 4);
    put(g, GLOBALS + 40u, bases.control0, 4);
    put(g, GLOBALS + 44u, bases.control1, 4);
    put(g, bases.control0, BELOW(2u) ? 0x0Au : 0u, 4);
    put(g, bases.control1, BELOW(2u) ? 0x0Au : 0u, 4);

    /* mostly small counts, so the level takes every value; a few huge ones
     * make the differences wrap */
    for (unsigned i = 88u; i <= 124u; i += 4u) {
        const uint32_t limit = i == 100u || i == 120u ? 3u
                             : i == 104u || i == 124u ? 60u : 700u;
        put(g, BRAIN + i, BELOW(20u) == 0u ? 0xFFFFFFFFu - BELOW(3u) : BELOW(limit), 4);
    }
    put_float(g, BRAIN + 80u, (float)BELOW(4096u) / 1024.0f);
    put_float(g, BRAIN + 128u, BELOW(8u) == 0u ? -(float)BELOW(64u) / 8.0f
                                                 : (float)BELOW(4096u) / 1024.0f);
    put(g, BRAIN + 0x84u, BELOW(2u), 1);

    for (unsigned f = 0; f < 2; ++f) {
        const uint32_t base = f ? OPPONENT : SELF;
        const uint16_t value = BELOW(4u) ? ONE_OF(values) : (uint16_t)BELOW(200u);
        put(g, base + 0x224Au, value, 2);
        put(g, base + 0x2277u, ONE_OF(runs), 1);
        put(g, base + 97u, BELOW(3u) ? BELOW(13u) : 7u, 1);
        if (BELOW(2u)) *at(g, base + 0x48u + 1u) |= 0x80u; /* +72 bit 0x8000 */
        if (f == 0 && BELOW(3u) == 0u) put(g, BRAIN + 84u, value, 4); /* unchanged */
    }

    for (unsigned i = 0; i < 4; ++i) put(g, PHASE + 0x304u + 2u * i, mix(&random), 2);
    put(g, PHASE + 0x310u, ONE_OF(sessions), 1);
    put(g, PHASE + 0x311u, BELOW(4u), 1);
    put(g, PHASE + 0x312u, mix(&random), 1);
    put(g, PHASE + 0x314u, BELOW(3u) == 0u ? 0u : BELOW(12u) - 1u, 1);
    put(g, PHASE + 0x31Cu, BELOW(11u) - 1u, 1);
    put(g, RANK, BELOW(8u) == 0u ? 0xFFu : BELOW(7u), 1);
    put(g, SETTING, BELOW(5u), 1);
    put(g, 0x0C29BCCCu, BELOW(2u) ? 0x20000u : 0u, 4);
#undef ONE_OF
#undef BELOW
}

/* A whole frame: build() plus every gate, flag and counter of the decision
 * layer. */
static void build_step(guest *g, unsigned n)
{
    static const float distances[] = { 1.0f, 1.7f, 2.2f, 2.7f, 3.5f, 6.0f };
    static const uint32_t phases[] = { 0x10000000u, 0x20000000u, 0x01000000u,
                                       0x02000000u, 0x30000000u, 0u };
    static const uint8_t stages[] = { 0, 1, 2, 3, 5, 6, 11 };
    uint32_t random = n * 2246822519u + 77u;
#define ONE_OF(list) (list[mix(&random) % (sizeof list / sizeof list[0])])
#define BELOW(limit) (mix(&random) % (limit))

    build(g, 0, n);
    build_level(g, n);
    const uint32_t mode = BELOW(6u) == 0u ? 1u : BELOW(5u) == 0u ? 2u
                        : BELOW(8u) == 0u ? 3u : 0u;
    /* the stepped side's control word can stop the step */
    put(g, g->side ? bases.control1 : bases.control0, BELOW(40u) == 0u ? 2u : 0u, 4);
    put(g, 0x0C29BCC0u, BELOW(40u) == 0u ? (BELOW(2u) ? 1u : 0x80000u) : 0u, 4);
    put(g, 0x0C29BCCCu, BELOW(mode == 2u ? 2u : 4u) == 0u ? 0x20000u : 0u, 4);
    put(g, PHASE, ONE_OF(phases), 4);
    put(g, PHASE + 4u, BELOW(3u) << 22, 4);
    put(g, PHASE + 0x311u, mode, 1);
    put(g, STAGE, ONE_OF(stages), 1);

    for (unsigned i = 46u; i < 62u; ++i) put(g, BRAIN + i, 1u + BELOW(4u), 1);
    put(g, BRAIN + 16u, sparse(&random) & 0x3Fu, 4);
    put(g, BRAIN + 20u, BELOW(2u) ? BELOW(3u) : BELOW(50u) - 2u, 2);
    put(g, BRAIN + 22u, BELOW(3u), 2);
    put(g, BRAIN + 24u, BELOW(3u) == 0u ? BELOW(4u) - 1u : 0u, 2);
    put(g, BRAIN + 30u, BELOW(3u) == 0u ? BELOW(20u) : 0u, 2);
    put(g, BRAIN + 32u, BELOW(5u), 2);
    put(g, BRAIN + 34u, BELOW(2u) ? BELOW(130u) : 63u + 64u * BELOW(3u), 2);
    put(g, BRAIN + 36u, BELOW(2u) ? BELOW(9u) : 0xFFFFu, 2);
    put(g, BRAIN + 64u, BELOW(mode == 1u ? 15u : 16u), 1);
    put(g, BRAIN + 0x84u, BELOW(2u), 1);
    put(g, BRAIN + 0x85u, BELOW(6u) == 5u ? 255u : BELOW(5u), 1);
    put(g, BRAIN + 0x86u, 36u + BELOW(5u), 1);

    for (unsigned f = 0; f < 2; ++f) {
        const uint32_t base = f ? OPPONENT : SELF;
        put(g, base + 0u, sparse(&random), 4);
        put(g, base + 0x3Bu, BELOW(2u) ? 16u + BELOW(3u) : 26u, 1);
        put(g, base + 62u, BELOW(8u), 2);
        put(g, base + 0x48u, sparse(&random), 4);
        put(g, base + 0x4Cu, sparse(&random), 4);
        put(g, base + 0x50u, sparse(&random), 4);
        put_float(g, base + 0x5Cu, ONE_OF(distances));
        put(g, base + 30u, BELOW(2u) ? BELOW(0x3000u) : mix(&random), 2);
        put(g, base + 106u, BELOW(2u) ? BELOW(0x900u) : mix(&random), 2);
        put(g, base + 0x1394u, BELOW(2u) ? BELOW(0x900u) : mix(&random), 2);
        put_float(g, base + 0x140Cu, ONE_OF(distances));
        put_float(g, base + 0x1410u, ONE_OF(distances));
        put(g, base + 0x1A04u, sparse(&random), 4);
        put(g, base + 0x1A0Cu, BELOW(20u), 2);
        put(g, base + 0x1A21u, BELOW(3u), 1);
        put(g, base + 0x1B98u, BELOW(2u), 4);
        put(g, base + 0x1BCEu, BELOW(2u) ? BELOW(40u) - 4u : mix(&random), 2);
    }
    put(g, SELF + 97u, BELOW(13u), 1);
    put(g, OPPONENT + 97u, BELOW(13u), 1);

    /* Boundaries that uniform bits almost never land on. */
    switch (BELOW(8u)) {
    case 0: /* the turn limit of 0x8C08C578 */
        put(g, OPPONENT + 0x1394u, 0x1000u + 0x7FFu + BELOW(3u), 2);
        put(g, OPPONENT + 106u, 0x1000u, 2);
        break;
    case 1: /* the two thresholds of the burst answer: a fighter already
             * reacting, a long burst, and every earlier rule refusing */
        put(g, BRAIN + 64u, 2u, 1);
        put(g, BRAIN + 34u, 0x5Fu + BELOW(8u), 2);
        put(g, BRAIN + 0x85u, 3u + BELOW(3u), 1);
        put(g, BRAIN + 0x86u, 37u + BELOW(3u), 1);
        put(g, OPPONENT + 0x1B98u, 1u, 4);
        put(g, SELF + 102u, 4u + BELOW(4u), 2);
        *at(g, OPPONENT + 0x1A04u + 2u) |= 0x80u;
        *at(g, OPPONENT + 0x48u + 2u) &= (uint8_t)~0x80u; /* +72 bit 23 */
        *at(g, OPPONENT + 0x48u + 3u) |= 0x20u;           /* +72 bit 29 */
        *at(g, SELF + 0x48u + 1u) &= (uint8_t)~0x90u;     /* +72 bits 12, 15 */
        *at(g, SELF + 0x48u + 2u) |= 0x02u;               /* +72 bit 17 */
        *at(g, SELF + 0x4Cu + 2u) &= (uint8_t)~0x30u;     /* +76 bits 20, 21 */
        *at(g, SELF + 0x50u + 1u) &= (uint8_t)~0x18u;     /* +80 bits 11, 12 */
        *at(g, SELF + 0x50u + 2u) &= (uint8_t)~0xA0u;     /* +80 bits 21, 23 */
        put(g, PHASE, 0x10000000u, 4);
        put(g, PHASE + 0x311u, 0u, 1);
        break;
    case 2: /* who may answer a low profile */
        *at(g, OPPONENT + 0x48u + 3u) |= 0x10u;
        *at(g, SELF + 0x50u + 3u) |= 0x80u;
        put(g, SELF + 97u, 2u + BELOW(5u), 1);
        break;
    default:
        break;
    }
    /* Mode 1 answers with the course behaviour, whose tables only cover stages
     * 1..6.  Stages 0 and 11 reach it through the mode 1 rules alone. */
    if (mode == 1u) {
        const uint8_t stage = *at(g, STAGE);
        const int mode_rules = *at(g, 0x0C29BCCEu) != 0;
        if (stage == 0u || stage == 11u) {
            if (!mode_rules) put(g, STAGE, 1u + BELOW(6u), 1);
            if (*at(g, BRAIN + 64u) == 3u) put(g, BRAIN + 64u, 2u, 1);
            if (mode_rules) *at(g, SELF + 0x4Du) &= (uint8_t)~0x20u;
        }
    }
#undef ONE_OF
#undef BELOW
}

static unsigned committed[2][16];
static unsigned raised; /* cases whose level went up */

static int run_step(guest *ref, guest *port, unsigned n)
{
    vf3_matrix_state s;
    vf3_cpu_brain brain;
    vf3_cpu_context context;
    vf3_cpu_fighter self, opponent;
    vf3_cpu_env env = { .rom = { image, image_size, 0 } };

    build_step(ref, n);
    build_step(port, n);

    memset(&s, 0, sizeof s);
    s.v[4] = BRAIN;
    s.v[15] = STACK_BASE + 0x800u;
    s.v[16] = RETURN_PC;
    s.v[18] = 0x00040001u;
    s.budget = 4000000u;
    heard = 0;
    if (!vf3_matrix_family(ref->side ? STEP_ENTRY_1 : STEP_ENTRY, &s, &ref->map) ||
        ref->map.oob) {
        fprintf(stderr, "cpu_ai: step %u: reference failed (pc %08x failed %08x oob %u)\n",
                n, s.pc, s.failed_pc, ref->map.oob);
        return 0;
    }

    memset(&context, 0, sizeof context);
    env.side = (uint8_t)port->side;
    transfer(port, 0, &brain, &context, &self, &opponent, &env);
    vf3_cpu_step(&brain, &self, &opponent, &env);
    transfer(port, 1, &brain, &context, &self, &opponent, &env);
    if (env.rom.errors || env.sound != heard) {
        fprintf(stderr, "cpu_ai: step %u: rom errors %u, sound %04x want %04x\n", n,
                env.rom.errors, env.sound, heard);
        return 0;
    }
    raised += heard != 0;
    for (unsigned w = 1; w < 3; ++w) {
        for (unsigned i = 0; i < ref->wins[w].len; ++i) {
            const uint32_t address = ref->wins[w].base + i;
            if (ref->wins[w].data[i] != port->wins[w].data[i]) {
                fprintf(stderr, "cpu_ai: step %u: %08x is %02x, want %02x\n", n, address,
                        port->wins[w].data[i], ref->wins[w].data[i]);
                if (getenv("CPU_AI_DEBUG")) {
                    static const unsigned at_[] = { 22, 24, 20, 40, 44, 45, 64, 65, 72, 74 };
                    for (unsigned k = 0; k < 10; ++k)
                        fprintf(stderr, "brain+%u port %02x ref %02x\n", at_[k],
                                *at(port, BRAIN + at_[k]), *at(ref, BRAIN + at_[k]));
                    fprintf(stderr, "mode %u rank %d sys %08x phase %08x/%08x flags %08x\n",
                            env.mode, env.rank, env.system_flags, env.phase_flags,
                            env.phase_flags4, brain.flags16);
                }
                return 0;
            }
        }
    }
    if (brain.phase <= 1 && brain.dispatched < 16u)
        ++committed[env.mode == 1][brain.dispatched];
    return 1;
}

static int run_case(guest *ref, guest *port, unsigned routine, unsigned n)
{
    const routine_info *info = &routines[routine];
    const int is_random = !strcmp(info->name, "random");
    const int is_reader = !strcmp(info->name, "read_step");
    const int is_rate = !strcmp(info->name, "rate");
    const int is_init = !strncmp(info->name, "init_", 5);
    vf3_matrix_state s;
    vf3_cpu_brain brain;
    vf3_cpu_context context;
    vf3_cpu_fighter self, opponent;
    vf3_cpu_env env = { .rom = { image, image_size, 0 } };
    uint32_t drawn = 0;

    build(ref, routine, n);
    build(port, routine, n);
    if (is_rate || is_init) {
        build_level(ref, n);
        build_level(port, n);
    }

    memset(&s, 0, sizeof s);
    s.v[4] = is_reader ? CTX : is_rate ? PHASE : BRAIN;
    s.v[5] = is_rate ? BRAIN : CTX;
    s.v[15] = STACK_BASE + 0x800u;
    s.v[16] = RETURN_PC;
    s.v[18] = 0x00040001u;
    s.budget = 4000000u;
    heard = 0;
    if (!vf3_matrix_family(info->entry, &s, &ref->map) || ref->map.oob) {
        fprintf(stderr, "cpu_ai: %s %u: reference failed (pc %08x failed %08x oob %u)\n",
                info->name, n, s.pc, s.failed_pc, ref->map.oob);
        return 0;
    }

    env.side = (uint8_t)port->side;
    transfer(port, 0, &brain, &context, &self, &opponent, &env);
    context.self = &self;
    context.opponent = &opponent;
    if (info->run)
        info->run(&brain, &context, &env);
    else if (is_reader)
        vf3_cpu_read_step(&context, &env.rom);
    else if (is_rate)
        vf3_cpu_rate(&brain, &context, &env);
    else if (is_init)
        vf3_cpu_init(&brain, &env);
    else
        drawn = vf3_cpu_random(&env.seed);
    transfer(port, 1, &brain, &context, &self, &opponent, &env);

    if (env.rom.errors || (is_random && drawn != s.v[0]) || env.sound != heard) {
        fprintf(stderr, "cpu_ai: %s %u: rom errors %u, drawn %04x want %04x, sound %04x want %04x\n",
                info->name, n, env.rom.errors, drawn, s.v[0], env.sound, heard);
        return 0;
    }
    raised += heard != 0;
    for (unsigned w = 1; w < 3; ++w) {
        for (unsigned i = 0; i < ref->wins[w].len; ++i) {
            /* the task's own entry point, which the caller of init stores */
            if (is_init && ref->wins[w].base + i - (BRAIN + 12u) < 4u) continue;
            if (ref->wins[w].data[i] != port->wins[w].data[i]) {
                fprintf(stderr, "cpu_ai: %s %u: %08x is %02x, want %02x\n", info->name,
                        n, ref->wins[w].base + i, port->wins[w].data[i], ref->wins[w].data[i]);
                return 0;
            }
        }
    }
    return 1;
}

int main(int argc, char **argv)
{
    const int snapshots = argc > 2 && !strcmp(argv[1], "--snapshots");
    const char *path = argc > 1 && !snapshots ? argv[1] : "extract/exe/1ST_READ.unsc.bin";
    FILE *file = fopen(path, "rb");
    static guest ref, port;
    unsigned cases = 0;

    if (!file) {
        fprintf(stderr, "cpu_ai: cannot open %s\n", path);
        return 77;
    }
    image = malloc(0x200000u);
    image_size = image ? fread(image, 1, 0x200000u, file) : 0;
    fclose(file);
    ref.code = malloc(image_size);
    port.code = malloc(image_size);
    if (!image_size || !ref.code || !port.code) return 1;
    if (snapshots) return run_snapshots(argv[2]);
    memcpy(ref.code, image, image_size);
    memcpy(port.code, image, image_size);

    unsigned failed = 0;

    vf3_family_override = sound_hook;
    for (unsigned routine = 0; routine < ROUTINES; ++routine)
        for (unsigned n = 0; n < CASES; ++n, ++cases)
            if (!run_case(&ref, &port, routine, n)) {
                ++failed;
                break; /* one report per routine */
            }

    for (unsigned n = 0; n < STEP_CASES; ++n, ++cases)
        if (!run_step(&ref, &port, n)) {
            ++failed;
            break;
        }
    for (unsigned id = 0; id < 15; ++id)
        if (!failed && !committed[0][id]) {
            fprintf(stderr, "cpu_ai: behaviour %u never dispatched\n", id);
            ++failed;
        }
    if (!failed && !raised) {
        fprintf(stderr, "cpu_ai: the level never went up\n");
        ++failed;
    }

    printf("cpu_ai: %u differential cases, %u routines, %u level rises - %s\n", cases,
           (unsigned)ROUTINES + 1u, raised, failed ? "FAIL" : "PASS");
    return failed != 0;
}
