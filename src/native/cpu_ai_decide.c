/* Retail CPU opponent AI: what to do next.  docs/re/cpu_ai_recon.md.
 *
 * One frame for one fighter (0x8C08B7EE) folds both fighters' flags into a
 * context, steps a few timers, and lets a chain of rules replace the current
 * behaviour.  The first rule that fires wins.  The behaviour (cpu_ai.c) then
 * turns into a pad byte. */
#include "cpu_ai.h"

#include <string.h>

#define IMAGE_BASE 0x0C010000u
#define ODDS_TABLES 0x0C0F78E4u     /* per setting: 16 bytes per rank */
#define CHARACTER_MASKS 0x0C0F7960u /* per character: u32 */

/* Behaviour numbers, as indices into the two tables below. */
enum {
    RESET, IDLE, REACT, ANSWER, SPACING, MOVE_15F, MOVE_161, TIMED, TWO_PART,
    ONE_OF_TWELVE, VERSUS, MOVE_16E, CLOSE_GUARD, RANDOM_MOVE, MOVE_E9, VARIANT,
    BEHAVIOURS
};

/* 0x0C0F7548 */
static vf3_cpu_behaviour *const normal_table[BEHAVIOURS] = {
    vf3_cpu_reset, vf3_cpu_idle, vf3_cpu_react, vf3_cpu_answer,
    vf3_cpu_spacing, vf3_cpu_move_15f, vf3_cpu_move_161, vf3_cpu_timed,
    vf3_cpu_two_part, vf3_cpu_one_of_twelve, vf3_cpu_versus, vf3_cpu_move_16e,
    vf3_cpu_close_guard, vf3_cpu_random_move, vf3_cpu_move_e9, vf3_cpu_variant
};

/* 0x0C0F7588, used in mode 1.  It has one entry less. */
static vf3_cpu_behaviour *const mode1_table[BEHAVIOURS] = {
    vf3_cpu_reset, vf3_cpu_idle, vf3_cpu_react, vf3_cpu_course,
    vf3_cpu_pressure, vf3_cpu_move_15f, vf3_cpu_move_161, vf3_cpu_timed,
    vf3_cpu_two_part, vf3_cpu_move_161, vf3_cpu_versus, vf3_cpu_move_16e,
    vf3_cpu_close_guard, vf3_cpu_random_move, vf3_cpu_move_e9, 0
};

/* "1 in N": the guest's unsigned remainder is 0 for N = 0. */
static int one_in(vf3_cpu_env *env, uint32_t n)
{
    const uint32_t draw = vf3_cpu_random(&env->seed);
    return n == 0u || draw % n == 0u;
}

static int choose(vf3_cpu_context *context, uint32_t behaviour)
{
    context->value44 = behaviour;
    return 1;
}

static int attacking_motion(uint16_t motion)
{
    return motion == 0x0631u || (motion >= 0x0338u && motion <= 0x033Cu);
}

/* Both rules that need it require neither of these two context bits. */
static int free_to_act(const vf3_cpu_context *context)
{
    return (context->flags & (4u | 1u)) == 0u;
}

/* 0x8C08C722 */
static int rule_two_part(vf3_cpu_context *context)
{
    if ((context->flags & 1u) || !(context->flags12 & 0x8000u) ||
        (context->flags12 & 0x10000u))
        return 0;
    return choose(context, TWO_PART);
}

/* 0x8C08C48C */
static int rule_timed(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    if (!free_to_act(context) || !(context->flags28 & 0x00100000u) ||
        context->opponent->timer102 < 5 || !one_in(env, brain->odds[VF3_ODDS_TIMED]))
        return 0;
    return choose(context, TIMED);
}

/* 0x8C08C4EA */
static int rule_one_of_twelve(vf3_cpu_context *context)
{
    if (!free_to_act(context) || !(context->flags28 & 0x80000000u)) return 0;
    return choose(context, ONE_OF_TWELVE);
}

/* 0x8C08C6CA and 0x8C08C3A4 share their conditions, with another distance. */
static int rule_ranged(vf3_cpu_brain *brain, vf3_cpu_context *context, float range,
                       uint32_t behaviour)
{
    if (!free_to_act(context) || (context->flags16 & 0x00800000u) ||
        (context->flags28 & 0x80000000u) || (context->flags12 & 0x8000u) ||
        brain->timer30 != 0u || !(context->value36 > range) ||
        !(context->self->value140c > range))
        return 0;
    return choose(context, behaviour);
}

/* 0x8C08C50E */
static int rule_versus(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    uint32_t odds = brain->odds[VF3_ODDS_VERSUS];

    if (!(context->flags12 & 0x1000u) && !(context->flags20 & 0x00100000u)) {
        if (!(context->flags20 & 0x00200000u)) return 0;
        odds >>= 1;
        if (odds == 0u) odds = 1u;
    }
    if (!one_in(env, odds)) return 0;
    return choose(context, VERSUS);
}

/* 0x8C08C3FC */
static int rule_move_161(vf3_cpu_context *context)
{
    const vf3_cpu_fighter *const foe = context->opponent;

    if (!free_to_act(context) || !(context->flags16 & 0x00800000u) ||
        (context->flags12 & 0x8000u) || foe->frame62 > 4u ||
        (uint32_t)foe->length1a0c - foe->frame62 <= 7u || context->value36 > 1.8f ||
        !(context->value36 > 1.6f) || 2.0f > context->self->value1410)
        return 0;
    return choose(context, MOVE_161);
}

/* 0x8C08C578 */
static int rule_move_16e(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    const vf3_cpu_fighter *const foe = context->opponent;
    uint32_t press = brain->odds[VF3_ODDS_PRESS];
    int counter_hit;

    if (!free_to_act(context)) return 0;
    if (!(context->flags28 & 0x40000000u)) {
        int32_t turn = (int32_t)foe->angle1394 - foe->angle106;
        if (turn < 0) turn = -turn;
        if (turn >= 0x800) return 0;
    }

    counter_hit = !(context->flags16 & 0x20000000u) && attacking_motion(foe->motion);
    if (!counter_hit && (context->flags & 32u)) {
        if (brain->burst > 2u) return 0;
        counter_hit = 1;
    }
    if (counter_hit) {
        press >>= 1;
        if (press == 0u) press = 1u;
        if (!one_in(env, press)) return 0;
        return choose(context, MOVE_16E);
    }

    if (!one_in(env, press)) return 0;
    if (2.0f > context->self->value1410) {
        if (!one_in(env, brain->odds[VF3_ODDS_NEAR])) return 0;
    } else if (!(context->flags16 & 0x00800000u) || foe->frame62 > 4u ||
               (uint32_t)foe->length1a0c - foe->frame62 <= 7u) {
        return 0;
    }
    return choose(context, MOVE_16E);
}

/* 0x8C08C32C (and its tail 0x8C08C324) */
static int rule_burst(vf3_cpu_brain *brain, vf3_cpu_context *context)
{
    if (context->flags28 & 0x00A01800u) return choose(context, SPACING);
    if (brain->long_burst >= 38u && (context->opponent->flags1a04 & 0x00800000u) &&
        (uint32_t)(int32_t)context->self->timer102 <= 5u &&
        (context->flags16 & 0x20000000u))
        return choose(context, ANSWER);
    return choose(context, REACT);
}

/* 0x8C08BF06, the rule for the lower ranks. */
static int rule_react_low(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    const int already = context->value44 == REACT;

    if (already) {
        if ((context->flags & 32u) && brain->burst > 2u) return rule_burst(brain, context);
        if (!(context->flags & 16u)) return choose(context, REACT);
    }
    if (!(context->flags20 & 8u) && (context->flags12 & 0x00028000u)) return 0;
    if (!(context->flags16 & 0x00800000u) || (context->flags12 & 0x00800000u) ||
        (context->flags & 1u))
        return 0;
    if (!already && brain->burst > 2u) return choose(context, REACT);
    if (!one_in(env, brain->odds[VF3_ODDS_GUARD])) return 0;
    return choose(context, REACT);
}

/* 0x8C08BF9C, the rule for the higher ranks. */
static int rule_react_high(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    const int already = context->value44 == REACT;
    uint32_t odds;

    if (already) {
        if ((context->flags & 32u) && brain->burst > 2u) return rule_burst(brain, context);
        if (!(context->flags & 16u)) return choose(context, REACT);
    }
    if (!(context->flags20 & 8u)) {
        if (context->flags12 & 0x00028000u) return 0;
    }
    if ((context->flags20 & 8u) || !(context->flags & 2u)) {
        if ((context->flags12 & 0x00800000u) || !(context->flags16 & 0x00800000u)) return 0;
        if (!already && brain->burst > 2u) return choose(context, REACT);
    }
    odds = (context->flags20 & 8u) ? 1u : brain->odds[VF3_ODDS_GUARD];
    if (!one_in(env, odds)) return 0;
    return choose(context, REACT);
}

/* The characters that answer a low profile (flags72 bit 28). */
static int character_can(const vf3_cpu_fighter *self)
{
    const uint8_t c = self->character;

    if (self->flags80 & 0x80000000u) return c == 7 || c == 2 || c == 5;
    return c == 7 || c == 5 || c == 6 || c == 11 || c == 12 || c == 9;
}

/* The shared opening of 0x8C08C23C and 0x8C08D350. */
static int spacing_applies(const vf3_cpu_context *context, vf3_cpu_env *env)
{
    uint32_t at, mask = 0;

    if (!free_to_act(context)) return 0;
    if ((context->opponent->flags72 & 0x10000000u) && !character_can(context->self))
        return 0;
    at = CHARACTER_MASKS + context->character * 4u - IMAGE_BASE;
    if ((size_t)at + 4u > env->rom.size) {
        ++env->rom.errors;
        return 0;
    }
    for (unsigned i = 0; i < 4; ++i) mask |= (uint32_t)env->rom.data[at + i] << (8u * i);
    return (context->flags28 & mask) != 0u;
}

/* 0x8C08C23C */
static int rule_spacing(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    if (!spacing_applies(context, env)) return 0;
    if ((uint32_t)(int32_t)context->opponent->value1bce <= 20u && brain->long_burst < 38u &&
        !one_in(env, brain->odds[VF3_ODDS_SPACING]))
        return 0;
    return choose(context, SPACING);
}

/* 0x8C08C1B8 */
static int rule_random_move(vf3_cpu_brain *brain, vf3_cpu_context *context,
                            vf3_cpu_env *env)
{
    const uint8_t state = context->opponent->state3b;

    if (!(context->flags20 & 0x2000u) && (context->flags & 4u)) return 0;
    if ((context->flags & 1u) || brain->idle < brain->odds[VF3_ODDS_IDLE_MIN] ||
        context->self->value5c > 3.0f || (state != 16 && state != 18) ||
        !one_in(env, brain->odds[VF3_ODDS_MOVE]))
        return 0;
    return choose(context, RANDOM_MOVE);
}

/* 0x8C08C162 */
static int try_answer(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    if (!one_in(env, brain->odds[VF3_ODDS_ANSWER])) return 0;
    return choose(context, ANSWER);
}

/* 0x8C08C12E */
static int try_answer_unless_busy(vf3_cpu_brain *brain, vf3_cpu_context *context,
                                  vf3_cpu_env *env)
{
    const uint32_t foe = context->flags16;

    if ((context->flags & 1u) || (foe & (0x10000u | 0x8000u))) return 0;
    if ((foe & 0x00020000u) && (foe & 0x08000000u)) return 0;
    return try_answer(brain, context, env);
}

/* 0x8C08C0F4, the answer rule for the lower ranks. */
static int rule_answer_low(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    if (!(context->flags20 & 0x2000u) && (context->flags & 4u)) return 0;
    if (context->opponent->flags80 & 0x00080000u)
        return try_answer_unless_busy(brain, context, env);
    return try_answer(brain, context, env);
}

/* 0x8C08C054, the answer rule for the higher ranks. */
static int rule_answer_high(vf3_cpu_brain *brain, vf3_cpu_context *context,
                            vf3_cpu_env *env)
{
    if (!(context->flags20 & 0x2000u)) {
        if (context->flags & 4u) return 0;
        return try_answer_unless_busy(brain, context, env);
    }
    if (!attacking_motion(context->opponent->motion))
        return try_answer(brain, context, env);
    if (context->opponent->flags80 & 0x00080000u)
        return try_answer_unless_busy(brain, context, env);
    return choose(context, ANSWER);
}

/* 0x8C08C768 */
static int rule_move_e9(vf3_cpu_context *context)
{
    if (!(context->flags16 & 0x8000u) || (context->flags16 & 0x10000u)) return 0;
    return choose(context, MOVE_E9);
}

/* 0x8C08C784 */
static int rule_move_e9_turned(vf3_cpu_brain *brain, vf3_cpu_context *context,
                               vf3_cpu_env *env)
{
    int32_t turn;

    if ((context->flags16 & 0x00800000u) || !free_to_act(context) ||
        (context->flags28 & 0x80000000u) || (context->value48 & 0x20020000u))
        return 0;
    turn = (int32_t)context->self->angle30 - context->self->angle106;
    if (turn < 0) turn = -turn;
    if (turn < 0x2000 || !one_in(env, brain->odds[VF3_ODDS_TURN])) return 0;
    return choose(context, MOVE_E9);
}

/* 0x8C08BEF0 */
static int rule_reset(vf3_cpu_brain *brain, vf3_cpu_context *context)
{
    if (!(context->flags & 2u)) return 0;
    brain->countdown = 1;
    return choose(context, RESET);
}

/* 0x8C08D2D0 (mode 1) */
static int rule_mode1_answer(vf3_cpu_context *context, vf3_cpu_env *env)
{
    const uint32_t foe = context->flags16;

    if (!(context->flags20 & 0x2000u)) {
        if (context->flags & 4u) return 0;
        if (env->stage == 0) return choose(context, RESET);
    }
    if (context->opponent->flags80 & 0x00080000u) {
        if (foe & (0x10000u | 0x8000u)) return 0;
        if ((foe & 0x00020000u) && (foe & 0x08000000u)) return 0;
    }
    return choose(context, ANSWER);
}

/* The rule chains.  The guest stops at the first rule that fires. */
static int rules(vf3_cpu_brain *b, vf3_cpu_context *c, vf3_cpu_env *env)
{
    /* 0x8C08BCF0 */
    if (rule_two_part(c) || rule_timed(b, c, env) || rule_one_of_twelve(c) ||
        rule_ranged(b, c, 3.0f, CLOSE_GUARD) || rule_ranged(b, c, 2.5f, MOVE_15F))
        return 1;
    if (env->rank < 4)
        return rule_versus(b, c, env) || rule_move_161(c) || rule_move_16e(b, c, env) ||
               rule_react_low(b, c, env) || rule_spacing(b, c, env) ||
               rule_random_move(b, c, env) || rule_answer_low(b, c, env) ||
               rule_move_e9(c) || rule_move_e9_turned(b, c, env) || rule_reset(b, c);
    return rule_versus(b, c, env) || rule_move_161(c) || rule_move_16e(b, c, env) ||
           rule_react_high(b, c, env) || rule_spacing(b, c, env) ||
           rule_random_move(b, c, env) || rule_answer_high(b, c, env) ||
           rule_move_e9(c) || rule_move_e9_turned(b, c, env) || rule_reset(b, c);
}

static int mode1_rules(vf3_cpu_brain *b, vf3_cpu_context *c, vf3_cpu_env *env)
{
    /* 0x8C08BE66 */
    const int stage = env->stage;

    if (stage > 1 &&
        (rule_one_of_twelve(c) || rule_ranged(b, c, 2.5f, MOVE_15F)))
        return 1;
    if (stage == 11) {
        /* 0x8C08D350 */
        if (spacing_applies(c, env)) return choose(c, SPACING);
    } else if (rule_mode1_answer(c, env)) {
        return 1;
    }
    return rule_reset(b, c);
}

/* 0x8C08C800: a rule fired, so its behaviour starts over. */
static void commit(vf3_cpu_brain *brain, const vf3_cpu_context *context)
{
    brain->behaviour = (uint8_t)context->value44;
    brain->phase = 0;
}

static void run_behaviour(vf3_cpu_brain *brain, vf3_cpu_context *context,
                          vf3_cpu_env *env)
{
    vf3_cpu_behaviour *run = 0;

    if (context->value44 < BEHAVIOURS)
        run = (env->mode == 1 ? mode1_table : normal_table)[context->value44];
    if (run)
        run(brain, context, env);
    else
        ++env->rom.errors; /* the guest would jump outside its tables */
}

void vf3_cpu_decide(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    int ask = 1;
    uint32_t buttons;

    /* The guest also tracks two statistics here; the AI never reads them.
     * Its mode 2 calls 0x8C08D60A, which is not ported. */
    if ((env->system_flags & 0x00020000u) && env->mode == 1) {
        if (mode1_rules(brain, context, env)) commit(brain, context);
    } else {
        if (!(env->phase_flags & 0x30000000u)) {
            if (!(env->phase_flags & 0x03000000u)) return;
            if (!(env->phase_flags4 & 0x00C00000u)) return;
            ask = brain->countdown == 0;
        }
        if (ask) {
            if (rules(brain, context, env)) commit(brain, context);
        }
    }
    if (ask) {
        context->value48 = context->value44 < 32u ? 0x80000000u >> context->value44 : 0u;
        brain->dispatched = (uint8_t)context->value44;
        brain->behaviour_bit = context->value48;
    }

    run_behaviour(brain, context, env);

    if ((int16_t)brain->wait > 0) return;
    if ((int16_t)brain->hold <= 0) {
        vf3_cpu_advance(brain, context, env);
        if (!(context->flags & 1u)) {
            brain->behaviour = 0;
            brain->move = 0;
            brain->buttons = 0;
            brain->index = 0;
        }
    }
    buttons = brain->buttons;
    if ((context->flags32 & 0x40000000u) && (buttons & 0xC0u)) buttons ^= 0xC0u;
    context->self->pad = (uint8_t)buttons;
}

static void set_flag(uint32_t *flags, uint32_t bit, int on)
{
    *flags = on ? *flags | bit : *flags & ~bit;
}

/* The frame counters of the ladder's second half. */
static void step_timers(vf3_cpu_brain *brain, const vf3_cpu_context *context,
                        uint32_t *flags)
{
    const vf3_cpu_fighter *const foe = context->opponent;
    uint32_t count;

    /* frames since anything happened */
    if (context->flags12 & 0x4000u) {
        brain->still = (uint16_t)(brain->still + 1u);
        brain->counter = 0;
    } else {
        brain->still = 0;
        brain->counter = (*flags & 2u) ? 0 : (int16_t)(brain->counter + 1);
    }

    if (brain->countdown != 0u) {
        --brain->countdown;
    } else {
        const int hurried = (foe->character == 12 || foe->character == 0)
                                ? brain->burst >= 3u
                                : brain->long_burst >= 38u;
        brain->countdown = hurried ? 0u : brain->odds[VF3_ODDS_RELOAD];
    }

    count = (*flags & 16u) ? (uint32_t)((int32_t)(int16_t)brain->ready + 1) : 0u;
    brain->ready = (uint16_t)count;

    if (!(*flags & 16u)) {
        uint32_t burst;

        count = (uint32_t)((int32_t)(int16_t)brain->roll + 1);
        burst = brain->burst;
        if ((count & 0x3Fu) == 0u) brain->burst = (uint8_t)++burst;
        if (burst >= 1u && (context->flags16 & 0x00800000u) &&
            foe->attack_class == 1 && foe->character != 0)
            ++brain->long_burst;
        brain->roll = (uint16_t)count;
    } else if (count >= 7u) {
        count = 0;
        brain->roll = 0;
    }
    set_flag(flags, 32u, count >= (brain->burst == 3u ? 0x60u : 0x23u));

    if (brain->timer30 != 0u) --brain->timer30;
    if ((int16_t)brain->wait > 0)
        --brain->wait;
    else if ((int16_t)brain->hold > 0)
        --brain->hold;
}

void vf3_cpu_observe(vf3_cpu_brain *brain, vf3_cpu_context *context)
{
    const vf3_cpu_fighter *const self = context->self;
    const vf3_cpu_fighter *const foe = context->opponent;
    uint32_t flags = brain->flags16;

    context->character = self->character;
    context->flags12 = self->flags72;
    context->flags16 = foe->flags72;
    context->flags20 = self->flags4c;
    context->flags24 = foe->flags4c;
    context->flags28 = self->flags80;
    context->flags32 = self->flags0;
    context->value36 = self->value5c;
    context->value44 = brain->behaviour;
    /* SHLD by minus the number: 0 keeps the top bit, other multiples of 32 give 0 */
    context->value48 = brain->behaviour == 0u ? 0x80000000u
                       : (brain->behaviour & 31u)
                           ? 0x80000000u >> (brain->behaviour & 31u)
                           : 0u;

    set_flag(&flags, 2u,
             (context->flags12 & 0x0003D000u) || (context->flags20 & 0x00100000u));
    set_flag(&flags, 4u,
             (context->flags12 & (0x00020000u | 0x00008000u)) ||
                 (self->value1bce >= 1 && (context->flags12 & 0x80000000u)));
    set_flag(&flags, 8u, foe->state3b == 26);
    set_flag(&flags, 16u, foe->word1b98 == 0u);

    if (((context->flags20 & 0x00100000u) || (context->flags12 & 0x1000u)) &&
        (context->flags32 & 0x00100000u))
        ++brain->idle;

    step_timers(brain, context, &flags);
    context->flags = flags;
}

void vf3_cpu_step(vf3_cpu_brain *brain, vf3_cpu_fighter *self,
                  const vf3_cpu_fighter *opponent, vf3_cpu_env *env)
{
    vf3_cpu_context context;

    if ((env->pause_flags & 2u) || (env->stop_flags & 0x00080001u)) return;
    memset(&context, 0, sizeof context);
    context.self = self;
    context.opponent = opponent;
    vf3_cpu_observe(brain, &context);
    vf3_cpu_decide(brain, &context, env);
    brain->flags16 = context.flags;
}

void vf3_cpu_init(vf3_cpu_brain *brain, vf3_cpu_ai_rom *rom, int setting, int rank)
{
    const uint32_t slot = ODDS_TABLES + (uint32_t)setting * 4u - IMAGE_BASE;
    uint32_t row = 0;

    memset(brain, 0, sizeof *brain);
    brain->queued_move = 0x00E9u;
    brain->level = (int8_t)setting;
    if ((size_t)slot + 4u > rom->size) {
        ++rom->errors;
        return;
    }
    for (unsigned i = 0; i < 4; ++i) row |= (uint32_t)rom->data[slot + i] << (8u * i);
    row += (uint32_t)rank * 16u - IMAGE_BASE;
    if ((size_t)row + 16u > rom->size) {
        ++rom->errors;
        return;
    }
    memcpy(brain->odds, rom->data + row, 16);
}
