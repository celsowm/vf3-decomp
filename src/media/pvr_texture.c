#include "pvr_texture.h"

#include <stdint.h>

enum { PVR_TWIDDLED = 1, PVR_VQ = 3, PVR_RECTANGLE = 9, PVR_TWIDDLED_RECTANGLE = 13 };

static uint32_t twiddled_index(uint32_t x, uint32_t y, uint32_t width, uint32_t height)
{
    const uint32_t side = width < height ? width : height;
    const uint32_t major = width > height ? x : y;
    uint32_t index = (major / side) * side * side;
    uint32_t bit = 0;
    while ((1u << bit) < side) {
        index |= ((y >> bit) & 1u) << (bit * 2u);
        index |= ((x >> bit) & 1u) << (bit * 2u + 1u);
        ++bit;
    }
    return index;
}

int vf3_pvr_texture_payload_size(const PolTextureDesc *desc, size_t *bytes_out)
{
    const uint8_t pixel_format = (uint8_t)(desc ? desc->raw_flags & 0xFFu : 0u);
    const uint8_t data_format = (uint8_t)(desc ? (desc->raw_flags >> 8) & 0xFFu : 0u);
    uint64_t pixels, bytes;
    if (!desc || !bytes_out || !desc->width || !desc->height ||
        pixel_format > 3u || (desc->width & (desc->width - 1u)) != 0 ||
        (desc->height & (desc->height - 1u)) != 0)
        return -1;
    if (pixel_format == 3u && (desc->width < 2 || data_format == PVR_VQ))
        return -1;
    pixels = (uint64_t)desc->width * desc->height;
    if (data_format == PVR_TWIDDLED || data_format == PVR_RECTANGLE ||
        data_format == PVR_TWIDDLED_RECTANGLE) {
        bytes = pixels * 2u;
    } else if (data_format == PVR_VQ && desc->width == desc->height) {
        /* VQ stores a 256-entry 2x2 codebook followed by one byte per block. */
        bytes = 2048u + pixels / 4u;
    } else {
        return -1;
    }
    if (bytes > SIZE_MAX)
        return -1;
    *bytes_out = (size_t)bytes;
    return 0;
}

static uint8_t expand4(uint32_t value)
{
    return (uint8_t)((value << 4) | value);
}

static uint8_t expand5(uint32_t value)
{
    return (uint8_t)((value << 3) | (value >> 2));
}

static uint8_t expand6(uint32_t value)
{
    return (uint8_t)((value << 2) | (value >> 4));
}

static uint32_t clamp_channel(int value)
{
    if (value < 0) return 0;
    if (value > 255) return 255;
    return (uint32_t)value;
}

static uint32_t decode_yuv(unsigned y, unsigned u, unsigned v)
{
    const int luma = (int)y, cb = (int)u - 128, cr = (int)v - 128;
    return 0xff000000u | (clamp_channel(luma + cr * 11 / 8) << 16) |
        (clamp_channel(luma - (cb * 11 + cr * 22) / 32) << 8) |
        clamp_channel(luma + cb * 110 / 64);
}

static uint32_t decode_pixel(uint8_t format, uint16_t value)
{
    uint32_t a, r, g, b;
    switch (format) {
    case 0: /* ARGB1555. */
        a = (value & 0x8000u) ? 255u : 0u;
        r = expand5((value >> 10) & 31u);
        g = expand5((value >> 5) & 31u);
        b = expand5(value & 31u);
        break;
    case 1: /* RGB565. */
        a = 255u;
        r = expand5((value >> 11) & 31u);
        g = expand6((value >> 5) & 63u);
        b = expand5(value & 31u);
        break;
    case 2: /* ARGB4444. */
        a = expand4((value >> 12) & 15u);
        r = expand4((value >> 8) & 15u);
        g = expand4((value >> 4) & 15u);
        b = expand4(value & 15u);
        break;
    default:
        return 0;
    }
    return (a << 24) | (r << 16) | (g << 8) | b;
}

int vf3_pvr_texture_decode(const void *vtex_data, size_t tex_size,
                           const PolTextureDesc *desc, uint32_t *argb_out,
                           size_t pixel_capacity)
{
    const uint8_t *tex_data = (const uint8_t *)vtex_data;
    uint64_t pixel_count, byte_end;
    const uint8_t pixel_format = (uint8_t)(desc ? desc->raw_flags & 0xFFu : 0u);
    const uint8_t data_format = (uint8_t)(desc ? (desc->raw_flags >> 8) & 0xFFu : 0u);
    uint32_t width, height;
    size_t payload_size;
    if (!tex_data || !desc || !argb_out || !desc->width || !desc->height)
        return -1;
    if (vf3_pvr_texture_payload_size(desc, &payload_size) != 0)
        return -1;
    width = desc->width;
    height = desc->height;
    pixel_count = (uint64_t)width * height;
    byte_end = (uint64_t)desc->data_offset + payload_size;
    if (pixel_count > SIZE_MAX || byte_end > tex_size)
        return -1;
    if ((size_t)pixel_count > pixel_capacity)
        return -2;

    for (uint32_t y = 0; y < height; ++y) {
        for (uint32_t x = 0; x < width; ++x) {
            if (pixel_format == 3u) {
                const uint32_t left = data_format == PVR_RECTANGLE ? y * width + x :
                    twiddled_index(x, y, width, height);
                /* Horizontal neighbors are one word apart in linear order
                 * and two words apart in Morton order. */
                const size_t delta = data_format == PVR_RECTANGLE ? 2u : 4u;
                const uint8_t *cb = tex_data + desc->data_offset + (size_t)left * 2u;
                const uint8_t *cr = cb + delta;
                const size_t dest = (size_t)y * width + x;
                argb_out[dest] = decode_yuv(cb[1], cb[0], cr[0]);
                argb_out[dest + 1] = decode_yuv(cr[1], cb[0], cr[0]);
                ++x;
                continue;
            }
            uint16_t value;
            if (data_format == PVR_VQ) {
                const uint32_t block_index =
                    twiddled_index(x & ~1u, y & ~1u, width, height) >> 2;
                const size_t index_offset = (size_t)desc->data_offset +
                    2048u + block_index;
                const uint32_t code = tex_data[index_offset];
                const uint32_t slot = (x & 1u) * 2u + (y & 1u);
                const size_t source = (size_t)desc->data_offset + code * 8u +
                                      slot * 2u;
                value = (uint16_t)tex_data[source] |
                        (uint16_t)((uint16_t)tex_data[source + 1u] << 8);
            } else {
                const uint32_t source_index = data_format == PVR_RECTANGLE
                    ? y * width + x : twiddled_index(x, y, width, height);
                const size_t source = (size_t)desc->data_offset +
                                      (size_t)source_index * 2u;
                value = (uint16_t)tex_data[source] |
                        (uint16_t)((uint16_t)tex_data[source + 1u] << 8);
            }
            argb_out[(size_t)y * width + x] = decode_pixel(pixel_format, value);
        }
    }
    return 0;
}
