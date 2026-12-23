/* Texture addressing, decoding and filtering for the PVR2 rasteriser. */
#include "render/pvr2_internal.h"
#include "render/pvr_filter.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sys/env_cache.h"

VF3_DEFINE_ENV_FLAG(pvr_debug, "VF3_PVR_DEBUG")
VF3_DEFINE_ENV_FLAG(pvr_debug2, "VF3_PVR_DEBUG2")

/* A vector-quantised texture keeps a codebook of 256 entries in front of it:
 * every entry holds the four texels of a two by two block, and the texture's
 * own data is one byte per block - the index into the codebook. */
#define VF3_VQ_CODEBOOK_SIZE 2048u
#define VF3_VQ_CODEBOOK_ENTRY 8u

void vf3_pvr2_read_texture(const vf3_pvr2 *p, const vf3_ta_prim *prim, texinfo *t)
{
    const uint32_t tsp = prim->param.tsp;
    const uint32_t tcw = prim->param.tcw;
    memset(t, 0, sizeof *t);
    const uint32_t tex_control = vf3_pvr2_reg32(p, 0xE4u);
    t->width = 8u << ((tsp >> 3) & 7u);
    t->height = 8u << (tsp & 7u);
    t->bcx = 3u + ((tsp >> 3) & 7u);
    t->bcy = 3u + (tsp & 7u);
    /* the address is in units of eight bytes */
    t->addr = ((tcw & 0x1FFFFFu) << 3) & (VF3_PVR2_VRAM_SIZE - 1u);
    t->format = (tcw >> 27) & 7u;
    /* bit 30 marks a vector-quantised texture: the codebook sits at the
     * texture's address and the quantised data follows it */
    t->vq = ((tcw >> 30) & 1u) != 0;
    t->mip = (int)((tcw >> 31) & 1u);
    t->filter = (tsp >> 13) & 3u;
    t->linear = t->vq ? 0 : (int)((tcw >> 26) & 1u);
    t->pal_base = 0;
    if (t->format == 5 || t->format == 6) {
        t->linear = 0;
        const uint32_t sel = (tcw >> 21) & 0x3Fu;
        t->pal_base = (t->format == 5) ? (sel << 4) : ((sel & 0x30u) << 4);
    }
    t->stride = 0;
    if (t->linear && ((tcw >> 25) & 1u))
        t->stride = (tex_control & 0x1Fu) * 32u;
    t->data_addr = t->vq ? (t->addr + VF3_VQ_CODEBOOK_SIZE) : t->addr;
    if (t->mip && !t->linear) {
        /* the chain is stored smallest level first; the largest level sits
         * after the others.  Offsets in texels (bytes for a quantised one):
         * 3 + 1 + 4 + ... + 4^(k-1), and 1 + 1 + 4 + ... for the codebook's
         * index bytes, k being the log2 of the width. */
        const uint32_t k = t->bcx;
        uint32_t off = 0;
        if (t->vq) {
            off = 1;
            for (uint32_t j = 1; j < k; ++j) off += 1u << (2u * (j - 1u));
            t->data_addr += off;
        } else {
            off = 3;
            for (uint32_t j = 0; j < k; ++j) off += 1u << (2u * j);
            t->mip_texels = off;
        }
    }
    switch (t->format) {
    case 0: t->bpp = 2; break;   /* ARGB1555 */
    case 1: t->bpp = 2; break;   /* RGB565 */
    case 2: t->bpp = 2; break;   /* ARGB4444 */
    case 4: t->bpp = 2; break;   /* the bump map */
    case 5: t->bpp = 1; break;   /* the 4 bit palette */
    case 6: t->bpp = 1; break;   /* the 8 bit palette */
    default: t->bpp = 2; break;  /* YUV and the reserved format */
    }
    t->textured = vf3_ta_texture(prim->param.pcw) != 0;
    if (pvr_debug() && t->textured)
        fprintf(stderr, "tex fmt %u vq %d mip %d lin %d %ux%u tcw %08x tsp %08x\n",
                t->format, t->vq, t->mip, t->linear, t->width, t->height, tcw, tsp, t->addr);
    if (pvr_debug2()) fprintf(stderr, "col %u face %.2f %.2f %.2f %.2f off %d\n", vf3_ta_coltype(prim->param.pcw), prim->param.face[0], prim->param.face[1], prim->param.face[2], prim->param.face[3], (prim->param.pcw >> 2) & 1);
    t->clamp_u = (tsp >> 16) & 1u;
    t->clamp_v = (tsp >> 15) & 1u;
    t->flip_u = (tsp >> 18) & 1u;
    t->flip_v = (tsp >> 17) & 1u;
    t->shad_instr = (tsp >> 6) & 3u;
    t->ignore_alpha = (tsp >> 19) & 1u;
}

/* The Dreamcast's textures are stored "twiddled": the texels of a texture do
 * not follow each other in the VRAM in the order the picture does.  The bits
 * of the two coordinates are interleaved, the smaller dimension's bits first,
 * so that a texture's rows are scattered through its block of memory.
 *
 * This is the arithmetic the hardware does (and the reference emulator
 * reproduces): the address of the texel (x, y) of a texture whose width and
 * height are 2^bcx and 2^bcy is the sum of two contributions, one from the
 * x bits and one from the y bits. */
static uint32_t twiddle_slow(uint32_t x, uint32_t y, uint32_t x_sz, uint32_t y_sz)
{
    uint32_t rv = 0;
    uint32_t sh = 0;
    x_sz >>= 1;
    y_sz >>= 1;
    while (x_sz != 0 || y_sz != 0) {
        if (y_sz != 0) {
            rv |= (y & 1u) << sh;
            y_sz >>= 1;
            y >>= 1;
            sh++;
        }
        if (x_sz != 0) {
            rv |= (x & 1u) << sh;
            x_sz >>= 1;
            x >>= 1;
            sh++;
        }
    }
    return rv;
}

/* The index of the texel (x, y) inside its texture. */
static uint32_t twiddle_index(uint32_t x, uint32_t y, uint32_t bcx, uint32_t bcy)
{
    return twiddle_slow(x, 0, 1024, 1u << bcy) +
           twiddle_slow(0, y, 1u << bcx, 1024);
}

/* The colour of one texel, from the sixteen bits the texture stores. */
uint32_t vf3_pvr2_decode_texel(uint32_t format, uint32_t v)
{
    switch (format) {
    case 0: {   /* ARGB1555 */
        const uint32_t r = (v >> 10) & 0x1Fu;
        const uint32_t g = (v >> 5) & 0x1Fu;
        const uint32_t b = v & 0x1Fu;
        const uint32_t a = (v >> 15) & 1u;
        return (a ? 0xFF000000u : 0u) | ((r << 3 | r >> 2) << 16) | ((g << 3 | g >> 2) << 8) |
               (b << 3 | b >> 2);
    }
    case 1: {   /* RGB565 */
        const uint32_t r = (v >> 11) & 0x1Fu;
        const uint32_t g = (v >> 5) & 0x3Fu;
        const uint32_t b = v & 0x1Fu;
        return 0xFF000000u | ((r << 3 | r >> 2) << 16) | ((g << 2 | g >> 4) << 8) |
               (b << 3 | b >> 2);
    }
    case 2: {   /* ARGB4444 */
        const uint32_t a = (v >> 12) & 0xFu;
        const uint32_t r = (v >> 8) & 0xFu;
        const uint32_t g = (v >> 4) & 0xFu;
        const uint32_t b = v & 0xFu;
        return ((a << 4 | a) << 24) | ((r << 4 | r) << 16) | ((g << 4 | g) << 8) | (b << 4 | b);
    }
    default:
        return 0xFFFFFFFFu;
    }
}

/* A flipped axis mirrors every other repeat of the texture. */
static int mirror_coord(int c, int size, int flip)
{
    if (!flip) return c;
    int m = c % (2 * size);
    if (m < 0) m += 2 * size;
    return m >= size ? 2 * size - 1 - m : m;
}

/* One texel, as 0xAARRGGBB.  The texels are twiddled in the VRAM (see
 * twiddle_index), and the texture's address is in units of eight bytes.
 *
 * A vector-quantised texture is different: the twiddle picks a two by two
 * block, one byte of the texture says which of the codebook's 256 entries
 * that block is, and the entry holds the block's four texels. */
static uint32_t sample_texel(const vf3_pvr2 *p, const texinfo *t, int x, int y)
{
    if (!p->vram || t->width == 0 || t->height == 0) return 0xFF000000u;
    if (t->clamp_u) {
        if (x < 0) x = 0;
        if (x >= (int)t->width) x = (int)t->width - 1;
    } else {
        x %= (int)t->width;
        if (x < 0) x += (int)t->width;
    }
    if (t->clamp_v) {
        if (y < 0) y = 0;
        if (y >= (int)t->height) y = (int)t->height - 1;
    } else {
        y %= (int)t->height;
        if (y < 0) y += (int)t->height;
    }

    if (t->vq) {
        /* the twiddle picks the block, the block's byte picks the entry */
        const uint32_t block = twiddle_index((uint32_t)(x & ~1), (uint32_t)(y & ~1),
                                             t->bcx, t->bcy) >> 2;
        const uint32_t index = t->data_addr + block;
        if (index >= VF3_PVR2_VRAM_SIZE) return 0xFF000000u;
        const uint32_t code = p->vram[index];
        const uint32_t entry = t->addr + code * VF3_VQ_CODEBOOK_ENTRY;
        const uint32_t slot = (uint32_t)((x & 1) * 2 + (y & 1));
        if (entry + slot * 2u + 2u > VF3_PVR2_VRAM_SIZE) return 0xFF000000u;
        const uint32_t v = ((uint32_t)p->vram[entry + slot * 2u + 1u] << 8) |
                           p->vram[entry + slot * 2u];
        return vf3_pvr2_decode_texel(t->format, v);
    }

    uint32_t index;
    if (t->linear)
        index = (uint32_t)y * (t->stride ? t->stride : t->width) + (uint32_t)x;
    else
        index = twiddle_index((uint32_t)x, (uint32_t)y, t->bcx, t->bcy);
    index += t->mip_texels;
    if (t->format == 5 || t->format == 6) {
        uint32_t pi;
        if (t->format == 5) {
            const uint32_t at = t->addr + (index >> 1);
            if (at >= VF3_PVR2_VRAM_SIZE) return 0xFF000000u;
            pi = (index & 1u) ? (p->vram[at] >> 4) : (p->vram[at] & 0xFu);
        } else {
            const uint32_t at = t->addr + index;
            if (at >= VF3_PVR2_VRAM_SIZE) return 0xFF000000u;
            pi = p->vram[at];
        }
        const uint32_t e = vf3_pvr2_reg32(p, 0x1000u + (t->pal_base + pi) * 4u);
        switch (vf3_pvr2_reg32(p, 0x108u) & 3u) {
        case 0: return vf3_pvr2_decode_texel(0, e & 0xFFFFu);
        case 1: return vf3_pvr2_decode_texel(1, e & 0xFFFFu);
        case 2: return vf3_pvr2_decode_texel(2, e & 0xFFFFu);
        default: return e;
        }
    }
    const uint32_t base = t->addr + index * t->bpp;
    if (base + t->bpp > VF3_PVR2_VRAM_SIZE) return 0xFF000000u;
    const uint32_t v = ((uint32_t)p->vram[base + 1] << 8) | p->vram[base];
    return vf3_pvr2_decode_texel(t->format, v);
}

/* A texel through the texture's addressing: flip, clamp or wrap. */
static uint32_t texel_at(const vf3_pvr2 *p, const texinfo *t, int x, int y)
{
    x = mirror_coord(x, (int)t->width, t->flip_u && !t->clamp_u);
    y = mirror_coord(y, (int)t->height, t->flip_v && !t->clamp_v);
    return sample_texel(p, t, x, y);
}

/* The texture at (u, v).  Point sampling takes the texel the coordinate
 * lands in; the bilinear filters weigh the four texels around it. */
/* Diagnostic only: VF3_PVR_TEXEL_BIAS="du,dv" shifts point-sampled
 * coordinates, in texels, to tell texel-boundary ties from other
 * differences (tools/frontend_video_replay.py --ties).  Unset means none. */
static const float *texel_bias(void)
{
    static float bias[2];
    static int loaded;
    if (!loaded) {
        const char *text = getenv("VF3_PVR_TEXEL_BIAS");
        if (text && sscanf(text, "%f,%f", &bias[0], &bias[1]) != 2) bias[0] = bias[1] = 0.0f;
        loaded = 1;
    }
    return bias;
}

void vf3_pvr2_sample_filtered(const vf3_pvr2 *p, const texinfo *t, float u, float v,
                              float rgba[4])
{
    const float fu = u * (float)t->width;
    const float fv = v * (float)t->height;
    static const unsigned shift[] = {16u, 8u, 0u, 24u};
    if (t->filter == 0) {
        const float *bias = texel_bias();
        const uint32_t texel = texel_at(p, t, (int)floorf(fu + bias[0]), (int)floorf(fv + bias[1]));
        for (unsigned channel = 0; channel < 4; ++channel)
            rgba[channel] = (float)((texel >> shift[channel]) & 0xFFu) / 255.0f;
        return;
    }
    const float bu = fu - 0.5f, bv = fv - 0.5f;
    const int x0 = (int)floorf(bu), y0 = (int)floorf(bv);
    const float ax = bu - (float)x0, ay = bv - (float)y0;
    const uint32_t c[4] = {
        texel_at(p, t, x0, y0), texel_at(p, t, x0 + 1, y0),
        texel_at(p, t, x0, y0 + 1), texel_at(p, t, x0 + 1, y0 + 1)
    };
    if (t->format != 5 && t->format != 6) {
        /* The GPU sampler rounds the corner weight itself to 1/256 and
         * returns a normalized 16-bit value after filtering. */
        unsigned weights[4];
        vf3_pvr_filter_weights((unsigned)(ax * 256.0f + 0.5f),
                               (unsigned)(ay * 256.0f + 0.5f), weights);
        for (unsigned channel = 0; channel < 4; ++channel) {
            uint32_t sum = 0;
            for (unsigned k = 0; k < 4; ++k)
                sum += weights[k] * ((c[k] >> shift[channel]) & 0xFFu);
            rgba[channel] = (float)vf3_pvr_filter_unorm16(sum) / 65535.0f;
        }
        return;
    }
    /* The palette shader interpolates between already decoded texels. */
    const float wgt[4] = {(1 - ax) * (1 - ay), ax * (1 - ay), (1 - ax) * ay, ax * ay};
    for (unsigned channel = 0; channel < 4; ++channel) {
        float acc = 0.0f;
        for (unsigned k = 0; k < 4; ++k)
            acc += wgt[k] * (float)((c[k] >> shift[channel]) & 0xFFu);
        rgba[channel] = acc / 255.0f;
    }
}
