/* The readable fight code against the game's own 1ST_READ.BIN.
 *   retail_fight_test ASSETS [PACK FIRST SECOND [FRAMES [SEED]]] */
#include "retail/fighter_core.h"
#include "move_task.h"
#include "retail_shadow.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static uint32_t get(const uint8_t *ram, uint32_t address, unsigned size)
{
    uint32_t value = 0;
    memcpy(&value, ram + (address & 0x00FFFFFFu), size);
    return value;
}

static uint32_t run_move_task(shadow *s, uint8_t *ram, const sh4_runner *cpu)
{
    uint8_t *small = ram + (cpu->r[4] & 0x00FFFFFFu) + 24;
    vf3_move_env env = {
        .image = ram + 0x10000, .image_size = 0x1F0000,
        .motion = ram + (RIG_MOTHEAD & 0x00FFFFFFu), .motion_size = s->rig->mothead_size,
        .self = ram + (cpu->r[5] & 0x00FFFFFFu), .other = ram + (cpu->r[6] & 0x00FFFFFFu),
        .history_end = small[0], .edge_mask = small[1], .edge_test = small[2],
        .value_locked = small[3],
        .game_flags = get(ram, 0x0C29B868u, 4), .stage_flags = get(ram, 0x0C29BD5Cu, 4),
        .clock = get(ram, 0x0C29BCD8u, 4), .course = (uint16_t)get(ram, 0x0C11E50Eu, 2),
    };
    vf3_move_task(&env, (uint16_t)get(ram, get(ram, 0x0C29BBA4u, 4) + 30u, 2));
    small[0] = env.history_end;
    small[1] = env.edge_mask;
    small[2] = env.edge_test;
    small[3] = env.value_locked;
    return 0;
}

/* The fight code works on the whole memory, as the game does. */
static vf3_retail game(uint8_t *ram)
{
    return (vf3_retail){ .ram = ram };
}

#define CASE(name, call) \
    static uint32_t name(shadow *s, uint8_t *ram, const sh4_runner *cpu) \
    { \
        vf3_retail memory = game(ram), *g = &memory; \
        const uint32_t *r = cpu->r; \
        (void)s; \
        (void)r; \
        const fight_float last = fight_float_begin(); \
        call; \
        fight_float_end(last); \
        return 0; \
    }
#define ANSWER(name, value) \
    static uint32_t name(shadow *s, uint8_t *ram, const sh4_runner *cpu) \
    { \
        vf3_retail memory = game(ram), *g = &memory; \
        const uint32_t *r = cpu->r; \
        (void)s; \
        (void)r; \
        const fight_float last = fight_float_begin(); \
        const uint32_t answer = (uint32_t)(value); \
        fight_float_end(last); \
        return answer; \
    }
CASE(run_install, install_motion(g, r[4], r[5], r[6] & 0xFFFFu))
CASE(run_sample, sample_pose(g, r[4], (int32_t)r[5]))
CASE(run_swap, swap_motion(g, r[4], r[5], r[6] == 1u))
CASE(run_play, play_motion(g, r[4], r[5]))
CASE(run_arbitrate, arbitrate(g, r[4], r[5]))
CASE(run_request, take_request(g, r[4], r[5]))
CASE(run_act, run_action(g, r[4], r[5]))
CASE(run_follow, run_follow_up(g, r[4]))
CASE(run_edge, edge_angle(g, r[4]))
CASE(run_landing, time_landing(g, r[4]))
CASE(run_face, face_other(g, r[4], r[5]))
CASE(run_body, move_body(g, r[4]))
CASE(run_trail, keep_trail(g, r[4]))
CASE(run_settle, settle_state(g, r[4]))
CASE(run_ring, check_ring(g, r[4]))
CASE(run_pose, new_pose(g, r[4]))
CASE(run_body_pose, pose_body(g, r[4], r[5]))
CASE(run_limbs, bend_limbs(g, r[4]))
CASE(run_bodies, touch_bodies(g, r[4], r[5], r[6]))
CASE(run_part, part_bodies(g, r[4], r[5], r[6]))
CASE(run_ground, touch_ground_points(g, r[4]))
CASE(run_reach, reach_ground(g, r[4]))
CASE(run_walls, touch_walls(g, r[4]))
CASE(run_strike, strike(g, r[4], r[5]))
CASE(run_exchange, exchange_strikes(g))
CASE(run_begin, { /* and the task goes on with the next step */
    begin_contact(g, r[4]);
    if (!(u32(g, G_PAUSE) & 0x80001u)) w32(g, r[4] + 12u, 0x0C0738D8u);
})
CASE(run_contacts, run_contact(g, r[4]))
CASE(run_frame, run_fighter(g, r[4]))
CASE(run_pairs, run_pair(g))
CASE(run_create, { /* and the task goes on with its frame */
    create_fighter(g, r[4]);
    w32(g, r[4] + 12u, 0x0C0A99A6u);
})
ANSWER(run_wall, hit_wall(g, r[4]))

/* Attacker, fighter, level, where the motion goes; on the stack -1 when that
 * place already holds one, and where the fighter's flags go. */
static uint32_t run_pick(shadow *s, uint8_t *ram, const sh4_runner *cpu)
{
    vf3_retail memory = game(ram), *g = &memory;
    const uint32_t out = cpu->r[7];
    uint32_t known = 0;
    (void)s;
    const fight_float last = fight_float_begin();
    const int given = get(cpu->ram, cpu->r[15], 4) == 0xFFFFFFFFu;
    const uint32_t motion = given ? get(cpu->ram, out, 4) : 0u;
    w32(g, out, pick_reaction(g, cpu->r[4], cpu->r[5], cpu->r[6], motion, &known));
    if (!given) w32(g, get(cpu->ram, cpu->r[15] + 4u, 4), known);
    fight_float_end(last);
    return 0;
}

static const shadow_case cases[] = {
    { "move task", 0x0C076BFAu, run_move_task, 0 },
    { "install motion", 0x0C0AD390u, run_install, 0 },
    { "sample pose", 0x0C09EE18u, run_sample, 0 },
    { "swap motion", 0x0C0AD1AAu, run_swap, 0 },
    { "play motion", 0x0C0AE0ECu, run_play, 0 },
    { "arbitrate", 0x0C0A9C3Cu, run_arbitrate, 0 },
    { "take request", 0x0C0A9F60u, run_request, 0 },
    { "run action", 0x0C0AA444u, run_act, 0 },
    { "follow up", 0x0C0AF88Cu, run_follow, 0 },
    { "edge angle", 0x0C0CA34Cu, run_edge, 0 },
    { "hit wall", 0x0C0BFEE2u, run_wall, 1 },
    { "pick reaction", 0x0C074AFEu, run_pick, 0 },
    { "time landing", 0x0C0AF7DCu, run_landing, 0 },
    { "face other", 0x0C0AFB62u, run_face, 0 },
    { "move body", 0x0C0BF154u, run_body, 0 },
    { "keep trail", 0x0C0CC5E6u, run_trail, 0 },
    { "settle state", 0x0C0AFF76u, run_settle, 0 },
    { "check ring", 0x0C0BF4F2u, run_ring, 0 },
    { "new pose", 0x0C09EA66u, run_pose, 0 },
    { "pose body", 0x0C09EAE2u, run_body_pose, 0 },
    { "bend limbs", 0x0C09532Cu, run_limbs, 0 },
    { "touch ground", 0x0C0CAB30u, run_ground, 0 },
    { "reach ground", 0x0C0C6EACu, run_reach, 0 },
    { "touch walls", 0x0C0CAFECu, run_walls, 0 },
    { "fighter's frame", 0x0C0A99A6u, run_frame, 0 },
    { "create fighter", 0x0C0A95B4u, run_create, 0 },
    { "strike", 0x0C0750BEu, run_strike, 0 },
    { "touch bodies", 0x0C073AACu, run_bodies, 0 },
    { "part bodies", 0x0C07413Eu, run_part, 0 },
    { "exchange strikes", 0x0C074E1Cu, run_exchange, 0 },
    { "begin contact", 0x0C073850u, run_begin, 0 },
    { "contact", 0x0C0738EAu, run_contacts, 0 },
    { "pair", 0x0C0AFEF4u, run_pairs, 0 },
};

/* ---- states a random fight seldom comes to ---- */

enum { PLAY = 4, ARBITRATE = 5, REQUEST = 6, ACTION = 7, PICK = 11, STRIKE = 26, PAIRS = 27,
       RESULTS = 0x0C1B9F00 };

static void flip(retail_rig *rig, uint32_t at, uint32_t bits, uint32_t *seed)
{
    uint32_t value = sh4_read(&rig->cpu, at, 4);
    for (uint32_t bit = 1; bit; bit <<= 1)
        if ((bits & bit) && !shadow_random(seed, 3)) value ^= bit;
    sh4_write(&rig->cpu, at, value, 4);
}

static uint32_t some_motion(retail_rig *rig, uint32_t f, uint32_t *seed)
{
    sh4_runner *cpu = &rig->cpu;
    if (shadow_random(seed, 3))
        return sh4_read(cpu, sh4_read(cpu, f + F_STANCES, 4) + 2u * shadow_random(seed, 0x7E), 2);
    return sh4_read(cpu, f + F_MOTION, 2);
}

static void set_float(retail_rig *rig, uint32_t at, float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    sh4_write(&rig->cpu, at, bits, 4);
}

static float some_float(uint32_t *seed, float low, float high)
{
    return low + (high - low) * (float)shadow_random(seed, 0x7FFF) / 32766.0f;
}

/* Any motion this pair's files have, at any of its frames. */
static void start_any(retail_rig *rig, const uint32_t args[4], uint32_t *seed)
{
    sh4_runner *cpu = &rig->cpu;
    const uint32_t entry = RIG_PACK + 12u * shadow_random(seed, 0xC00);
    const uint32_t motion = (entry - RIG_PACK) / 12u + 1u;
    const uint32_t call[2] = { args[0], motion };
    if (sh4_read(cpu, entry, 4) && sh4_read(cpu, entry, 4) < rig->pack_size)
        sh4_call(cpu, 0x0C0AD178u, call, 2, 2000000u);
    sh4_write(cpu, args[0] + F_LAST_FRAME, shadow_random(seed, 2) ? 0xFFFFu : 0u, 2);
}

static void shake(retail_rig *rig, unsigned index, const uint32_t given[4], uint32_t *seed)
{
    const uint32_t *args = index >= PAIRS ? given + 1 : given; /* after the pair's task */
    static const uint8_t steps[0x1E] = {
        2, 1, 1, 1, 1, 1, 1, 2, 1, 1, 6, 8, 3, 4, 4, 4, 3, 1, 1, 1, 2, 3, 1, 1, 2, 1, 1, 1, 9, 9
    };
    sh4_runner *cpu = &rig->cpu;
    const uint32_t f = args[0], other = args[1], where = shadow_random(seed, 16);
    if (index == PLAY || index == PICK) start_any(rig, args, seed);
    for (unsigned i = 0; i < 2u; ++i) {
        const uint32_t who = args[i];
        flip(rig, who + F_STATE, S_MIRRORED | S_HELPLESS | S_AIRBORNE | S_ENDED | S_LAST | S_RING_OUT
                                 | 0x00220800u, seed);
        flip(rig, who + F_FLAGS, 0xFAFFF7E8u, seed);
        if (!shadow_random(seed, 3)) flip(rig, who + F_FLAGS2, 0x80100708u, seed);
        if (!shadow_random(seed, 3)) flip(rig, who + F_HEADER, 0x10860800u, seed);
        if (!shadow_random(seed, 4)) flip(rig, who + F_HEADER2, 0x400u, seed);
        flip(rig, who + F_RANGE, 0xA8240000u, seed);
        flip(rig, who + F_RING, 0x24u, seed);
        flip(rig, who + F_CONTACTS, 0x1100u, seed);
        if (!shadow_random(seed, 3)) sh4_write(cpu, who + F_RING_STATE, shadow_random(seed, 256), 1);
        if (!shadow_random(seed, 3)) flip(rig, who + F_OVER_EDGE, 0x10101010u, seed);
        if (!shadow_random(seed, 3)) sh4_write(cpu, who + F_HEALTH, shadow_random(seed, 40), 2);
        if (!shadow_random(seed, 3)) sh4_write(cpu, who + F_STUN, shadow_random(seed, 30), 2);
        if (!shadow_random(seed, 3)) sh4_write(cpu, who + F_DAMAGE, shadow_random(seed, 50), 1);
        if (!shadow_random(seed, 4)) sh4_write(cpu, who + F_CHARACTER, shadow_random(seed, 13), 1);
        if (!shadow_random(seed, 3)) sh4_write(cpu, who + F_COUNT, shadow_random(seed, 60), 2);
        if (!shadow_random(seed, 3)) sh4_write(cpu, who + F_BEARING, shadow_random(seed, 0x7FFF) * 2, 2);
        sh4_write(cpu, who + F_FRAME,
                  shadow_random(seed, sh4_read(cpu, who + F_LENGTH, 2) + 3u), 2);
        set_float(rig, who + 0x2258u, some_float(seed, -0.05f, 0.05f));
        set_float(rig, who + 0x225Cu, some_float(seed, -0.05f, 0.05f));
        set_float(rig, who + 0x2270u, some_float(seed, -1.0f, 2.0f));
        if (!shadow_random(seed, 3)) {
            set_float(rig, who + F_HIPS, some_float(seed, -7.0f, 7.0f));
            set_float(rig, who + F_HIPS_Y, some_float(seed, -1.0f, 9.0f));
            set_float(rig, who + F_HIPS_Z, some_float(seed, -7.0f, 7.0f));
        }
        if (!shadow_random(seed, 4)) {
            set_float(rig, who + F_Y, some_float(seed, -1.0f, 3.0f));
            set_float(rig, who + F_SPEED_Y, some_float(seed, -0.1f, 0.1f));
        }
        if (shadow_random(seed, 2)) continue;
        const uint32_t kind = shadow_random(seed, 0x1E);
        sh4_write(cpu, who + F_ACTION, kind << 24 | shadow_random(seed, 32) << 16
                                           | some_motion(rig, who, seed), 4);
        sh4_write(cpu, who + F_STEP, shadow_random(seed, steps[kind]), 1);
    }
    if (index == ARBITRATE) {
        static const uint8_t kinds[] = { 0x16, 0x17, 0x0C, 0x1A, 0x1B, 0x0D, 0x0B, 0x01 };
        for (unsigned i = 0; i < 2u; ++i) {
            if (!shadow_random(seed, 4)) continue;
            start_any(rig, args + i, seed);
            sh4_write(cpu, args[i] + F_REQUEST, (uint32_t)kinds[shadow_random(seed, 8)] << 24
                                                    | sh4_read(cpu, args[i] + F_MOTION, 2), 4);
            sh4_write(cpu, args[i] + 0x1A3Eu, shadow_random(seed, 12), 2);
        }
    } else if (index == REQUEST) {
        const uint32_t kind = shadow_random(seed, 0x1E);
        sh4_write(cpu, f + F_REQUEST, kind << 24 | shadow_random(seed, 32) << 16
                                          | (shadow_random(seed, 3) ? some_motion(rig, f, seed) : 0), 4);
        sh4_write(cpu, f + 0x2244u, shadow_random(seed, 24), 2);
        sh4_write(cpu, f + 0x2248u, shadow_random(seed, 3), 2);
    } else if (index == ACTION) {
        const uint32_t kind = shadow_random(seed, 3) ? shadow_random(seed, 0x1E) : 0x1Cu;
        sh4_write(cpu, f + F_ACTION, kind << 24 | (shadow_random(seed, 2) ? 1u << shadow_random(seed, 8) : 0u) << 16
                                         | shadow_random(seed, 2) << 9 | some_motion(rig, f, seed), 4);
        sh4_write(cpu, f + F_STEP, shadow_random(seed, steps[kind]), 1);
        sh4_write(cpu, other + 0x1414u, shadow_random(seed, 8) << 29, 4);
        sh4_write(cpu, f + F_AIR_FRAMES, shadow_random(seed, 30), 2);
        sh4_write(cpu, f + 0x1A67u, shadow_random(seed, 3) * 10u, 1);
    }
    if (index == PICK) {
        sh4_write(cpu, f + F_HIT_FLAGS, shadow_random(seed, 2) << 31 | shadow_random(seed, 2) << 26
                                            | shadow_random(seed, 0x1C), 4);
        sh4_write(cpu, f + F_HIT_CLASS, shadow_random(seed, 7), 1);
        sh4_write(cpu, f + F_HIT_ANGLE, shadow_random(seed, 0x7FFF) * 2u, 2);
        sh4_write(cpu, f + F_RESULT, shadow_random(seed, 2), 4);
        sh4_write(cpu, SH4_STACK_TOP, shadow_random(seed, 8) ? 0u : 0xFFFFFFFFu, 4);
        sh4_write(cpu, SH4_STACK_TOP + 4u, RESULTS + 4u, 4);
        static const uint16_t falls[] = { 0x1A2, 0x60F, 0x26E, 0x531, 0x75F, 0x39D, 0x39C, 0x123 };
        sh4_write(cpu, RESULTS, falls[shadow_random(seed, 8)], 4);
    }
    if (index >= STRIKE) {
        for (unsigned i = 0; i < 2u; ++i) {
            const uint32_t who = args[i];
            if (shadow_random(seed, 4)) start_any(rig, args + i, seed);
            sh4_write(cpu, who + F_FRAME,
                      shadow_random(seed, sh4_read(cpu, who + F_RECOVERY_END, 2) + 3u), 2);
            flip(rig, who + F_FLAGS, 0xB8878FFFu, seed);
            flip(rig, who + F_FLAGS2, 0x20407064u, seed);
            flip(rig, who + F_HIT_FLAGS, 0xF7C00000u, seed);
            flip(rig, who + F_RANGE, 0x80080000u, seed);
            flip(rig, who + F_RANGE_BITS, 0xC0280000u, seed);
            flip(rig, who + F_PARTS, 0xFFFFFFFFu, seed);
            sh4_write(cpu, who + F_HIT_CLASS, shadow_random(seed, 7), 1);
            sh4_write(cpu, who + F_HIT_SOUND, shadow_random(seed, 2) * shadow_random(seed, 0x3A), 1);
            sh4_write(cpu, who + F_JUGGLE_HITS, shadow_random(seed, 6), 1);
            sh4_write(cpu, who + F_LAUNCHES, shadow_random(seed, 6), 1);
            sh4_write(cpu, who + 0x2004u, sh4_read(cpu, who + F_MOTION, 2), 2);
            sh4_write(cpu, who + 0x1BA4u, shadow_random(seed, 4), 2);
            sh4_write(cpu, who + F_HEALTH, shadow_random(seed, 200), 2);
            if (!shadow_random(seed, 6))
                sh4_write(cpu, who + F_ACTION, 0x14000000u | some_motion(rig, who, seed), 4);
        }
        if (!shadow_random(seed, 3)) flip(rig, 0x0C29B864u, 0x01000C00u, seed);
        if (!shadow_random(seed, 3)) sh4_write(cpu, 0x0C29BCEDu, 3, 1);
    }
    if (index >= PAIRS) {
        sh4_write(cpu, given[0] + PAIR_COUNT, shadow_random(seed, 60), 1);
        set_float(rig, given[0] + PAIR_DEPTH, some_float(seed, 0.0f, 0.5f));
        for (unsigned i = 0; i < 2u; ++i)
            flip(rig, args[i] + F_HEADER, 0x04800000u, seed);
        flip(rig, 0x0C29BD5Cu, 0x8000u, seed);
        set_float(rig, args[0] + F_DISTANCE, some_float(seed, 0.5f, 10.0f));
    }
    if (!shadow_random(seed, 2)) { /* another stage's ring, on this one's ground */
        sh4_write(cpu, 0x0C29B880u, where, 1);
        sh4_write(cpu, rig_word(rig, 0x0C29BBA4u) + 0x3C4,
                  0x0C119B78u - sh4_read(cpu, 0x0C119B78u + 2u * where, 2), 4);
        flip(rig, 0x0C29BD5Cu, 0x6000u, seed);
    }
}

static void force(shadow *s, uint32_t *seed)
{
    for (unsigned index = PLAY; index < s->count; ++index) {
        const unsigned side = shadow_random(seed, 2);
        uint32_t args[4] = { RIG_FIGHTER(side), RIG_FIGHTER(!side), shadow_random(seed, 7), RESULTS };
        if (index >= PAIRS) {
            args[0] = rig_word(s->rig, 0x0C29BBA0u); /* the contact task */
            args[1] = RIG_FIGHTER(0);
            args[2] = RIG_FIGHTER(1);
        }
        shadow_force(s, index, args, shake, seed);
    }
}

int main(int argc, char **argv)
{
    const char *assets = argc > 1 ? argv[1] : "extract/gamedata";
    const char *pack = argc > 4 ? argv[2] : "MTAKIWOL.BIN";
    const unsigned first = argc > 4 ? (unsigned)atoi(argv[3]) : 0u;
    const unsigned second = argc > 4 ? (unsigned)atoi(argv[4]) : 7u;
    const unsigned frames = argc > 5 ? (unsigned)atoi(argv[5]) : 3000u;
    const unsigned seed = argc > 6 ? (unsigned)atoi(argv[6]) : 1u;
    static retail_rig rig;
    shadow s = { 0 };
    if (rig_load(&rig, assets, pack, 8)) return 1;
    if (shadow_open(&s, &rig, cases, sizeof cases / sizeof *cases)) return 1;
    const int stopped = shadow_play(&s, first, second, frames, seed, force);
    printf("%s %u-%u, %u frames\n", pack, first, second, rig.frame);
    const unsigned bad = shadow_report(&s);
    shadow_close(&s);
    rig_close(&rig);
    return stopped || bad;
}
