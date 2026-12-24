/* body_push.c - SH-4 0x8C07413E, with the direction helper at 0x8C074592.
 * The pause flags and the angles 0x8C074592 also stores are the caller's.
 * The FPU runs round-toward-zero, as the game sets it. */
#include "body_push.h"

#include <fenv.h>
#include <math.h>
#include <string.h>

static float bits(uint32_t u) { float f; memcpy(&f, &u, 4); return f; }
static float add(float a, float b) { volatile float r = a + b; return r; }
static float sub(float a, float b) { volatile float r = a - b; return r; }
static float mul(float a, float b) { volatile float r = a * b; return r; }
static float mac(float a, float b, float c)
{
    volatile float r = fmaf(a, b, c);
    return r;
}

static void apart_direction(vf3_push_fighter *a, vf3_push_fighter *b,
                            vf3_push_contact *contact)
{
    const float dx = sub(a->body_x, b->body_x), dz = sub(a->body_z, b->body_z);
    const float squared = mac(dx, dx, mul(dz, dz));
    float x = squared, z = squared;
    if (squared != 0.0f) {
        volatile float inverse = 0.0f;
        if (!(bits(0x33D6BF94u) > squared)) { /* 1e-7 */
            volatile float length = sqrtf(squared);
            inverse = 1.0f / length;
        }
        x = mul(dx, inverse);
        z = mul(dz, inverse);
    }
    contact->direction[0] = x;
    contact->direction[1] = z;
    a->push[0] = a->push[2] = b->push[0] = b->push[2] = 0.0f;
}

/* The whole push to A, or to B, unless that one's +76 refuses it. */
static void all_to(int to_a, float total, const vf3_push_fighter *a,
                   const vf3_push_fighter *b, float *wa, float *wb)
{
    *wa = *wb = 0.0f;
    if (to_a) {
        if (!(a->flags76 & 0x01000000u)) *wa = total;
    } else if (!(b->flags76 & 0x01000000u)) {
        *wb = total;
    }
}

/* The weights when one of the profiles carries 0x00800000. */
static void profile_weights(const vf3_push_fighter *a, const vf3_push_fighter *b,
                            int count, float *wa, float *wb)
{
    const float half = 0.5f, extra = bits(0x3ECCCCCCu); /* 0.4 */
    float k = half;
    if (count >= 30) k = mac(bits(0x3C83126Du), (float)count, k); /* 0.016 */
    if (a->flags76 & 64u) k = sub(k, extra);
    if (b->flags76 & 64u) k = sub(k, extra);
    if (a->flags76 & 32u) k = add(k, extra);
    if (b->flags76 & 32u) k = add(k, extra);

    const int a_braced = !!(a->flags72 & 0x08000000u);
    const int b_braced = !!(b->flags72 & 0x08000000u);
    if ((a_braced && (a->flags72 & 0x00020000u)) ||
        (b_braced && (b->flags72 & 0x00020000u)))
        k = mul(k, half);
    else if (a_braced && b_braced)
        k = add(k, extra);
    if (bits(0x3E4CCCCCu) > k) k = bits(0x3E4CCCCCu); /* 0.2 */
    if (k > 1.0f) k = 1.0f;
    *wa = mul(*wa, k);
    *wb = mul(*wb, k);

    if (a->flags72 & b->flags72 & 0x00800000u) return;
    if (a->flags72 & 0x00800000u) {
        if (a->profile & 0x04000000u) {
            *wa = mul(*wa, half);
            *wb = add(*wb, *wa);
        } else {
            *wb = add(*wb, *wa);
            *wa = 0.0f;
        }
    } else if (b->flags72 & 0x00800000u) {
        if (b->profile & 0x04000000u) {
            *wb = mul(*wb, half);
            *wa = add(*wa, *wb);
        } else {
            *wa = add(*wa, *wb);
            *wb = 0.0f;
        }
    }
}

/* The weights when neither profile does. */
static void state_weights(const vf3_push_fighter *a, const vf3_push_fighter *b,
                          float *wa, float *wb)
{
    const uint32_t any = a->flags72 | b->flags72, both = a->flags72 & b->flags72;
    const uint32_t lead_any = a->flags76 | b->flags76;
    const uint32_t lead_both = a->flags76 & b->flags76;

    if ((lead_any & 0x00040000u) && !(lead_both & 0x00040000u)) {
        if (a->flags76 & 0x00040000u) {
            *wb = mul(*wb, 0.5f);
            *wa = add(*wa, *wb);
        } else {
            *wa = mul(*wa, 0.5f);
            *wb = add(*wb, *wa);
        }
    } else if (any & 4u) {
        const float little = bits(0x3DCCCCCCu); /* 0.1 */
        if (both & 4u) {
            *wa = *wb = 1.0f;
        } else if (a->flags72 & 4u) {
            *wa = mul(*wa, 3.0f);
            *wb = mul(*wb, little);
        } else {
            *wa = mul(*wa, little);
            *wb = mul(*wb, 3.0f);
        }
    } else if (any & 0x00200000u) {
        const float k = both & 0x00200000u ? 0.5f : bits(0x3E999999u); /* 0.3 */
        *wb = mul(*wb, k);
        *wa = mul(*wa, k);
    }
}

static void weigh_and_push(vf3_push_fighter *a, vf3_push_fighter *b,
                           const vf3_push_contact *contact,
                           float wall_a, float wall_b)
{
    const uint32_t any72 = a->flags72 | b->flags72;
    const uint32_t both72 = a->flags72 & b->flags72;
    const uint32_t either_state = a->state | b->state;
    if ((any72 & 0x100u) && !(both72 & 0x100u)) return;

    const float weight = mac(bits(0x3C23D70Au), (float)(contact->count - 1),
                             bits(0x3DCCCCCCu)); /* 0.1 + 0.01 (n - 1) */
    float ax = weight, az = weight, bx = weight, bz = weight;

    if (either_state & 0x00020000u) {
        /* A fighter in this state stays put and the other takes both shares. */
        if (a->state & 0x00020000u) {
            bx = bz = add(weight, weight);
            ax = az = 0.0f;
        }
        if (b->state & 0x00020000u) {
            ax = add(ax, bx);
            az = add(az, bz);
            bx = bz = 0.0f;
        }
    } else {
        float wa = weight, wb = weight;
        const uint32_t a_down = a->flags72 & 0x8000u, b_down = b->flags72 & 0x8000u;

        if (any72 & 0x00010000u) {
            int settled = 0;
            if (!(both72 & 0x00010000u)) {
                if (a->flags72 & 0x00010000u) {
                    if (b_down) { wb = 0.0f; settled = 1; }
                    else if (!(a->flags56 & 0x30u)) { wa = 0.0f; settled = 1; }
                } else {
                    if (a_down) { wa = 0.0f; settled = 1; }
                    else if (!(b->flags56 & 0x30u)) { wb = 0.0f; settled = 1; }
                }
            }
            if (!settled && ((a->flags72 ^ b->flags72) & 0x04000000u)) {
                if (b->flags72 & 0x04000000u) wa = 0.0f;
                else wb = 0.0f;
            }
        } else if ((a->flags72 & 0x200u) && b_down) {
            /* These two arms move the fighters vertically only. */
            wa = a->flags72 & 0x20000000u ? mul(wa, bits(0x3F2E147Au)) : 0.0f;
            a->push[1] = mul(contact->distance, wa);
            b->push[1] = mul(contact->distance, 0.0f);
            return;
        } else if ((b->flags72 & 0x200u) && a_down) {
            wb = b->flags72 & 0x20000000u ? mul(wb, bits(0x3F2E147Au)) : 0.0f;
            a->push[1] = mul(contact->distance, 0.0f);
            b->push[1] = mul(contact->distance, wb);
            return;
        } else if ((a->weight_byte | b->weight_byte) & 64u) {
            const float total = add(wa, wb);
            all_to(wall_a > wall_b, total, a, b, &wa, &wb);
        } else {
            const float total = add(wa, wb);
            const int shaped = !!((a->profile | b->profile) & 0x00800000u);
            if (any72 & 0x8000u) {
                if (!(both72 & 0x8000u))
                    all_to(!!b_down, total, a, b, &wa, &wb);
                else if (shaped) {
                    if (a->profile & b->profile & 0x00800000u)
                        profile_weights(a, b, contact->count, &wa, &wb);
                    else
                        all_to(!!(a->profile & 0x00800000u), total, a, b, &wa, &wb);
                }
            } else if (shaped) {
                profile_weights(a, b, contact->count, &wa, &wb);
            } else {
                state_weights(a, b, &wa, &wb);
            }
        }
        ax = az = wa;
        bx = bz = wb;
    }

    a->push[0] = mul(contact->distance, mul(ax, contact->direction[0]));
    a->push[2] = mul(contact->distance, mul(az, contact->direction[1]));
    b->push[0] = mul(contact->distance, mul(-bx, contact->direction[0]));
    b->push[2] = mul(contact->distance, mul(-bz, contact->direction[1]));
}

void vf3_body_push(vf3_push_fighter *a, vf3_push_fighter *b,
                   vf3_push_contact *contact, float wall_a, float wall_b)
{
    const int rounding = fegetround();
    fesetround(FE_TOWARDZERO);
    if (contact->count == 0 || ((a->flags72 | b->flags72) & 0x3000u) == 0x3000u)
        apart_direction(a, b, contact);
    else
        weigh_and_push(a, b, contact, wall_a, wall_b);
    fesetround(rounding);
}

static float word_at(const uint8_t *image, uint32_t address)
{
    float f;
    memcpy(&f, image + (address & 0x1FFFFFFFu) - 0x0C010000u, 4);
    return f;
}

static uint32_t u32_at(const uint8_t *image, uint32_t address)
{
    uint32_t u;
    memcpy(&u, image + (address & 0x1FFFFFFFu) - 0x0C010000u, 4);
    return u;
}

void vf3_body_shape(vf3_body *body, const uint8_t *image, unsigned kind,
                    uint32_t state, uint32_t flags76, uint32_t profile,
                    uint8_t profile_set)
{
    const int rounding = fegetround();
    body->ignored = body->grown = 0;
    if (profile & 0x00800000u) {
        const uint32_t mask = u32_at(image, 0x0C110994u + 4u * profile_set);
        body->grown = mask & 0xFEF7E7CFu;
        if (!(flags76 & 32u)) body->ignored = mask;
    }
    const uint32_t table = u32_at(image, 0x0C10D390u + 4u * kind);
    fesetround(FE_TOWARDZERO);
    for (unsigned i = 0; i < VF3_BODY_POINTS; ++i) {
        float radius = word_at(image, table + 4u * i);
        if (body->grown & (0x80000000u >> i)) radius = mul(radius, bits(0x3F999999u));
        if (i == 2u && (state & 0x00800000u)) radius = mul(radius, bits(0x3F999999u));
        body->radius[i] = radius;
    }
    fesetround(rounding);
}

static int apart_on(float a0, float a1, float ra, float b0, float b1, float rb)
{
    const float a_low = a0 > a1 ? sub(a1, ra) : sub(a0, ra);
    const float a_high = a0 > a1 ? add(a0, ra) : add(a1, ra);
    const float b_low = b0 > b1 ? sub(b1, rb) : sub(b0, rb);
    const float b_high = b0 > b1 ? add(b0, rb) : add(b1, rb);
    return b_low > a_high || a_low > b_high;
}

static float dot(float ax, float ay, float az, float bx, float by, float bz)
{
    return mac(az, bz, mac(ax, bx, mul(ay, by)));
}

void vf3_body_overlap(const vf3_body *a, const vf3_body *b,
                      vf3_push_contact *contact)
{
    const int rounding = fegetround();
    float distance = 0.0f;
    unsigned count = 0;

    fesetround(FE_TOWARDZERO);
    for (unsigned i = 0; i < VF3_BODY_POINTS; ++i) {
        const float *a0 = a->now[i], *a1 = a->before[i];
        const float ra = a->radius[i];
        for (unsigned j = 0; j < VF3_BODY_POINTS; ++j) {
            const float *b0 = b->now[j], *b1 = b->before[j];
            const float rb = b->radius[j];
            if (apart_on(a0[1], a1[1], ra, b0[1], b1[1], rb) ||
                apart_on(a0[0], a1[0], ra, b0[0], b1[0], rb) ||
                apart_on(a0[2], a1[2], ra, b0[2], b1[2], rb))
                continue;

            /* The gap between the two points goes from d1 (previous frame)
             * to d1 + u (this one); look for where it is shortest. */
            const float x1 = sub(a1[0], b1[0]), y1 = sub(a1[1], b1[1]);
            const float z1 = sub(a1[2], b1[2]);
            const float ux = sub(sub(a0[0], b0[0]), x1);
            const float uy = sub(sub(a0[1], b0[1]), y1);
            const float uz = sub(sub(a0[2], b0[2]), z1);
            const float uu = dot(ux, uy, uz, ux, uy, uz);
            if (uu == 0.0f) continue; /* neither point moved against the other */
            const float reach = add(ra, rb);
            const float along = dot(x1, y1, z1, ux, uy, uz);
            const float start = dot(x1, y1, z1, x1, y1, z1);
            const float outside = sub(start, mul(reach, reach));
            const float discriminant = sub(mul(along, along), mul(uu, outside));
            if (0.0f > discriminant) continue;
            if (outside > 0.0f && add(mac(2.0f, along, uu), outside) > 0.0f &&
                (!(0.0f > along) || !(uu > -along)))
                continue;

            const uint32_t bit = 0x80000000u >> i;
            if (!(bit & a->ignored) && !((b->ignored << j) & 0x80000000u)) {
                volatile float t = -along / uu;
                float squared = start;
                if (t > 0.0f)
                    squared = 1.0f > t ? mac(along, t, start) : add(along, start);
                float closest = 0.0f;
                if (!(bits(0x33D6BF94u) > squared)) {
                    volatile float root = sqrtf(squared);
                    closest = root;
                }
                /* The game keeps the longest of the pairs' closest distances. */
                if (!(distance > closest)) distance = closest;
            }
            ++count;
        }
    }
    fesetround(rounding);
    contact->distance = distance;
    contact->count = (int8_t)(uint8_t)count;
}
