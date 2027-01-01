/* A fighter's own task: its creation and its frame. */
#include "fighter_core.h"

enum { READY = 0x0C29BA30 };

static void count_down(vf3_retail *g, uint32_t at)
{
    const int32_t left = s16(g, at) - 1;
    w16(g, at, left < 0 ? 0u : (uint32_t)left);
}

static uint32_t advance(vf3_retail *g, uint32_t f, uint32_t other, uint32_t state)
{
    const uint32_t flags = u32(g, f + F_FLAGS), length = u16(g, f + F_LENGTH);
    const uint32_t others = u32(g, other + F_FLAGS), last = u16(g, f + F_FRACTION);
    const uint32_t time = (u16(g, f + F_FRAME) << 16 | last) + u16(g, f + F_RATE) * 0x100u;
    w16(g, f + F_COUNT, u16(g, f + F_COUNT) + 1u);
    w16(g, f + F_LAST_FRAME, u16(g, f + F_FRAME));
    w16(g, f + F_ENDED_FRACTION, last);
    w16(g, f + 0x2306u, u16(g, f + F_MOTION));
    w16(g, f + F_FRACTION, time);
    w16(g, f + F_FRAME, time >> 16);
    if (time >> 16 > length || (time >> 16 == length && (time & 0xFFFFu))) {
        if (time >> 16 == length) w16(g, f + F_FRACTION, 0);
        state |= S_ENDED;
        if (!u16(g, f + F_NEXT_MOTION)) state |= S_LAST;
    }
    if (!(u32(g, G_MODE) & 0x30000000u)) {
        if ((u32(g, f + F_FLAGS2) & 0x100000u) || (flags & 0x3D000u)) w16(g, f + 0x208Au, 0);
        else count_down(g, f + 0x208Au);
        count_down(g, f + 0x2248u);
        count_down(g, f + 0x2244u);
        count_down(g, f + 0x2246u);
        count_down(g, f + 0x235Cu);
        if ((flags & 8u) && (flags & M_STARTUP) && !(others & M_ATTACK))
            w16(g, f + 0x226Cu, (uint32_t)s8(g, 0x0C10F528u + u8(g, f + F_CHARACTER)));
    }
    if ((others & M_STARTUP) || !(others & M_ATTACK)) count_down(g, f + 0x226Cu);
    return state;
}

void run_fighter(vf3_retail *g, uint32_t f)
{
    if (!u32(g, READY)) return;
    const uint32_t other = u32(g, u8(g, f + F_SIDE) ? G_PLAYER_A : G_PLAYER_B);
    if (!(u32(g, G_PAUSE) & 0x80001u)) {
        w32(g, f + F_ENDED_STATE, u32(g, f));
        w32(g, f + F_ENDED_FLAGS, u32(g, f + F_FLAGS));
        if (!u8(g, f + F_SIDE) || !(u32(g, other) & 1u)) arbitrate(g, f, other);
        uint32_t state = u32(g, f) & ~(S_ENDED | 0x00100000u | S_LAST);
        if (state & S_UPDATED) state = advance(g, f, other, state);
        w32(g, f, state);
        w16(g, f + 0x2266u, u16(g, f + F_STUN));
        time_landing(g, f);
        take_request(g, f, other);
        run_action(g, f, other);
        run_follow_up(g, f);
        play_motion(g, f, other);
        face_other(g, f, other);
        move_body(g, f);
        keep_trail(g, f);
        new_pose(g, f);
    }
    bend_limbs(g, f);
    settle_state(g, f);
    set32(g, f, S_UPDATED);
}

/* ---- creation, 0x0C0A95B4 ---- */

static void copy_words(vf3_retail *g, uint32_t to, uint32_t from, unsigned count)
{
    for (; count; --count, to += 4u, from += 4u) w32(g, to, u32(g, from));
}

/* The health a round starts with: less after enough lost games in a row. */
static uint32_t first_health(const vf3_retail *g, uint32_t f)
{
    const uint32_t events = u32(g, G_EVENTS), full = (uint32_t)s16(g, f + 0xFFAu);
    if (events & 0x8000000u) return 15;
    if (!(events & 4u) || s8(g, 0x0C29BCE0u) == 1 || s8(g, f + F_SIDE) != s8(g, 0x0C29BCDDu)) return full;
    const int32_t help = s8(g, 0x0C11E518u);
    if (help == 2) return u16(g, f + F_HEALTH);
    if (help) return full;
    const int32_t left = s16(g, 0x0C29C172u) + (int32_t)(u32(g, 0x0C29C120u) >> 6)
                       + (u8(g, 0x0C29BCDCu) ? 20 : 30);
    return left < (int32_t)full ? (uint32_t)left : full;
}

static void load_character(vf3_retail *g, uint32_t f)
{
    uint32_t who = u8(g, f + F_COSTUME);
    if (who == 12u && u8(g, 0x0C29B947u)) who = 26;
    const uint32_t table = u32(g, 0x0C11D8E8u + 4u * who);
    uint32_t sizes = u32(g, table);
    w32(g, f + F_TABLE, table);
    w32(g, f + F_STANCES, u32(g, table + 8u));
    copy_words(g, f + F_ROOMS, table + 12u, 3);
    w32(g, f + 0x1408u, u32(g, table + 24u));
    w32(g, f + 0x141Cu, u32(g, table + 28u));
    const int demo = (u32(g, G_MODE) & 0x30000000u) && (u32(g, G_PHASE) & 0xC000000u);
    w16(g, f + 0x2232u, u16(g, table + 0x22u) + (demo ? 1u : 0u));
    if (u8(g, 0x0C29B948u)) {
        if (who == 11u) sizes = 0x0C11D954u;
        else if (who == 24u) sizes = 0x0C11D99Cu;
    }
    copy_words(g, f + 0x6Cu, sizes + 4u, 18);
    copy_words(g, f + 0x1420u, u32(g, table + 0x34u) + 4u, 15);
    copy_words(g, f + 0xB4u, u32(g, table + 4u) + 4u, 51);
}

/* 0x0C091B54: the character's two hands, open and closed. */
static void load_hands(vf3_retail *g, uint32_t f)
{
    static const uint16_t turns[] = { 0x20C8, 0x20FC, 0x217C, 0x21B0 };
    uint32_t who = u8(g, f + F_CHARACTER);
    if (who > 12u) who -= 13u;
    const uint32_t shapes = u32(g, 0x0C0FB880u + 4u * who) + (u8(g, f + F_COSTUME) > 12u ? 0x40u : 0u);
    const uint32_t more[3] = { u32(g, 0x0C0FB8B4u + 4u * who), u32(g, 0x0C0FB8E8u + 8u * who),
                               u32(g, 0x0C0FB8ECu + 8u * who) };
    for (uint32_t hand = 0; hand < 2u; ++hand) {
        const uint32_t to = f + 0x216Cu + 0xB4u * hand;
        w32(g, to, shapes + 0x20u * hand);
        for (uint32_t i = 0; i < 3u; ++i) w32(g, to + 4u + 4u * i, more[i]);
        w32(g, f + 0x2164u + 0xB4u * hand, 0x3F800000u);
        w32(g, f + 0x2168u + 0xB4u * hand, 0x3F800000u);
    }
    for (unsigned i = 0; i < 4u; ++i)
        for (uint32_t at = 0; at < 52u; at += 2u) w16(g, f + turns[i] + at, u16(g, more[2] + at));
}

/* 0x0C0CC560: the trails' buffers and colours. */
static void load_trails(vf3_retail *g, uint32_t f)
{
    const uint32_t block = 0x0C2B6774u + 0x840u * u8(g, f + F_SIDE), who = u8(g, f + F_COSTUME);
    uint32_t colours = u32(g, u32(g, f + F_TABLE) + 0x24u);
    for (uint32_t i = 0; i < 4u; ++i) w32(g, f + 0x1848u + 4u * i, block + 0x200u * i);
    if (u8(g, 0x0C29B948u)) {
        if (who == 11u) colours = 0x0C11D9E8u;
        if (who == 24u) colours = 0x0C11DA28u;
    }
    copy_words(g, block + 0x800u, colours, 16);
}

void create_fighter(vf3_retail *g, uint32_t f)
{
    static const uint16_t bytes[] = {
        0x201D, 0x201E, 0x2365, 0x23A4, 0x1560, 0x1561, 0x203A, 0x203C, 0x203D, 0x1B80, 0x2082,
        0x2083, 0x2088, 0x2264, 0x2265, 0x2364, 0x23A5
    };
    static const uint16_t halves[] = {
        0x1BA2, 0x13FE, 0x1400, 0x1402, 0x0066, 0x2006, 0x1BCE, 0x2246, 0x203E, 0x2040, 0x2042,
        0x2044, 0x2046, 0x2048, 0x204A, 0x204C, 0x204E, 0x2066, 0x2080, 0x208A, 0x2248, 0x2244,
        0x235C, 0x224A, 0x2084, 0x2086, 0x2260, 0x2262, 0x2360, 0x2362, 0x2266, 0x15A6, 0x2304, 0x2230
    };
    static const uint16_t words[] = {
        0x0038, 0x0034, 0x13F8, 0x0048, 0x004C, 0x0024, 0x0028, 0x002C, 0x139C, 0x13A0, 0x13A4,
        0x1398, 0x13D4, 0x1414, 0x1A68, 0x159C, 0x13A8, 0x13AC, 0x13B0, 0x1488, 0x148C, 0x1490,
        0x2070, 0x1BD0, 0x1BD4, 0x22B8, 0x2258, 0x225C
    };
    if (!u32(g, READY)) return;
    for (unsigned i = 0; i < sizeof bytes / sizeof *bytes; ++i) w8(g, f + bytes[i], 0);
    for (unsigned i = 0; i < sizeof halves / sizeof *halves; ++i) w16(g, f + halves[i], 0);
    for (unsigned i = 0; i < sizeof words / sizeof *words; ++i) w32(g, f + words[i], 0);
    const uint32_t health = first_health(g, f);
    w16(g, f + F_HEALTH, health);
    w16(g, f + 0x2008u, health);
    load_character(g, f);
    w8(g, f + 0x1FBCu, 1);
    w32(g, f + 0x1D00u, s8(g, f + F_SIDE) == 1 ? 0x0C227064u : 0x0C226864u);
    w32(g, f + F_POINTS, f + 0x100Cu);
    w32(g, f + F_LAST_POINTS, f + 0x115Cu);
    load_hands(g, f);
    set32(g, f, 0x400u);
    start_motion(g, f, stance(g, f, 0));
    keep_stances(g, f);
    copy_words(g, f + 0x14F0u, 0x0C10D3C4u + 0x6Cu * u8(g, f + F_CHARACTER), 27);
    load_trails(g, f);
    w32(g, f + 0x230Cu, u32(g, f + F_X));
    w32(g, f + 0x2310u, u32(g, f + F_Z));
    run_fighter(g, f);
}
