/* pair_flags.h - the per-fighter half of the pair update, 0x8C0B08A4.
 *
 * Run once per fighter with its opponent.  It measures the two distances,
 * picks the angle towards the opponent and builds the two words of range and
 * facing bits the CPU AI reads (+0x50 and +0x13B8).  The special case at
 * 0x8C0B1134 (opponent state byte 59 == 20) is reported, not run. */
#ifndef VF3_NATIVE_PAIR_FLAGS_H
#define VF3_NATIVE_PAIR_FLAGS_H

#include <stdint.h>

typedef struct {
    /* read */
    uint32_t flags0, flags72, flags4c;
    uint32_t flags1a38;                 /* from the motion's script */
    uint16_t motion, frame;
    uint16_t facing;                    /* +0x1394 */
    uint16_t face;                      /* +0x1494 */
    uint16_t bearing1942;
    uint16_t end_startup;               /* +0x1A0C */
    uint16_t end_active;                /* +0x1A0E */
    int16_t timer1a40, timer1a76;
    uint16_t word100;
    uint8_t byte55, byte59, byte96, byte97, byte23a5;
    float body[3];                      /* +0x430 */
    float root_x, root_z;               /* +0x1F0, +0x1F8 */
    float range_near, range_mid, range_far; /* +0x14E4, +0x14E8, +0x14EC */

    /* written */
    float distance3d, distance;         /* +0x1944, +0x5C */
    uint16_t bearing;                   /* +0x6A, sometimes kept */
    uint32_t flags80;                   /* +0x50 */
    uint32_t value13b8;
    uint32_t flags1a7c;                 /* read and written */
    uint32_t value1a78;                 /* read; the opponent's may be cleared */
} vf3_pair_fighter;

typedef struct {
    uint32_t global_b864;               /* the word at 0x0C29B864 */
    uint8_t stage_byte52;               /* byte 52 behind 0x0C29BBA0 */
    const uint8_t *image;               /* 1ST_READ.BIN, loaded at 0x0C010000 */
    uint32_t image_bytes;
} vf3_pair_env;

/* Returns 1 when the retail code would also run 0x8C0B1134. */
int vf3_pair_flags(vf3_pair_fighter *self, vf3_pair_fighter *foe,
                   const vf3_pair_env *env);

#endif
