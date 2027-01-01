/* A strike that touched the other fighter: is it guarded, caught, a counter;
 * how much does it hurt and where does it send them. */
#include "fighter_core.h"

#include <math.h>

#pragma STDC FP_CONTRACT OFF

/* F_RESULT of the attacker */
#define R_GUARDED 0x001u
#define R_HIT     0x002u
#define R_COUNTER 0x004u
#define R_FELL    0x008u
#define R_LAST    0x010u   /* the blow that ends the round */
#define R_HEAD    0x020u
#define R_LATE    0x100u   /* in the other's recovery */
#define R_BROKE   0x200u   /* through the guard, at half force */

/* F_REQUEST and F_NEXT_REQUEST */
enum { FALL = 0x0A, THROWS = 0x0D, CAUGHT = 0x0C, FLINCH = 0x0E, CROUCH_GUARD = 0x0F, STRUCK = 0x19 };
#define ASK(kind, motion) ((uint32_t)(kind) << 24 | (motion))

/* Attack classes: 0 high, 1 middle, 2 low, 3 and 4 on the ground, 5 and 6 sweeps. */
enum { HIGH = 0, MIDDLE = 1, LOW = 2, DOWN = 4, NEVER = 0xFF };

typedef struct {
    uint32_t attacker, f;
    uint32_t flags, flags2;  /* of the fighter that is struck */
    uint32_t blow, class;    /* F_HIT_FLAGS, F_HIT_CLASS */
    uint32_t weight;         /* row of the force table at 0x0C0F3518 */
    uint32_t angle;
    uint32_t level;          /* of the reaction */
    int32_t damage;
    float force;
} blow;

static float root(float value) { return 0x1.ad7f28p-24f > value ? 0.0f : sqrtf(value); }
static void sound(vf3_retail *g, uint32_t request)
{
    note_sound(g, request);
    play_sound(g, request);
}

/* The attacker met a guard that turns the strike aside. */
static void parry(vf3_retail *g, uint32_t attacker, uint32_t f)
{
    const int left = (u32(g, attacker + F_RANGE_BITS) & 0x80000000u) != 0;
    const uint32_t angle = (uint32_t)s16(g, attacker + F_FACE_ANGLE);
    w16(g, f + F_RECOVERY_END, 12);
    w8(g, attacker + F_RATE_LOCK, u8(g, attacker + F_RATE_LOCK) + 22u);
    w8(g, attacker + 0x203Bu, left ? 1u : 2u);
    const float each = 1.0f / (float)u8(g, attacker + F_RATE_LOCK);
    const float side = (left ? 0x1.333332p-2f : -0x1.333332p-2f) * each;
    float near_x = side, near_z = -0x1.999998p-5f * each, far_x = side, far_z = -0x1.999998p-2f * each;
    turn_pair(angle, &near_x, &near_z);
    turn_pair(angle, &far_x, &far_z);
    wf(g, attacker + 0x191Cu, near_x);
    wf(g, attacker + 0x1920u, 0.25f * each);
    wf(g, attacker + 0x1924u, near_z);
    wf(g, attacker + 0x1928u, far_x);
    wf(g, attacker + 0x192Cu, far_z);
    w16(g, attacker + F_RATE, 0x80);
}

/* Strikes that pass by. */
static int misses(const vf3_retail *g, const blow *b)
{
    if (b->class == NEVER || u8(g, b->f + F_ACTION_KIND) == 0x18u) return 1;
    if (b->class == HIGH && (b->flags & M_CROUCH)
        && !((b->flags & M_ATTACK) && (b->flags & M_RECOVERY))) return 1;
    if (!(b->flags & 0x18000u) || (b->flags2 & 0x40000000u) || b->class == DOWN) return 0;
    if (b->flags2 & 8u) return u8(g, b->f + F_STEP) < 5u;
    return !(u32(g, b->f + F_HEADER) & M_ATTACK) || (b->flags & M_STARTUP);
}

enum { OPEN, GUARDS_HIGH, GUARDS_LOW, CATCHES, BREAKS };

static int guard(const vf3_retail *g, const blow *b)
{
    const int low = b->class == 5u || b->class == 6u || b->class == LOW;
    int soft = low; /* the guard is the right one */
    if (!(b->flags & 0x40000u) || (u32(g, b->f + F_RANGE) & 0x80000000u)) return OPEN;
    if (b->flags & M_CROUCH) {
        if (u32(g, b->attacker + F_RANGE_BITS) & 0x40000000u) return CATCHES;
        if (!low && (b->blow & 0x20000000u)) return GUARDS_LOW;
    } else {
        if (!low && (b->blow & 0x00400000u)) return GUARDS_LOW;
        soft = !low;
    }
    if (soft && !(b->blow & 0x01000000u)) return GUARDS_HIGH;
    return b->blow & 0x10000000u ? BREAKS : OPEN;
}

/* A fighter that guards low walks into a throw. */
static void catch_low(vf3_retail *g, const blow *b)
{
    const uint32_t motion = u32(g, b->attacker + 0x1A6Cu);
    w32(g, b->f + F_NEXT_REQUEST, motion);
    const uint32_t throw = motion_command(g, motion, 5);
    if (!throw) return;
    w32(g, b->attacker + F_NEXT_REQUEST, ASK(THROWS, 0) + u16(g, throw + 1u));
    w8(g, b->attacker + F_DAMAGE, u8(g, throw + 3u));
}

/* What the attacker's input may go on with after a hit (1) or a guard (2). */
static void allow_follow_up(vf3_retail *g, uint32_t attacker, uint32_t after)
{
    if (!(u16(g, attacker + 0x1BA4u) & after)) return;
    w32(g, attacker + 0x1B9Cu, u32(g, attacker + 0x1BA8u));
    w16(g, attacker + 0x1BA0u, u16(g, attacker + 0x1BA6u));
}

static void hold_both(vf3_retail *g, const blow *b, uint32_t stun, uint32_t pause)
{
    w16(g, b->f + F_STUN, stun);
    w8(g, b->f + 0x23A5u, pause);
    w8(g, b->attacker + 0x23A5u, pause);
}

static uint32_t reaction(vf3_retail *g, blow *b, uint32_t level)
{
    return pick_reaction(g, b->attacker, b->f, level, 0, &b->flags);
}

static void guarded(vf3_retail *g, blow *b, int kind)
{
    sound(g, 99);
    if (kind == GUARDS_HIGH) {
        w32(g, b->attacker + 0x1BC0u, u32(g, b->attacker + 0x1BC0u) - 1u);
        w32(g, b->attacker + 0x1BC4u, u32(g, b->attacker + 0x1BC4u) + 1u);
    }
    set32(g, b->attacker + F_RESULT, R_GUARDED | (kind == GUARDS_LOW ? 0x800u : 0u));
    w32(g, b->attacker + F_REQUEST, ASK(STRUCK, 2));
    const uint32_t motion = reaction(g, b, kind == GUARDS_LOW ? 1u : 0u);
    w32(g, b->f + F_NEXT_REQUEST, ASK(kind == GUARDS_LOW ? FLINCH : CROUCH_GUARD, 0) + motion);
    w16(g, b->f + F_GUARDED_ATTACK, u16(g, b->attacker + F_ATTACK_COUNT));
    allow_follow_up(g, b->attacker, 2);
    uint32_t stun = u8(g, b->attacker + 0x1A4Eu);
    if (!stun) {
        stun = (uint32_t)b->damage / 3u * 2u + 6u;
        if (stun > 24u) stun = 24;
    }
    hold_both(g, b, stun, stun + 8u > 30u ? 30u : stun + 8u);
    b->damage = 0;
}

/* The same strike weighs more or less by where and when it lands. */
static void weigh_damage(vf3_retail *g, blow *b)
{
    const uint32_t a = b->attacker, f = b->f, parts = u32(g, f + F_PARTS);
    const uint32_t flags = b->flags, flags2 = b->flags2, hits = u8(g, f + F_JUGGLE_HITS);
    const uint32_t others = u8(g, f + F_DAMAGE);
    const int plain = !(u32(g, a + F_FLAGS2) & 0x1000u), sinks = (u32(g, a + F_HEADER) & 0x80000u) != 0;
    const int same = (int32_t)u16(g, a + F_MOTION) == s16(g, a + 0x1BD8u);
    uint32_t result = u32(g, a + F_RESULT);
    int32_t full = b->damage, damage = full, extra = 0;
    if (plain) {
        int late = (flags2 & 4u) != 0, counter = 0;
        if (!late && !(flags2 & 0x1000u) && (u32(g, f + F_HEADER) & M_ATTACK)) {
            counter = (flags & M_STARTUP) != 0;
            late = !counter && (flags & M_RECOVERY);
            if (!counter && !late) counter = (flags & M_ATTACK) != 0;
        }
        if (late && u16(g, f + F_RECOVERY_END) < u16(g, f + F_FRAME)) {
            late = 0;
            counter = (flags & M_ATTACK) != 0;
        }
        if (late) {
            b->level = 0x22;
            result |= R_LATE;
            extra = (int32_t)(others >> 3);
        }
        if (counter) {
            b->level = 3;
            result |= R_COUNTER;
            extra = (int32_t)(others >> 1);
            w32(g, a + F_REQUEST, ASK(STRUCK, 4));
        }
    }
    if ((flags & 0x08080000u) && hits >= 2u) {
        result |= 0x80000u;
        damage -= full >> 2;
    } else if ((flags & 0x20000u) && !(flags & 0x8000u) && u32(g, f + 0x14CCu)
               && !(b->class == DOWN && !sinks)) {
        result |= 0x200000u;
        damage -= full >> 2;
    } else if (plain && b->class == DOWN && sinks && (flags & 0x28000u)) {
        if (!(parts & 0xF8C78700u)) {
            result |= 0x100000u;
            damage -= full >> 2;
        }
    } else if (plain && (b->class != DOWN || sinks) && hits < 2u) {
        if (!(flags & 0x40000u) && !(parts & 0x1FFBFFF0u)) {
            result |= R_HEAD;
            damage += full >> 2;
        } else if ((flags2 & 0x6000u) || ((flags & 8u) && !(flags & M_ATTACK))) {
            result |= 0x20000u;
            damage += full >> 2;
        } else if ((flags & M_CROUCH) && !(flags & 0x40000u) && !(flags & M_BUSY)
                   && (b->class == MIDDLE || b->class == 3u)) {
            result |= 0x40000u;
            damage += full >> 3;
        }
    }
    if (flags & M_JUMP) { /* a fighter in the air takes less every time */
        if (hits >= 5u) damage -= damage >> 2;
        else if (hits == 4u) damage -= damage >> 3;
        if (hits > 1u && same) damage -= damage >> 2;
    }
    w16(g, a + 0x1BD8u, u16(g, a + F_MOTION));
    damage += extra;
    if (damage > full + (full >> 1)) damage = full + (full >> 1);
    w32(g, a + F_RESULT, result);
    if (s16(g, a + 0x208Au) > 0 && hits > 1u) damage >>= 1;
    w16(g, f + 0x2230u, (uint32_t)damage);
    b->damage = damage;
}

static void blow_sound(vf3_retail *g, const blow *b)
{
    const uint32_t a = b->attacker, limb = u8(g, a + F_HIT_PART), own = u8(g, a + F_HIT_SOUND);
    const uint32_t health = u16(g, b->f + F_HEALTH), damage = (uint32_t)b->damage;
    const int fist = limb == 5u || limb == 6u, metal = u8(g, b->f + F_CHARACTER) == 9u;
    if (!damage || (u32(g, a + F_FLAGS) & 0x2000u)) return;
    if (own && (own == 0x31u || own == 0x35u || own == 0x39u || own == 0x2Du) && damage >= 35u) {
        sound(g, 0x3C);
        return;
    }
    if (own)
        for (uint32_t at = u32(g, 0x0C10B28Cu + ((own - 1u) & ~3u)); u32(g, at); at += 4u)
            sound(g, u32(g, at));
    if (!own || (b->class == DOWN && !metal)) {
        const uint32_t glove = u8(g, (fist ? 0x0C0F3712u : 0x0C0F372Cu) + u8(g, a + F_COSTUME));
        const uint32_t heavy = damage > 34u ? 2u : damage > 19u ? 1u : 0u;
        const uint32_t row = heavy + (glove ? glove == 1u ? 12u : 24u : 0u);
        uint32_t request = u32(g, (fist ? 0x0C0F37D8u : 0x0C0F3748u) + 4u * row);
        if ((u32(g, a + F_RESULT) & 0x20024u) || (health && health <= damage)) {
            if (fist || limb == 0x1Au || limb == 0x1Bu) request = 0x3F;
            else if (limb == 9u || limb == 10u || limb == 14u || limb == 15u) {
                if (b->blow & 0x40800000u) request = 0x68;
                else if (damage < 30u) request = 0x69;
            }
        }
        sound(g, request);
    }
    if (metal) sound(g, fist ? 0x65 : 0x66);
}

/* Light blows with the arms do not stop a fighter that holds out. */
static int shrugs_off(const vf3_retail *g, const blow *b)
{
    const uint32_t limb = u8(g, b->attacker + F_HIT_PART);
    const int arm = (limb >= 3u && limb <= 6u) || limb == 0x1Au || limb == 0x1Bu;
    return (b->flags2 & 0x20000000u) && arm && b->damage < 22
           && (int32_t)u16(g, b->f + F_HEALTH) != b->damage;
}

static int only_flinches(const vf3_retail *g, const blow *b)
{
    if ((b->flags & 0x08000060u) || (b->blow & 0x40000000u) || (b->flags2 & 0x100u)) return 0;
    if (b->damage >= (int32_t)u16(g, b->f + F_HEALTH)) return 0;
    if (b->blow & 0x02000000u) return 1;
    if (b->damage >= 30 || ((b->blow & 0x00800000u) && !(b->flags & M_CROUCH))) return 0;
    return b->class != MIDDLE || (b->flags & 0x1000u) || !(b->flags & 0x80u);
}

static void flinch(vf3_retail *g, blow *b)
{
    w32(g, b->f + F_NEXT_REQUEST, ASK(FLINCH, 0) + reaction(g, b, b->level & 31u));
    uint32_t stun = u8(g, b->attacker + (b->level == 3u ? 0x1A71u : 0x1A70u));
    if (!stun) stun = (uint32_t)b->damage * 4u / 5u + 6u;
    hold_both(g, b, stun, b->level == 3u ? stun : stun + 9u);
}

static void stun_after(vf3_retail *g, uint32_t f, int32_t stun)
{
    w16(g, f + F_STUN, stun < 0 ? 0u : (uint32_t)stun);
}

/* The fall, and how steep it starts. */
static int32_t fall(vf3_retail *g, blow *b)
{
    const uint32_t a = b->attacker, f = b->f;
    const int twelfth = u8(g, f + F_CHARACTER) == 12u;
    uint32_t motion = reaction(g, b, 4);
    const uint32_t flags = u32(g, f + F_FLAGS);
    if (flags & (M_JUMP | 0x20000u)) {
        motion = twelfth ? 0x531u : 0x60Fu;
        if (flags & 0x00100000u) motion = twelfth ? 0x532u : 0x26Eu;
    }
    motion = pick_reaction(g, a, f, 0, motion, &b->flags);
    if (motion == 0x4F1u && (int32_t)u16(g, f + F_HEALTH) <= b->damage) motion = 0x60F;
    w32(g, f + F_NEXT_REQUEST, ASK(FALL, 0) + motion);
    stun_after(g, f, b->damage - 22);
    const uint32_t own = motion_command(g, motion, 0x11);
    if (own) {
        b->force *= f32(g, own + 3u);
        return (int32_t)u16(g, own + 1u);
    }
    const unsigned how = u32(g, f + F_FLAGS) & M_JUMP ? 2u : b->level == 3u ? 1u : 0u;
    int32_t rise = (int32_t)u16(g, b->weight + 0x18u + 2u * how);
    b->force *= f32(g, b->weight + 8u + 4u * how);
    const int32_t launches = (int32_t)u8(g, f + F_LAUNCHES);
    if (launches > 1) { /* flatter every time */
        /* 0x600 for another strike than the last, but that was noted already. */
        const int32_t least = rise >= 0x1200 ? 0x1200 : 0;
        rise -= (launches - 1) * 0xA80;
        if ((uint32_t)rise < (uint32_t)least) rise = least;
    }
    return rise > 0x3D00 ? 0x3D00 : rise;
}

static void launch(vf3_retail *g, const blow *b, int32_t rise)
{
    float up, along, x, z;
    const float speed = root(b->force / fmaf(0x1.333332p-3f, f32(g, b->f + 0x141Cu), 20.25f));
    const float lift = f32(g, b->f + 0x2268u);
    sine_cosine((uint32_t)rise, &up, &along);
    sine_cosine(b->angle, &x, &z);
    up *= speed;
    wf(g, b->f + F_LAUNCH_Y, lift == 0.0f ? up : up * lift);
    wf(g, b->f + F_LAUNCH_X, -(x * along * speed));
    wf(g, b->f + F_LAUNCH_Z, -(along * z * speed));
}

/* What the practice screen shows. */
static void count_combination(vf3_retail *g, const blow *b)
{
    const uint32_t f = b->f, mode = u32(g, G_MODE);
    const uint32_t hits = u8(g, f + F_JUGGLE_HITS), launches = u8(g, f + F_LAUNCHES);
    uint32_t sum = (uint32_t)b->damage;
    if (hits > 1u || u8(g, f + 0x2365u) || (hits && launches && hits != launches))
        sum += u16(g, b->attacker + 0x224Au);
    w16(g, b->attacker + 0x224Au, sum);
    if (!(mode & 0xC00u) && !((mode & 0x3000000u) && (u32(g, G_PHASE) & 0xC00000u))) return;
    if (u8(g, G_TRAINING) != 3u) return;
    const uint32_t at = 4u * u8(g, b->attacker + F_CHARACTER);
    const uint32_t most = 0x0C11F3B8u + at, longest = 0x0C11F3ECu + at;
    if (u32(g, most) < sum) w32(g, most, sum);
    sum = hits + u8(g, f + 0x2365u);
    if (u32(g, longest) < sum) w32(g, longest, sum);
}

/* A fighter that is held takes the blow as part of the throw. */
static void strike_held(vf3_retail *g, uint32_t attacker, uint32_t f) /* 0x0C0B1134 */
{
    const uint32_t action = u32(g, f + F_ACTION), motion = action & 0xFFFFu;
    const uint32_t throw = motion_command(g, motion, 5);
    uint32_t next = u16(g, throw + 1u), damage = u8(g, throw + 3u), flags = u32(g, attacker + F_FLAGS);
    if (action & 0x8000u) next ^= 0x8000u;
    w32(g, attacker + F_NEXT_REQUEST, ASK(THROWS, 0) + next);
    w32(g, attacker + F_Y, u32(g, f + F_Y));
    touch_ground(g, attacker, &flags);
    if (damage) damage += u8(g, attacker + F_DAMAGE) >> 1;
    w8(g, attacker + F_DAMAGE, damage);
    w32(g, f + F_NEXT_REQUEST, ASK(CAUGHT, 0) + motion);
    clear32(g, f, S_HELPLESS);
    w32(g, attacker + F_FLAGS, flags & ~0x400u);
    clear32(g, attacker, S_MIRRORED);
    if (u32(g, f) & 0x200000u) set32(g, attacker, S_MIRRORED);
}

void strike(vf3_retail *g, uint32_t attacker, uint32_t f)
{
    blow b = {
        .attacker = attacker, .f = f,
        .flags = u32(g, f + F_FLAGS), .flags2 = u32(g, f + F_FLAGS2),
        .blow = u32(g, attacker + F_HIT_FLAGS), .class = u8(g, attacker + F_HIT_CLASS),
        .weight = 0x0C0F3518u + 32u * u8(g, attacker + F_LAUNCH_CLASS),
        .angle = (uint32_t)(s16(g, attacker + F_HIT_ANGLE) + s16(g, attacker + F_ANGLE)),
        .level = 2, .damage = (int32_t)u8(g, attacker + F_DAMAGE)
    };
    w32(g, attacker + 0x1BC0u, u32(g, attacker + 0x1BC0u) + 1u);
    if (u8(g, f + F_ACTION_KIND) == 0x14u && u8(g, f + F_NEXT_REQUEST + 3u) != CAUGHT) {
        strike_held(g, attacker, f);
        return;
    }
    if (misses(g, &b)) {
        w32(g, attacker + 0x1BC0u, u32(g, attacker + 0x1BC0u) - 1u);
        return;
    }
    if ((b.flags2 & 0x400000u) && (u32(g, f + F_RANGE) & 0x80000u)
        && (u32(g, attacker + F_RANGE_BITS) & 0x280000u)) {
        parry(g, attacker, f);
        return;
    }
    b.force = root((float)b.damage * 0x1.11111p-5f) * 0x1.333332p-4f * f32(g, b.weight);
    const uint32_t own = u32(g, attacker + F_FLAGS);
    if ((own & M_JUMP) && (own & 0x80000u)
        && (int16_t)(b.angle - u16(g, attacker + 0xFF6u) + 0x4000u) >= 0) {
        wf(g, attacker + F_SPEED_X, f32(g, attacker + F_SPEED_X) * 0.5f);
        wf(g, attacker + F_SPEED_Z, f32(g, attacker + F_SPEED_Z) * 0.5f);
    }

    const int kind = guard(g, &b);
    int32_t rise = 0;
    int moves = 1;
    if (kind == CATCHES) {
        catch_low(g, &b);
        return;
    }
    if (kind == GUARDS_HIGH || kind == GUARDS_LOW) guarded(g, &b, kind);
    else {
        if (kind == BREAKS) {
            if (b.blow & 0x01000000u) b.damage >>= 1;
            b.force *= 0.5f;
            b.level = 1;
            set32(g, attacker + F_RESULT, R_BROKE);
        }
        set32(g, attacker + F_RESULT, R_HIT);
        w8(g, f + F_JUGGLE_HITS, u8(g, f + F_JUGGLE_HITS) + 1u);
        w32(g, attacker + F_REQUEST, ASK(STRUCK, 1));
        allow_follow_up(g, attacker, 1);
        weigh_damage(g, &b);
        blow_sound(g, &b);
        const int held = (b.flags & 0x8000u) != 0;
        int lies = held && (own & 0x200u);
        if (!held && (b.flags & 0x20000u)) w8(g, f + F_LAUNCHES, u8(g, f + F_LAUNCHES) + 1u);
        if (!held && !(b.flags & 0x20000u) && shrugs_off(g, &b)) moves = 0;
        else if (!held && !(b.flags & 0x20000u) && only_flinches(g, &b)) flinch(g, &b);
        else {
            if (!lies && u8(g, 0x0C0F36F8u + u8(g, f + F_COSTUME))) set32(g, f + 0x2070u, 1);
            set32(g, attacker + F_RESULT, R_FELL);
            if (!held) lies = (own & 0x200u) && !(own & M_JUMP) && (own & 0x100000u);
            if (lies) {
                w32(g, f + F_NEXT_REQUEST, ASK(FALL, 0x10000u) + reaction(g, &b, 5));
                stun_after(g, f, b.damage - 14);
                moves = 0;
            } else rise = fall(g, &b);
        }
    }
    if (moves) launch(g, &b, rise);
    if (u32(g, attacker + F_RESULT) & R_HIT) count_combination(g, &b);
    if (s32_clock(g) < 1) return;
    if ((int32_t)u16(g, f + F_HEALTH) <= b.damage) set32(g, attacker + F_RESULT, R_LAST);
    lose_health(g, f, attacker, b.damage);
}
