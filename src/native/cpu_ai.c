/* Retail CPU opponent AI: the behaviour handlers.  docs/re/cpu_ai_recon.md. */
#include "game_bytes.h"
#include "cpu_ai.h"

#define IMAGE_BASE 0x0C010000u
#define BUTTON_TABLES 0x0C0F829Cu   /* per move: pointer to buttons per step */
#define DURATION_TABLES 0x0C0F9214u /* per move: pointer to hold time per step */

/* Per character: a count byte, and a pointer to that many u16 moves. */
#define LIST_SIZES 0x0C0F9F8Cu
#define LIST_TABLES 0x0C0FA190u

static uint32_t rom_u8(vf3_cpu_ai_rom *rom, uint32_t address)
{
    const size_t at = (size_t)(address - IMAGE_BASE);
    if (address < IMAGE_BASE || at >= rom->size) {
        ++rom->errors;
        return 0;
    }
    return game_program(rom->data, (uint32_t)at);
}

static uint32_t rom_u16(vf3_cpu_ai_rom *rom, uint32_t address)
{
    return rom_u8(rom, address) | rom_u8(rom, address + 1u) << 8;
}

static uint32_t rom_u32(vf3_cpu_ai_rom *rom, uint32_t address)
{
    return rom_u16(rom, address) | rom_u16(rom, address + 2u) << 16;
}

uint32_t vf3_cpu_random(uint32_t *seed)
{
    *seed = *seed * 0x5D588B65u + 1u;
    return (*seed >> 16) & 0x7FFFu;
}

/* The guest's unsigned remainder yields 0 for a zero divisor. */
static uint32_t random_below(vf3_cpu_env *env, uint32_t limit)
{
    const uint32_t draw = vf3_cpu_random(&env->seed);
    return limit ? draw % limit : 0u;
}

void vf3_cpu_read_step(vf3_cpu_context *context, vf3_cpu_ai_rom *rom)
{
    const uint32_t offset = context->move << 2;
    const uint32_t buttons = rom_u32(rom, BUTTON_TABLES + offset);
    const uint32_t durations = rom_u32(rom, DURATION_TABLES + offset);

    context->move = offset;
    context->buttons = rom_u8(rom, buttons + context->step);
    context->duration = rom_u8(rom, durations + context->step);
}

/* Start a move's sequence at its first step. */
static void play(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env,
                 uint32_t move)
{
    brain->move = (uint16_t)move;
    context->move = move;
    context->step = 0;
    vf3_cpu_read_step(context, &env->rom);
    brain->index = 0;
    brain->buttons = (uint8_t)context->buttons;
    brain->hold = (uint16_t)context->duration;
}

/* Common gate: a started behaviour does nothing; otherwise mark it running. */
static int begin(const vf3_cpu_brain *brain, vf3_cpu_context *context)
{
    if (brain->phase == 1) return 0;
    context->flags |= 1u;
    return 1;
}

/* A random entry of one of the per-character move lists. */
static uint32_t from_list(vf3_cpu_env *env, uint8_t character, uint32_t sizes,
                          uint32_t lists)
{
    const uint32_t count = rom_u8(&env->rom, sizes + character);
    const uint32_t list = rom_u32(&env->rom, lists + character * 4u);
    return rom_u16(&env->rom, list + random_below(env, count) * 2u);
}

static uint32_t from_table(vf3_cpu_env *env, uint32_t table, uint32_t index)
{
    return rom_u16(&env->rom, table + index * 2u);
}

/* A random wait below half the opponent's +0x1BCE (at least 10). */
static void draw_wait(vf3_cpu_brain *brain, const vf3_cpu_context *context,
                      vf3_cpu_env *env)
{
    const int32_t value = context->opponent->value1bce;
    brain->wait = (uint16_t)random_below(env, (uint32_t)(value > 10 ? value : 10) >> 1);
}

static void end_sequence(vf3_cpu_context *context)
{
    context->flags &= ~1u;
}

void vf3_cpu_reset(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    (void)env;
    end_sequence(context);
    brain->move = 0;
    brain->index = 0;
    brain->buttons = 0;
    brain->hold = 0;
}

void vf3_cpu_idle(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    (void)brain;
    (void)context;
    (void)env;
}

/* Answer the opponent's attack with 0xEB or 0xE9, or play the queued move.
 * Unlike the others it also restarts a running behaviour. */
void vf3_cpu_react(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    const uint8_t class_ = context->opponent->attack_class;
    uint32_t move;

    if (random_below(env, brain->odds[VF3_ODDS_REACT]) != 0u)
        move = brain->queued_move;
    else if (class_ == 2 || class_ == 5 || class_ == 6)
        move = 0xEBu;
    else if (class_ == 0 && (brain->queued_move == 0xEBu || random_below(env, 3u) == 0u))
        move = 0xEBu;
    else
        move = 0xE9u;

    brain->queued_move = (uint16_t)move;
    brain->move = (uint16_t)move;
    context->move = move;
    context->step = 0;
    vf3_cpu_read_step(context, &env->rom);
    brain->index = 0;
    brain->buttons = (uint8_t)context->buttons;
    if (brain->phase != 1) {
        brain->hold = (uint16_t)context->duration;
        ++brain->phase;
    }
}

void vf3_cpu_random_move(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    if (!begin(brain, context)) return;
    play(brain, context, env, from_list(env, context->character, LIST_SIZES, LIST_TABLES));
    ++brain->phase;
}

static int opponent_special(uint16_t motion)
{
    return (motion >= 0x062Eu && motion <= 0x0631u) ||
           (motion >= 0x0337u && motion <= 0x033Cu);
}

void vf3_cpu_answer(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    const uint8_t character = context->self->character;
    uint32_t move;

    context->character = character;
    if (!begin(brain, context)) return;

    if (opponent_special(context->opponent->motion) || (context->flags & 32u)) {
        move = from_list(env, character, LIST_SIZES, LIST_TABLES);
    } else {
        uint32_t count = rom_u8(&env->rom, 0x0C0F9DCEu + character);
        uint32_t list;

        if ((uint32_t)(int32_t)env->rank >= 4u) {
            count = rom_u8(&env->rom, 0x0C0F9DDBu + character);
            if (brain->level >= 2) count -= 2u;
        }
        list = rom_u32(&env->rom, 0x0C0FA15Cu + character * 4u);
        move = rom_u16(&env->rom, list + random_below(env, count) * 2u);
    }
    play(brain, context, env, move);
    ++brain->phase;
}

void vf3_cpu_spacing(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    const uint8_t character = context->character;
    uint32_t sizes, lists;

    if (!begin(brain, context)) return;

    if (context->opponent->flags72 & 0x10000000u) {
        sizes = 0x0C0FA456u;
        lists = 0x0C0FA3A0u;
    } else {
        sizes = 0x0C0FA43Cu;
        lists = 0x0C0FA36Cu;
        if ((uint32_t)(int32_t)env->rank < 4u) {
            sizes = 0x0C0FA449u;
        } else if ((vf3_cpu_random(&env->seed) & 3u) != 0u) {
            if (2.0f > context->self->value140c) {
                sizes = 0x0C0FA463u;
                lists = 0x0C0FA3D4u;
            } else if (2.0f > context->self->value1410) {
                sizes = 0x0C0FA470u;
                lists = 0x0C0FA408u;
            } else {
                sizes = 0x0C0FA449u;
            }
        }
    }
    play(brain, context, env, from_list(env, character, sizes, lists));
    draw_wait(brain, context, env);
    ++brain->phase;
}

void vf3_cpu_move_15f(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    if (!begin(brain, context)) return;
    play(brain, context, env, 0x15Fu);
    brain->timer30 = 16;
    ++brain->phase;
}

void vf3_cpu_move_161(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    if (!begin(brain, context)) return;
    play(brain, context, env, 0x161u);
    ++brain->phase;
}

void vf3_cpu_timed(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    const uint8_t character = context->character;
    uint32_t elapsed, limit, sizes;

    if (!begin(brain, context)) return;
    elapsed = (uint32_t)((int32_t)context->opponent->timer102 +
                         (int32_t)context->opponent->timer100);
    limit = character == 12 ? 35u : 30u;
    if (context->flags16 & 0x08000000u) limit -= 15u;
    sizes = elapsed >= limit ? 0x0C0FA5DDu : 0x0C0FA5D0u;
    play(brain, context, env, from_list(env, character, sizes, 0x0C0FA59Cu));
    ++brain->phase;
}

void vf3_cpu_two_part(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    if (brain->phase == 2) return;
    if (brain->phase != 1) {
        context->flags |= 1u;
        brain->pick = (uint16_t)random_below(env, 9u);
        play(brain, context, env, 0x189u + brain->pick);
        ++brain->phase;
    }
    if (context->flags20 & 8u) {
        play(brain, context, env, (vf3_cpu_random(&env->seed) & 1u) ? 0xBAu : 0xAEu);
        ++brain->phase;
    }
}

void vf3_cpu_versus(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    uint32_t move;

    if (!begin(brain, context)) return;
    if (context->self->flags1a7c & 0xCC00u) {
        move = from_table(env, 0x0C0FA55Cu, vf3_cpu_random(&env->seed) & 3u);
    } else {
        /* One row of eight moves per opponent character. */
        const uint8_t opponent = context->opponent->character;
        const uint32_t count = rom_u8(&env->rom, 0x0C0FA54Eu + opponent);
        move = from_table(env, 0x0C0FA47Eu + opponent * 16u, random_below(env, count));
    }
    play(brain, context, env, move);
    ++brain->phase;
}

void vf3_cpu_one_of_twelve(vf3_cpu_brain *brain, vf3_cpu_context *context,
                           vf3_cpu_env *env)
{
    if (!begin(brain, context)) return;
    play(brain, context, env, from_table(env, 0x0C0FA5EAu, random_below(env, 12u)));
    ++brain->phase;
}

void vf3_cpu_move_16e(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    if (!begin(brain, context)) return;
    play(brain, context, env, 0x16Eu + (vf3_cpu_random(&env->seed) & 1u));
    ++brain->phase;
}

/* Play 0x160 and keep it only while the distance stays in range. */
void vf3_cpu_close_guard(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    int keep;

    if (begin(brain, context)) {
        play(brain, context, env, 0x160u);
        brain->timer30 = 16;
        ++brain->phase;
    }

    if (!(context->self->value140c > 2.0f) || !(context->value36 > 2.0f))
        keep = 0;
    else if (context->value36 > 5.0f)
        keep = 1;
    else if (context->flags28 & 0x80000000u)
        keep = 0;
    else
        keep = (context->opponent->flags80 & 0x80000000u) ||
               !(context->flags16 & 0x00800000u);

    if (keep) return;
    end_sequence(context);
    context->value44 = 0;
    brain->behaviour = 0;
    brain->index = 0;
    brain->buttons = 0;
    brain->hold = 0;
}

void vf3_cpu_move_e9(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    if (brain->phase == 1) return;
    play(brain, context, env, 0xE9u);
    ++brain->phase;
}

void vf3_cpu_advance(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    const uint32_t next = brain->index + 1u;

    if (next >= 16u) {
        end_sequence(context);
        return;
    }
    brain->index = (uint8_t)next;
    context->move = brain->move;
    context->step = next;
    vf3_cpu_read_step(context, &env->rom);
    if (context->buttons == 0xFFu || context->duration == 0u) {
        end_sequence(context);
        return;
    }
    brain->buttons = (uint8_t)context->buttons;
    brain->hold = (uint16_t)context->duration;
}

void vf3_cpu_variant(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    const uint8_t character = context->self->character;
    int32_t row;
    uint32_t table;

    context->character = character;
    if (!begin(brain, context)) return;
    row = (int8_t)(brain->variant * 6); /* the guest keeps the low byte */
    table = 0x0C0FA730u + character * 32u + (uint32_t)row;
    play(brain, context, env, from_table(env, table, random_below(env, 3u)));
    ++brain->phase;
}

void vf3_cpu_course(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    const int32_t period = (int8_t)rom_u8(&env->rom, 0x0C0FA71Eu + (uint32_t)(int32_t)env->course);
    const uint8_t character = context->self->character;
    uint32_t table;

    if (period != 0 && brain->counter % period != 0) return;
    context->character = character;
    if (!begin(brain, context)) return;
    table = 0x0C0FA61Au + (uint32_t)(int32_t)(int16_t)((env->stage - 1) * 26);
    play(brain, context, env, from_table(env, table, character));
    if (env->stage >= 1 && env->stage <= 3) brain->hold = 0x7FFF;
    ++brain->phase;
}

void vf3_cpu_pressure(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env)
{
    const int special = (context->opponent->flags72 & 0x10000000u) != 0;

    if (!begin(brain, context)) return;
    play(brain, context, env,
         from_list(env, context->character, special ? 0x0C0FA456u : 0x0C0FA449u,
                   special ? 0x0C0FA3A0u : 0x0C0FA36Cu));
    draw_wait(brain, context, env);
    ++brain->phase;
}
