/* pair_flags.c - SH-4 0x8C0B08A4, one fighter against the other.  The helpers
 * at 0x8C0B0F28 (both facing windows) and 0x8C0B0FD2 (side bits) are inlined.
 * The FPU runs round-toward-zero, as the game sets it. */
#include "pair_flags.h"
#include "atan_table.h"

#include <fenv.h>
#include <math.h>
#include <string.h>

static float bits(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }

static float sub(float a, float b) { volatile float r = a - b; return r; }
static float add(float a, float b) { volatile float r = a + b; return r; }
static float mul(float a, float b) { volatile float r = a * b; return r; }
static float mac(float a, float b, float c)
{
    volatile float r = fmaf(a, b, c);
    return r;
}

static float root(float squared)
{
    if (bits(0x33D6BF94u) > squared) return 0.0f; /* 1e-7 */
    volatile float r = sqrtf(squared);
    return r;
}

/* Binary angle of (x, z), through the atan table of the image. */
static uint16_t heading(const vf3_pair_env *env, float x, float z)
{
    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = (float *)(void *)env->image;
    a.ram_base = 0x0C010000u;
    a.ram_bytes = env->image_bytes;
    a.fpscr = 0x00040001u;
    a.fr[4] = x;
    a.fr[5] = z;
    vf3_native_atan_table(&a);
    return (uint16_t)a.r[0];
}

/* -30 degrees .. 30 degrees, as a signed binary angle */
static int ahead(int16_t angle) { return angle <= 0x1554 && angle >= -0x1554; }

/* 0x8C0B0F28: are both fighters turned along the line between them? */
static int windows(uint16_t own, uint16_t other, uint16_t angle,
                   uint32_t found, uint32_t *out)
{
    const uint16_t a = (uint16_t)(own - angle);
    const uint16_t b = (uint16_t)(other - angle);
    if (ahead((int16_t)(a ^ 0x8000u)) && ahead((int16_t)(b ^ 0x8000u))) {
        *out |= 0x2000u;
        return 1;
    }
    if (!(found & 0x00080000u)) return 0;
    if (ahead((int16_t)b)) *out |= 0x00200000u;
    if (ahead((int16_t)(b ^ 0x8000u))) *out |= 0x00800000u;
    return 1;
}

/* 0x8C0B0FD2: which side the opponent's face is on */
static void side(const vf3_pair_fighter *self, const vf3_pair_fighter *foe,
                 uint16_t angle, uint32_t *out)
{
    if (*out & 0x00A02000u) return;
    const int16_t turn =
        (int16_t)(((uint32_t)foe->face - angle) ^ 0x8000u);
    const uint32_t parity =
        ((self->flags0 >> 25) ^ (self->flags72 >> 10)) & 1u;
    int low;
    if (turn <= -0x1554 && turn >= -27300) low = parity == 0u;
    else if (turn >= 0x1554 && turn <= 0x6AA4) low = parity != 0u;
    else return;
    *out |= low ? 0x0800u : 0x1000u;
}

int vf3_pair_flags(vf3_pair_fighter *self, vf3_pair_fighter *foe,
                   const vf3_pair_env *env)
{
    const int saved = fegetround();
    fesetround(FE_TOWARDZERO);

    const float dx = sub(foe->body[0], self->body[0]);
    const float dy = sub(foe->body[1], self->body[1]);
    const float dz = sub(foe->body[2], self->body[2]);
    self->distance3d = root(mac(dz, dz, mac(dy, dy, mul(dx, dx))));
    const float distance = root(mac(dz, dz, mul(dx, dx)));
    self->distance = distance;

    const uint32_t f0 = self->flags0, f72 = self->flags72;
    const uint32_t of0 = foe->flags0, of72 = foe->flags72;
    const uint32_t foe_air = of0 & 0x00800000u;
    uint32_t found = 0;  /* becomes +0x50 */
    uint32_t extra = 0;  /* becomes +0x13B8 */
    uint32_t sides = 0;  /* the helpers' local: how the two stand */
    int special = 0;

    /* The angle towards the opponent: from the positions, or the one kept. */
    uint16_t angle;
    if (foe->motion == 1515u || (!(f0 & 0x00800000u) && foe_air)) {
        const float x = sub(self->root_x, foe->root_x);
        const float z = sub(self->root_z, foe->root_z);
        fesetround(saved);
        angle = heading(env, x, z);
        fesetround(FE_TOWARDZERO);
        if ((env->global_b864 & 0x30000000u) && self->byte96 == 20u)
            angle = (uint16_t)(angle + 0x300u);
    } else {
        angle = foe->bearing1942;
        if (self->motion == 95u)
            angle = (uint16_t)(f0 & 0x02000000u ? angle - 0x400u
                                                : angle + 0x400u);
    }

    const uint32_t both72 = f72 | of72;
    if (!(both72 & 0x8000u) || (both72 & 0x10000u) ||
        !(bits(0x3E999999u) > distance))
        self->bearing = angle;

    if ((uint16_t)(angle - self->facing + 0x4000u) & 0x8000u)
        found = 0x80000000u;
    if (!((uint16_t)(angle - foe->facing + 0x4000u) & 0x8000u))
        found |= 0x40000000u;

    const uint32_t foe_bit17 = of72 & 0x00020000u;
    const uint32_t foe_bit27 = of72 & 0x08000000u;
    if (foe_bit17 && !foe_bit27) {
        if (of72 & 0x00100000u) found |= 0x04000000u;
        if (found & 0x40000000u) found |= 0x02000000u;
    }

    if (!(of72 & 0x00010000u) && !(of72 & 0x00800000u)) {
        if (of72 & 0x8000u)
            found |= 0x00100000u;
        else if (!(of72 & 0x00080000u) && foe_bit17 &&
                 (!foe_bit27 || self->word100 == 0u))
            found |= 0x00100000u;
    }
    if (ahead((int16_t)(self->facing - angle))) found |= 0x00080000u;

    if (!(foe->flags1a38 & 0x04000000u) && self->byte23a5) goto ranges;
    if (of72 & 0x08010021u) goto ranges;
    if (foe->flags4c & 0x0100u) goto ranges;

    if (!windows(self->facing, foe->facing, angle, found, &sides)) goto ranges;
    {
        uint16_t turned = (uint16_t)(foe->facing + 0x1000u);
        if (((of72 << 15) ^ of0) & 0x02000000u)
            turned = (uint16_t)(turned - 0x2000u);
        if (!windows(self->facing, turned, angle, found, &sides)) goto ranges;
    }
    side(self, foe, angle, &sides);

    if (!(self->flags4c & 0x01000000u) && (f72 & 0x08000000u)) goto ranges;

    if (of72 & 0x8000u) {
        const int16_t turn = (int16_t)(self->facing - angle);
        if (turn <= 0x2AA8 && turn >= -0x2AA8) {
            const float limit =
                found & 0x02000000u ? bits(0x3FC66666u) : 2.0f;
            if (!(distance > limit)) found |= 0x01000000u; /* r5, a constant */
        }
        goto ranges;
    }
    if (foe_bit17) goto ranges;

    if (of72 & 0x00800000u) {
        if (!(foe->flags1a38 & 0x04000000u)) {
            if (!(self->flags4c & 0x01000000u)) goto ranges;
            if (foe->frame > 4u || foe->frame > (foe->end_startup >> 1))
                goto ranges;
        }
    } else if (!(foe->flags4c & 0x00406000u) && !(of72 & 0x20640008u)) {
        goto ranges;
    }

    if (!foe_air && !(of72 & 64u)) {
        float limit = self->range_near;
        const float tenth = bits(0x3DCCCCCCu);
        if (foe->flags4c & 0x6000u) limit = add(limit, tenth);
        if (foe->byte97 == 12u) limit = add(limit, tenth);
        if ((sides & 0x00803800u) && !(distance > limit))
            found |= sides & 0x00803800u;
        if ((sides & 0x00200000u) && !(distance > self->range_far))
            found |= 0x00200000u;
    } else {
        float scale = 1.0f;
        if (self->byte97 == 12u && foe->byte97 == 12u)
            scale = bits(0x3F933333u);
        if (sides & 0x00800000u) {
            float limit = mul(self->range_mid, scale);
            if (foe->byte97 == 12u) {
                /* retail reuses the register: the scale is 0.1 from here on */
                scale = bits(0x3DCCCCCCu);
                limit = add(limit, scale);
            }
            if (!(distance > limit)) found |= 0x00400000u;
        }
        const float limit = mul(self->range_far, scale);
        if (sides & 0x00200000u) {
            if (!(distance > limit)) found |= 0x00040000u;
        } else if (sides & 0x0800u) {
            if (!(distance > limit)) found |= 0x0100u;
        } else if (sides & 0x1000u) {
            if (!(distance > limit)) found |= 0x0200u;
        }
    }

ranges:
    if ((of72 & 0x00800000u) && (of72 & 0x40000000u)) {
        uint16_t turn = (uint16_t)(self->facing - angle);
        if (found & 0x80000000u) turn ^= 0x8000u;
        const uint16_t back =
            (uint16_t)(((uint32_t)foe->facing - angle) ^ 0x8000u);
        if (ahead((int16_t)turn) && ahead((int16_t)back)) {
            extra |= foe->flags1a38 & 0xC0FFFF00u;
            if (distance > 2.0f) extra &= 0xFFFCCFFFu;
            if (distance > bits(0x3FE66666u)) extra &= 0xFFCBF5FFu;
            if (distance > bits(0x3FCCCCCCu)) extra &= 0xFFF7FFFFu;
        }
    }

    const uint32_t foe_top = foe->flags1a38 & 0x0F000000u;
    if (foe_top && foe->timer1a40 >= (int32_t)foe->frame) extra |= foe_top;

    int timing = 1;
    if (!(self->flags1a7c & 0x80000000u)) {
        self->flags1a7c = foe->value1a78;
        timing = self->flags1a7c != 0u;
    }
    if (timing && foe->timer1a76 < (int32_t)foe->frame) {
        self->flags1a7c = 0;
        foe->value1a78 = 0;
    }

    if (((extra >> 31) ^ (f0 >> 21)) & 1u) found |= 0x10000000u;
    if (!env->stage_byte52) found |= 0x20000000u;
    if (((((f0 ^ of0) >> 15) ^ f72) ^ of72) & 0x400u) found |= 0x08000000u;

    if (foe->byte59 == 20u && foe->byte55 != 12u &&
        (int32_t)self->frame == (int32_t)self->end_active - 1 &&
        !(distance > bits(0x3FB33333u)))
        special = 1;

    self->flags80 = found;
    self->value13b8 = extra;
    fesetround(saved);
    return special;
}
