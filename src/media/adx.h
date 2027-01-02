/* CRI ADX sound, as the game's movies carry it: four bits a sample, in blocks
 * of 32 samples for each channel in turn. */
#ifndef VF3_ADX_H
#define VF3_ADX_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { VF3_ADX_SAMPLES = 32, VF3_ADX_CHANNELS = 2 };

typedef struct {
    size_t header;         /* bytes before the first block */
    unsigned block;        /* bytes of one channel's */
    unsigned channels, rate;
    uint32_t samples;      /* of each channel in the whole stream */
    int32_t near_weight, far_weight; /* of the last two samples, in 1/4096 */
    int32_t history[VF3_ADX_CHANNELS][2];
} vf3_adx;

/* False when `data` is not the start of such a stream, or too short. */
bool vf3_adx_open(vf3_adx *adx, const uint8_t *data, size_t size);
/* One block of every channel, `block * channels` bytes, to interleaved
 * samples.  False at the block that marks the end. */
bool vf3_adx_decode(vf3_adx *adx, const uint8_t *block, int16_t *out);

#endif
