#ifndef VF3_NATIVE_BODY_PUSH_H
#define VF3_NATIVE_BODY_PUSH_H

/* SH-4 0x8C07413E: how far the two bodies push each other apart this frame.
 * 0x8C0747D8 adds the push to each fighter's position on the next one. */

#include <stdint.h>

typedef struct {
    uint32_t state;          /* actor +0 */
    uint32_t flags56;        /* +56 */
    uint32_t flags72;        /* +72 */
    uint32_t flags76;        /* +76 */
    uint32_t profile;        /* +0x1A04 */
    uint8_t weight_byte;     /* +0x2277 */
    float body_x, body_z;    /* +0x430, +0x438 */
    float push[3];           /* +0x13A8, in and out */
} vf3_push_fighter;

typedef struct {
    int8_t count;            /* body volumes that overlap */
    float distance;          /* the closest of them */
    float direction[2];      /* x, z; refreshed while the bodies do not touch */
} vf3_push_contact;

#define VF3_BODY_POINTS 28

/* One fighter's body for the overlap scan: 28 points, each with the place it
 * was on the previous frame (actor +0x138C and +0x1390) and a radius. */
typedef struct {
    float now[VF3_BODY_POINTS][3];
    float before[VF3_BODY_POINTS][3];
    float radius[VF3_BODY_POINTS];
    uint32_t ignored;  /* bit 31 - i: point i does not count for the distance */
    uint32_t grown;    /* bit 31 - i: point i has a 1.2 times radius */
} vf3_body;

/* SH-4 0x8C073AAC, the setup: which points count and how big they are.
 * image is 1ST_READ.BIN as loaded at 0x8C010000. */
void vf3_body_shape(vf3_body *body, const uint8_t *image, unsigned kind,
                    uint32_t state, uint32_t flags76, uint32_t profile,
                    uint8_t profile_set);

/* SH-4 0x8C073AAC, the scan: fills contact->count and ->distance. */
void vf3_body_overlap(const vf3_body *a, const vf3_body *b,
                      vf3_push_contact *contact);

/* wall_a and wall_b are the room each fighter has behind (0x8C06E8A2); they
 * decide who yields when the profile byte does not. */
void vf3_body_push(vf3_push_fighter *a, vf3_push_fighter *b,
                   vf3_push_contact *contact, float wall_a, float wall_b);

#endif
