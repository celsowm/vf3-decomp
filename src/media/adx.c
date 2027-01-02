#include "adx.h"

#include <math.h>

static unsigned be16(const uint8_t *p) { return (unsigned)p[0] << 8 | p[1]; }
static uint32_t be32(const uint8_t *p) { return (uint32_t)be16(p) << 16 | be16(p + 2); }

bool vf3_adx_open(vf3_adx *adx, const uint8_t *data, size_t size)
{
    if (size < 20 || be16(data) != 0x8000u || data[4] != 3u || data[6] != 4u) return false;
    *adx = (vf3_adx){ .header = (size_t)be16(data + 2) + 4u, .block = data[5],
                      .channels = data[7], .rate = be32(data + 8), .samples = be32(data + 12) };
    if (adx->block != 2u + VF3_ADX_SAMPLES / 2u || !adx->channels || adx->channels > VF3_ADX_CHANNELS ||
        !adx->rate || adx->header < 20u || size < adx->header)
        return false;
    /* The predictor is a high pass at the frequency the header names. */
    const double root = sqrt(2.0);
    const double a = root - cos(6.283185307179586 * be16(data + 16) / adx->rate), b = root - 1.0;
    const double c = (a - sqrt((a + b) * (a - b))) / b;
    adx->near_weight = (int32_t)(c * 8192.0);
    adx->far_weight = (int32_t)(c * c * -4096.0);
    return true;
}

bool vf3_adx_decode(vf3_adx *adx, const uint8_t *block, int16_t *out)
{
    if (block[0] & 0x80u) return false;
    for (unsigned channel = 0; channel < adx->channels; ++channel, block += adx->block) {
        const int32_t scale = (int32_t)(be16(block) & 0x1FFFu) + 1;
        int32_t last = adx->history[channel][0], before = adx->history[channel][1];
        for (unsigned i = 0; i < VF3_ADX_SAMPLES; ++i) {
            const uint8_t pair = block[2u + i / 2u];
            const int32_t nibble = (int32_t)((i & 1u ? pair & 15u : pair >> 4) ^ 8u) - 8;
            int32_t sample = nibble * scale
                + (int32_t)floor((adx->near_weight * (double)last + adx->far_weight * (double)before) / 4096.0);
            if (sample > 32767) sample = 32767;
            if (sample < -32768) sample = -32768;
            out[i * adx->channels + channel] = (int16_t)sample;
            before = last;
            last = sample;
        }
        adx->history[channel][0] = last;
        adx->history[channel][1] = before;
    }
    return true;
}
