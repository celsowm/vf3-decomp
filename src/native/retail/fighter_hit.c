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
