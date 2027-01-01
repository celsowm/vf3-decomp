/* What a blow does to a fighter. */
#include "fighter_core.h"

#pragma STDC FP_CONTRACT OFF

/* 0x0C0B12D4 */
static void take_health(vf3_retail *g, uint32_t f, uint32_t other, int32_t damage)
{
    const uint32_t mode = u32(g, G_MODE);
    int32_t health = (int32_t)u16(g, f + F_HEALTH);
    if (health) {
        w16(g, other + 0x2274u, (uint32_t)damage);
        if (damage > 0 && u8(g, f + F_CHARACTER) == 9u) w8(g, 0x0C29C0D2u, 0x20);
    }
    if (!(mode & 0xC00u)) { /* not a practice that refills */
        if (mode & 0x30030000u) return;
        if (!(u32(g, G_EVENTS) & 0x20000u)) health -= damage;
        if (health < 1) {
            health = 0;
            set32(g, f + F_STATE, S_KO);
        }
    }
    w16(g, f + F_HEALTH, (uint32_t)health);
}

void lose_health(vf3_retail *g, uint32_t f, uint32_t other, int32_t damage)
{
    w16(g, f + 0x2304u, (uint32_t)damage);
    take_health(g, f, other, damage);
}

/* The damage of a whole combination, on the attacker's record. */
void count_damage(vf3_retail *g, uint32_t f, uint32_t other, int32_t damage, uint32_t hits)
{
    if (u8(g, f + F_JUGGLE_HITS) || u8(g, f + 0x23A4u) || hits > 1u)
        damage += (int32_t)u16(g, other + 0x224Au);
    w16(g, other + 0x224Au, (uint32_t)damage);
}

/* ---- the reaction to a blow, 0x0C074AFE ---- */

/* 0x0C074930: a blow to the guard, by its height and side. */
static uint32_t guard_motion(const vf3_retail *g, uint32_t attacker, uint32_t f, uint32_t motion,
                             uint32_t blow)
{
    const uint32_t level = u8(g, attacker + F_HIT_CLASS);
    uint32_t table, flags = 0, pick = 0;
    switch (level) {
    case 0: table = 0x0C031938u; break;
    case 1: table = (blow & 0xFFu) == 11u ? 0x0C031968u : 0x0C031998u; break;
    case 3: table = 0x0C031908u; break;
    case 2: case 5: case 6:
        flags = u32(g, f + F_FLAGS);
        if (!(flags & M_CROUCH)) return motion;
        table = 0x0C0319C8u;
        break;
    default: return motion;
    }
    if (u32(g, attacker + F_RESULT) & 1u) pick = u8(g, attacker + F_DAMAGE) < 30u ? 3u : 6u;
    if (blow & 0x84000000u) { /* from the left or the right */
        const uint32_t mirrored = (flags >> 10 ^ (u32(g, attacker) ^ u32(g, f)) >> 25) & 1u;
        pick += ((mirrored ? ~blow : blow) & 0x80000000u) ? 1u : 2u;
    }
    if (u8(g, f + F_CHARACTER) == 12u) pick += 12u;
    return u16(g, table + 2u * pick);
}

/* Some falls have another motion when the body is already low. */
static uint32_t low_fall(const vf3_retail *g, uint32_t attacker, uint32_t f, uint32_t motion)
{
    const float height = f32(g, f + F_HIPS_Y) - f32(g, attacker + F_GROUND);
    switch (motion) {
    case 0x1A2: case 0x60F: return height > 0.75f ? motion : 0x1A3u;
    case 0x26E: return height > 0x1.333332p-1f ? motion : 0x4E4u;
    case 0x531: case 0x75F: return height > 0.5f ? motion : 0x668u;
    default: break;
    }
    if (u8(g, f + F_CHARACTER) == 11u) {
        if (motion == 0x39Du) return 0x6F5u;
        if (motion == 0x39Cu) return 0x6F6u;
    }
    return motion;
}

/* level: 0 guarded, 1-4 and 6 harder and harder, 5 lying on the ground.
 * motion is one that is already decided, or 0. */
uint32_t pick_reaction(vf3_retail *g, uint32_t attacker, uint32_t f, uint32_t level,
                       uint32_t motion, uint32_t *known)
{
    if (motion) return low_fall(g, attacker, f, motion);
    uint32_t flags = u32(g, f + F_FLAGS);
    const int32_t turn = s16(g, f + F_TURN);
    if ((flags & M_TURNS) && u16(g, f + F_FRAME) * 2u <= u16(g, f + F_RECOVERY_END)
        && (turn <= -0x4000 || turn >= 0x4000)) { /* struck while turning: has not turned yet */
        flags &= ~M_TURNS;
        w32(g, f + F_FLAGS, flags);
        w32(g, f + F_RANGE, u32(g, f + F_RANGE) ^ 0x80000000u);
    }
    if (known) *known = flags;
    const int behind = (u32(g, f + F_RANGE) & 0x80000000u) != 0;
    if (flags & 0x20u) {
        const uint32_t from = u16(g, attacker + F_HIT_ANGLE) + u16(g, attacker + F_ANGLE)
                            - u16(g, f + F_BODY_ANGLE) + 0x4000u;
        return u32(g, from & 0x8000u ? 0x0C102E90u : 0x0C102E8Cu);
    }
    if (u32(g, f + F_FLAGS2) & 0x100u) return u32(g, behind ? 0x0C102E98u : 0x0C102E94u);

    const uint32_t blow = u32(g, attacker + F_HIT_FLAGS);
    uint32_t at;
    if (level == 5u) {
        at = flags & 0x00100000u ? 42u : 40u;
    } else {
        at = 8u * (level == 6u ? 2u : level) + (flags & M_CROUCH ? 4u : 0u) + (behind ? 2u : 0u)
           + ((blow >> 31 ^ (u32(g, attacker) ^ u32(g, f)) >> 25 ^ flags >> 10) & 1u);
    }
    if (flags & 0x40u) return u32(g, 0x0C102E9Cu + 4u * at);
    const uint32_t lists = u8(g, f + F_CHARACTER) == 12u ? 0x0C106804u : 0x0C10675Cu;
    motion = u32(g, u32(g, lists + 4u * (blow & 0xFFu)) + 4u * at);
    const uint32_t damage = u8(g, attacker + F_DAMAGE);
    if (level == 5u) {
        if (damage < 16u) return flags & 0x00100000u ? 0xB6Eu : 0x68Bu;
        if (damage > 30u) return flags & 0x00100000u ? 0xB6Du : 0x664u;
        return motion;
    }
    if (level == 4u && behind)
        return !u8(g, attacker + F_HIT_CLASS) && (blow & 0xFFu) != 0x11u ? 0x8BFu : motion;
    if (level == 0u) return guard_motion(g, attacker, f, motion, blow);
    return low_fall(g, attacker, f, motion);
}
