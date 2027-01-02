/* Retail CPU opponent AI: how hard it plays.  docs/re/cpu_ai_recon.md.
 *
 * A new CPU task takes one 16-byte row of odds (0x8C08B730), picked by the
 * difficulty option and a rank.  In mode 2 the rank is the "adaptive level",
 * which 0x8C08D60A raises while the fights go on. */
#include "game_bytes.h"
#include "cpu_ai.h"

#include <fenv.h>
#include <string.h>

#define IMAGE_BASE 0x0C010000u
#define ODDS_TABLES 0x0C0F78E4u     /* per setting: 16 bytes per rank */
#define MODE_PATHS 0x00020000u      /* of system_flags */
#define LEVEL_UP_SOUND 0x00A1u

/* The game's own constants: both are just below the decimal value. */
#define TENTH 0x1.999998p-4f /* 0x3DCCCCCC */
#define FIFTH 0x1.999998p-3f /* 0x3E4CCCCC */

/* The game's FPU rounds toward zero.  The volatile operands keep each
 * operation at run time, under the rounding mode set around it. */
static float add(float a, float b)
{
    volatile float x = a, y = b, result = x + y;
    return result;
}

static float multiply(float a, float b)
{
    volatile float x = a, y = b, result = x * y;
    return result;
}

static float divide(float a, float b)
{
    volatile float x = a, y = b, result = x / y;
    return result;
}

static float to_float(int32_t value)
{
    volatile int32_t x = value;
    volatile float result = (float)x;
    return result;
}

/* 0x8C08B684 */
static void reset_task(vf3_cpu_brain *brain, vf3_cpu_env *env)
{
    brain->side = (env->control[0] & 2u) ? 0u : 1u;
    brain->flags16 = 0;
    brain->hold = 0;
    brain->countdown = 0;
    brain->wait = 0;
    brain->still = 0;
    brain->timer30 = 0;
    brain->roll = 0;
    brain->ready = 0;
    brain->counter = 0;
    brain->move = 0;
    brain->index = 0;
    brain->buttons = 0;
    brain->behaviour = 0;
    brain->dispatched = 0;
    brain->behaviour_bit = 0;
    brain->phase = 0;
    brain->queued_move = 0x00E9u;
    brain->pick = 0;
    brain->level = 0;
    brain->burst = 0;
    brain->long_burst = 0;

    if (env->new_session != 1u) return;
    env->adaptive_level = 0;
    env->new_session = 0;
    brain->combo_score = 0.0f;
    brain->raise_bonus = 0.0f;
    memset(brain->foe_frames, 0, sizeof brain->foe_frames);
    memset(brain->own_frames, 0, sizeof brain->own_frames);
    brain->foe_run = brain->foe_runs = 0;
    brain->own_run = brain->own_runs = 0;
}

/* 0x8C08B730.  In the mode paths the rank comes from the ladder, or in mode 2
 * from the adaptive level, at the hardest setting. */
void vf3_cpu_load_odds(vf3_cpu_brain *brain, vf3_cpu_env *env)
{
    vf3_cpu_ai_rom *const rom = &env->rom;
    uint8_t setting = env->setting;
    int32_t rank = env->rank;

    brain->level = (int8_t)setting;
    if (env->system_flags & MODE_PATHS) {
        rank = env->ladder_rank;
        env->rank = env->ladder_rank;
        if (env->mode == 2u) {
            rank = env->adaptive_level + 1;
            setting = 4u;
            brain->level = 4;
        } else {
            env->mode = rank == 0;
        }
    }

    const uint32_t slot = ODDS_TABLES + (uint32_t)setting * 4u - IMAGE_BASE;
    uint32_t row = 0;

    if ((size_t)slot + 4u > rom->size) {
        ++rom->errors;
        return;
    }
    for (unsigned i = 0; i < 4; ++i) row |= game_program(rom->data, (uint32_t)slot + i) << (8u * i);
    row += (uint32_t)rank * 16u - IMAGE_BASE;
    if ((size_t)row + 16u > rom->size) {
        ++rom->errors;
        return;
    }
    for (uint32_t i = 0; i < sizeof brain->odds; ++i)
        ((uint8_t *)brain->odds)[i] = (uint8_t)game_program(rom->data, row + i);
}

void vf3_cpu_init(vf3_cpu_brain *brain, vf3_cpu_env *env)
{
    reset_task(brain, env);
    vf3_cpu_load_odds(brain, env);
}

void vf3_cpu_track(const vf3_cpu_brain *brain, const vf3_cpu_context *context,
                   vf3_cpu_env *env)
{
    const unsigned foe = brain->side & 1u, own = foe ^ 1u;

    env->value_now[foe] = context->opponent->value224a;
    if (env->value_now[foe] > env->value_best[foe])
        env->value_best[foe] = env->value_now[foe];
    env->value_now[own] = context->self->value224a;
    if (env->value_now[own] > env->value_best[own])
        env->value_best[own] = env->value_now[own];
}

/* Frames a fighter has spent with each of three +72 bits. */
static void count_frames(uint32_t frames[3], uint32_t flags)
{
    if (flags & 0x00004000u) ++frames[0];
    if (flags & 0x00001000u) ++frames[1];
    if (flags & 0x00020000u) ++frames[2];
}

/* A run is over when +0x2277 goes back to zero. */
static void count_run(uint32_t *run, uint32_t *runs, int busy)
{
    if (busy) {
        ++*run;
    } else if (*run) {
        ++*runs;
        *run = 0;
    }
}

void vf3_cpu_rate(vf3_cpu_brain *brain, const vf3_cpu_context *context,
                  vf3_cpu_env *env)
{
    /* the guest takes both records from the globals, by brain->side */
    const int self_is_foe = (brain->side != 0u) == (env->side != 0u);
    const vf3_cpu_fighter *const foe = self_is_foe ? context->self : context->opponent;
    const vf3_cpu_fighter *const own = self_is_foe ? context->opponent : context->self;
    const uint32_t value = foe->value224a;
    const int rounding = fegetround();
    int32_t lead[3], level;
    float share, spread, total;

    count_frames(brain->foe_frames, foe->flags72);
    count_frames(brain->own_frames, own->flags72);
    /* Only the frames `own` has more of than `foe` count; with fewer, both
     * counts restart. */
    for (unsigned i = 0; i < 3; ++i) {
        lead[i] = (int32_t)(brain->own_frames[i] - brain->foe_frames[i]);
        if (lead[i] < 0) lead[i] = brain->foe_frames[i] = brain->own_frames[i] = 0;
    }

    fesetround(FE_TOWARDZERO);
    share = add(divide(to_float(lead[0]), 80.0f), divide(to_float(lead[1]), 200.0f));
    share = divide(add(share, divide(to_float(lead[2]), 200.0f)), 5.0f);

    if (brain->last_value != value) {
        brain->last_value = value;
        if (foe->character != 7u && value >= 85u)
            brain->combo_score = add(brain->combo_score, TENTH);
        if (value >= 120u)
            brain->combo_score = add(brain->combo_score, 0.5f);
        else if (value >= 101u)
            brain->combo_score = add(brain->combo_score, FIFTH);
    }

    count_run(&brain->foe_run, &brain->foe_runs, foe->flag2277 != 0);
    count_run(&brain->own_run, &brain->own_runs, own->flag2277 != 0);
    spread = multiply(to_float((int32_t)(brain->own_runs - brain->foe_runs)), TENTH);
    if (0.0f > spread) spread = 0.0f;

    total = add(add(add(share, brain->combo_score), spread), brain->raise_bonus);
    level = !(total >= 0.0f) ? 0 : total >= 8.0f ? 8 : (int32_t)total;

    if (level > env->adaptive_level && (own->flags72 & 0x00008000u)) {
        env->sound = LEVEL_UP_SOUND;
        env->adaptive_level = (int8_t)level;
        brain->raise_bonus = add(brain->raise_bonus, TENTH);
        env->level_raised = 1u;
    }
    fesetround(rounding);
}
