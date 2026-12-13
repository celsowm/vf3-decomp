/* PVR2 register, VRAM and scanout state.
 *
 * The model owns the PVR2's memory (the VRAM and the register file) and the
 * guest's view of it.  The rasteriser is in pvr2.c and the texture sampler in
 * pvr2_texture.c.
 */
#include "render/pvr2_internal.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void vf3_pvr2_init(vf3_pvr2 *p)
{
    memset(p, 0, sizeof *p);
    p->fb = malloc((size_t)VF3_PVR2_PIXELS * sizeof *p->fb);
    p->color = malloc((size_t)VF3_PVR2_PIXELS * sizeof *p->color);
    p->depth = malloc((size_t)VF3_PVR2_PIXELS * sizeof *p->depth);
    p->vram = calloc(VF3_PVR2_VRAM_SIZE, 1);
    p->regs = calloc(VF3_PVR2_REG_SIZE / 4, sizeof *p->regs);
    if (p->regs) {
        /* SPG reset values from the Dreamcast PVR register model. The SDK
         * polls SPG_STATUS before it writes its own timing configuration. */
        p->regs[0xCCu / 4u] = 0x00150104u;
        p->regs[0xD8u / 4u] = 0x01060359u;
        p->regs[0xDCu / 4u] = 0x01500104u;
    }
    if (p->fb) memset(p->fb, 0, (size_t)VF3_PVR2_PIXELS * sizeof *p->fb);
    if (p->depth) memset(p->depth, 0, (size_t)VF3_PVR2_PIXELS * sizeof *p->depth);
    /* the defaults the hardware comes up with: a 640x480 frame buffer at the
     * top of the VRAM, 16 bit pixels. */
    p->fb_width = VF3_PVR2_WIDTH;
    p->fb_height = VF3_PVR2_HEIGHT;
    p->fb_stride = VF3_PVR2_WIDTH * 2;
    p->fb_base = 0x00600000u;
    p->pack_mode = 0;
    p->clip_x0 = 0;
    p->clip_y0 = 0;
    p->clip_x1 = VF3_PVR2_WIDTH - 1;
    p->clip_y1 = VF3_PVR2_HEIGHT - 1;
}

void vf3_pvr2_free(vf3_pvr2 *p)
{
    free(p->fb);
    free(p->color);
    free(p->depth);
    free(p->vram);
    free(p->regs);
    free(p->ta);
    p->fb = NULL;
    p->color = NULL;
    p->depth = NULL;
    p->vram = NULL;
    p->regs = NULL;
    p->ta = NULL;
    p->ta_cap = p->ta_words = 0;
}

/* The reference emulator's instrument writes the state as: u32 register
 * bytes, u32 VRAM bytes, the register file, the VRAM.  The register file is
 * the emulator's byte array, so its 32-bit registers are little-endian. */
int vf3_pvr2_load_state(vf3_pvr2 *p, const char *path)
{
    FILE *f = fopen(path, "rb");
    if (!f) return -1;
    uint32_t header[2] = {0, 0};
    if (fread(header, 1, sizeof header, f) != sizeof header) { fclose(f); return -1; }
    const uint32_t reg_bytes = header[0];
    const uint32_t vram_bytes = header[1];
    if (reg_bytes > VF3_PVR2_REG_SIZE || vram_bytes > VF3_PVR2_VRAM_SIZE) {
        fclose(f);
        return -1;
    }
    p->reg_bytes = reg_bytes;
    p->vram_bytes = vram_bytes;
    if (fread(p->regs, 1, reg_bytes, f) != reg_bytes) { fclose(f); return -1; }
    if (vram_bytes && fread(p->vram, 1, vram_bytes, f) != vram_bytes) { fclose(f); return -1; }
    fclose(f);
    vf3_pvr2_read_config(p);
    return 0;
}

int vf3_pvr2_save_state(const vf3_pvr2 *p, const char *path)
{
    if (!p->regs || !p->vram) return -1;
    FILE *f = fopen(path, "wb");
    if (!f) return -1;
    const uint32_t header[2] = {VF3_PVR2_REG_SIZE, VF3_PVR2_VRAM_SIZE};
    const int ok = fwrite(header, 1, sizeof header, f) == sizeof header &&
                   fwrite(p->regs, 1, header[0], f) == header[0] &&
                   fwrite(p->vram, 1, header[1], f) == header[1];
    const int closed = fclose(f);
    return ok && closed == 0 ? 0 : -1;
}

/* The register file is a byte array; its 32-bit registers are little-endian. */
uint32_t vf3_pvr2_reg32(const vf3_pvr2 *p, unsigned off)
{
    const uint8_t *b = (const uint8_t *)p->regs;
    if (off + 4 > p->reg_bytes) return 0;
    return (uint32_t)b[off] | ((uint32_t)b[off + 1] << 8) |
           ((uint32_t)b[off + 2] << 16) | ((uint32_t)b[off + 3] << 24);
}

void vf3_pvr2_read_config(vf3_pvr2 *p)
{
    p->pack_mode = vf3_pvr2_reg32(p, REG_FB_W_CTRL) & 7u;
    /* the line stride counts units of eight bytes */
    p->fb_stride = (vf3_pvr2_reg32(p, REG_FB_W_LINESTRIDE) & 0x1FFu) * 8u;
    p->fb_base = vf3_pvr2_reg32(p, REG_FB_W_SOF1);
    const uint32_t xclip = vf3_pvr2_reg32(p, REG_FB_X_CLIP);
    const uint32_t yclip = vf3_pvr2_reg32(p, REG_FB_Y_CLIP);
    p->clip_x0 = xclip & 0x7FFu;
    p->clip_x1 = (xclip >> 16) & 0x7FFu;
    p->clip_y0 = yclip & 0x7FFu;
    p->clip_y1 = (yclip >> 16) & 0x7FFu;
    if (p->clip_x1 >= VF3_PVR2_WIDTH) p->clip_x1 = VF3_PVR2_WIDTH - 1;
    if (p->clip_y1 >= VF3_PVR2_HEIGHT) p->clip_y1 = VF3_PVR2_HEIGHT - 1;
    p->fb_width = p->clip_x1 - p->clip_x0 + 1u;
    p->fb_height = p->clip_y1 - p->clip_y0 + 1u;
    p->alpha_ref = vf3_pvr2_reg32(p, REG_PT_ALPHA_REF) & 0xFFu;
    p->ta_ol_base = vf3_pvr2_reg32(p, REG_TA_OL_BASE);
    p->ta_isp_base = vf3_pvr2_reg32(p, REG_TA_ISP_BASE);
}

void vf3_pvr2_ta_push(vf3_pvr2 *p, uint32_t word)
{
    ++p->stats.words;
    ++p->stats.classes[(word >> 29) & 7u];
    if (p->ta_words == p->ta_cap) {
        p->ta_cap = p->ta_cap ? 2 * p->ta_cap : 4096;
        uint32_t *ta = realloc(p->ta, (size_t)p->ta_cap * sizeof *p->ta);
        if (!ta) { p->ta_cap = p->ta_words = 0; return; }
        p->ta = ta;
    }
    p->ta[p->ta_words++] = word;
}

void vf3_pvr2_frame_begin(vf3_pvr2 *p)
{
    p->stats.words = 0;
    memset(p->stats.classes, 0, sizeof p->stats.classes);
    p->stats.pixels = 0;
    p->stats.triangles = 0;
    p->stats.textured = 0;
    p->ta_words = 0;
}

/* The VRAM's 64-bit bus interleaves the two banks every 32 bits, so a
 * linear address does not land where it looks like it does.  This is the
 * *guest's* mapping of the VRAM window; the TA's textures are not interleaved
 * (see the pvr2.c header). */
uint32_t vf3_pvr2_vram_map(uint32_t offset)
{
    const uint32_t bank_bit = 0x400000u;
    const uint32_t mask = VF3_PVR2_VRAM_SIZE - 1u;
    const uint32_t static_bits = mask - (bank_bit * 2u - 1u) + 3u;
    const uint32_t offset_bits = (bank_bit - 1u) & ~3u;
    const uint32_t bank = (offset & bank_bit) / bank_bit;
    uint32_t rv = offset & static_bits;
    rv |= (offset & offset_bits) * 2u;
    rv |= bank * 4u;
    return rv & mask;
}

void vf3_pvr2_vram_write(vf3_pvr2 *p, uint32_t addr, uint32_t value)
{
    if (!p->vram) return;
    const uint32_t off = vf3_pvr2_vram_map(addr & (VF3_PVR2_VRAM_SIZE - 1u));
    p->vram[off] = (uint8_t)(value >> 24);
    p->vram[off + 1] = (uint8_t)(value >> 16);
    p->vram[off + 2] = (uint8_t)(value >> 8);
    p->vram[off + 3] = (uint8_t)value;
}

/* Which of the two windows of the VRAM a guest address belongs to.
 *
 * The Dreamcast shows its VRAM twice, and the two views do not hold the same
 * bytes at the same offsets:
 *
 *   region 0x04 (0x04000000 and its mirrors)  the 64 bit path: the banks one
 *                                             after the other, the view the
 *                                             Tile Accelerator samples.
 *   region 0x05 (0x05000000 and its mirrors)  the 32 bit path: the banks
 *                                             interleaved, so only half of
 *                                             every 64 bit word is reachable.
 *
 * The region is the address' bits 24-28; the mirror bits above them (the
 * window repeats every 0x20000000) do not change the path, so the game can
 * reach the same window through 0x04000000, 0x0A4000000 and 0xE4000000
 * alike.  The boot copies its textures through the mirror at 0x0A5000000 -
 * the 32 bit path - so a model that only knows the two base windows drops the
 * whole upload and the screen stays black.
 *
 * The 0x11000000 window (the P0 view of the Tile Accelerator's texture
 * memory) follows the system bus' "long mode" bits: SB_LMMODE0 picks the 32
 * bit path when it is set, the 64 bit path when it is clear.  The reference
 * emulator maps the windows the same way
 * (tools/emu/flycast/core/hw/sh4/sh4_mem.cpp, map_area1, and
 * core/hw/pvr/pvr_mem.cpp, pvr_map32).
 */
static int vram_path_is_32bit(const vf3_pvr2 *p, uint32_t dest)
{
    switch ((dest >> 24) & 0x1Fu) {
    case 0x05u:
    case 0x07u:
        return 1;                       /* the 32 bit path */
    case 0x11u:
        return p->lmmode0 != 0u;        /* the P0 window, lower half */
    case 0x13u:
        return p->lmmode1 != 0u;        /* the P0 window, upper half */
    default:
        return 0;                       /* the 64 bit path */
    }
}

/* A guest write into the VRAM.  The 64 bit view is the VRAM's own order; the
 * 32 bit view interleaves the banks (vf3_pvr2_vram_map).  Words are
 * little-endian. */
void vf3_pvr2_vram_store_n(vf3_pvr2 *p, uint32_t dest, uint32_t value, unsigned size)
{
    if (!p->vram) return;
    uint32_t off;
    if (vram_path_is_32bit(p, dest))
        off = vf3_pvr2_vram_map(dest & (VF3_PVR2_VRAM_SIZE - 1u));
    else
        off = dest & (VF3_PVR2_VRAM_SIZE - 1u) & ~3u;
    /* The SH-4's store path narrows the value to the access size before the
     * write reaches the bus, so a byte store writes one byte. */
    for (unsigned i = 0; i < size && i < 4u; ++i)
        p->vram[off + i] = (uint8_t)(value >> (8u * i));
    if (p->vram_bytes < VF3_PVR2_VRAM_SIZE) p->vram_bytes = VF3_PVR2_VRAM_SIZE;
}

void vf3_pvr2_vram_store(vf3_pvr2 *p, uint32_t dest, uint32_t value)
{
    vf3_pvr2_vram_store_n(p, dest, value, 4u);
}

/* A guest write into the register file (the palette and the fog table
 * included: they sit in the same 32 KiB). */
void vf3_pvr2_reg_store(vf3_pvr2 *p, uint32_t off, uint32_t value)
{
    uint8_t *b = (uint8_t *)p->regs;
    if (!b || off + 4u > VF3_PVR2_REG_SIZE) return;
    if (p->reg_bytes < VF3_PVR2_REG_SIZE) p->reg_bytes = VF3_PVR2_REG_SIZE;
    if (off == REG_TA_ITP_CURRENT) return;
    if (off == REG_TA_LIST_INIT) {
        if (value & 0x80000000u)
            p->regs[REG_TA_ITP_CURRENT / 4u] = vf3_pvr2_reg32(p, REG_TA_ISP_BASE);
        return;
    }
    b[off] = (uint8_t)value;
    b[off + 1] = (uint8_t)(value >> 8);
    b[off + 2] = (uint8_t)(value >> 16);
    b[off + 3] = (uint8_t)(value >> 24);
    if (off < 0x200u) vf3_pvr2_read_config(p);
}

/* The system bus' long mode bits: they pick the 32 bit or the 64 bit path of
 * the Tile Accelerator's texture memory window (0x11000000 and 0x13000000). */
void vf3_pvr2_set_lmmode(vf3_pvr2 *p, uint32_t mode0, uint32_t mode1)
{
    p->lmmode0 = mode0 & 1u;
    p->lmmode1 = mode1 & 1u;
}

unsigned vf3_pvr2_frame_end(vf3_pvr2 *p)
{
    /* The PVR2 has no frame-buffer clear: the frame buffer lives in VRAM and
     * keeps whatever was last written into it, so a frame the game does not
     * draw (the boot's idle frames, a screen that is still up) still shows the
     * last picture.  The game clears the screen itself, by drawing over it.
     * So the end of a frame only closes the frame's statistics. */
    p->stats.pixels = 0;
    return 0;
}

unsigned vf3_pvr2_render_to_vram(vf3_pvr2 *p, const vf3_ta_list *list)
{
    if (!p->vram || !p->fb || p->pack_mode != 1 || (p->fb_base & 0x1000000u))
        return vf3_pvr2_rasterise(p, list);

    unsigned stride = p->fb_stride;
    if (stride < VF3_PVR2_WIDTH * 2u) stride = VF3_PVR2_WIDTH * 2u;
    /* Blending and clipped-out regions retain the contents of this bank. */
    for (unsigned y = p->clip_y0; y <= p->clip_y1; ++y) {
        for (unsigned x = p->clip_x0; x <= p->clip_x1; ++x) {
            const uint32_t off = vf3_pvr2_vram_map((p->fb_base & ~1u) + y * stride + x * 2u);
            p->fb[y * VF3_PVR2_WIDTH + x] = (uint16_t)(p->vram[off] | (p->vram[off + 1] << 8));
        }
    }
    const unsigned pixels = vf3_pvr2_rasterise(p, list);
    for (unsigned y = p->clip_y0; y <= p->clip_y1; ++y) {
        for (unsigned x = p->clip_x0; x <= p->clip_x1; ++x) {
            const uint32_t off = vf3_pvr2_vram_map((p->fb_base & ~1u) + y * stride + x * 2u);
            const uint16_t pixel = p->fb[y * VF3_PVR2_WIDTH + x];
            p->vram[off] = (uint8_t)pixel;
            p->vram[off + 1] = (uint8_t)(pixel >> 8);
        }
    }
    return pixels;
}

const uint16_t *vf3_pvr2_framebuffer(const vf3_pvr2 *p)
{
    return p->fb;
}

static int interleaved_scanout(const vf3_pvr2 *p, unsigned width, unsigned modulus)
{
    /* An interleaved pair starts the odd field one RGB565 row later. */
    return (vf3_pvr2_reg32(p, REG_SPG_CONTROL) & 0x10u) && modulus == width / 2u + 1u &&
           vf3_pvr2_reg32(p, REG_FB_R_SOF2) == vf3_pvr2_reg32(p, REG_FB_R_SOF1) + width * 2u;
}

void vf3_pvr2_scanout_size(const vf3_pvr2 *p, unsigned *width, unsigned *height)
{
    *width = VF3_PVR2_WIDTH;
    *height = VF3_PVR2_HEIGHT;
    const uint32_t control = vf3_pvr2_reg32(p, REG_FB_R_CTRL);
    if (!(control & 1u) || ((control >> 2) & 3u) != 1u) return;

    const uint32_t size = vf3_pvr2_reg32(p, REG_FB_R_SIZE);
    const unsigned w = ((size & 0x3ffu) + 1u) * 2u;
    unsigned h = ((size >> 10) & 0x3ffu) + 1u;
    const unsigned modulus = (size >> 20) & 0x3ffu;
    if (interleaved_scanout(p, w, modulus)) {
        h *= 2u;
    } else if (!(vf3_pvr2_reg32(p, REG_SPG_CONTROL) & 0x10u) && !(control & 0x800000u) && h > 240u) {
        h = 240u;
    }
    if (w > VF3_PVR2_WIDTH || h > VF3_PVR2_HEIGHT) return;
    *width = w;
    *height = h;
}

/* One pixel as the host wants it: 0xAARRGGBB, out of the framebuffer's 5-6-5. */
static uint32_t expand_pixel(uint32_t v, uint32_t read_control)
{
    if ((read_control & 1u) && ((read_control >> 2) & 3u) == 1u) {
        const uint32_t concat = (read_control >> 4) & 7u;
        const uint32_t r = ((v >> 11) << 3) | concat;
        const uint32_t g = (((v >> 5) & 63u) << 2) | (concat & 3u);
        const uint32_t b = ((v & 31u) << 3) | concat;
        return 0xFF000000u | (r << 16) | (g << 8) | b;
    }
    const uint32_t r = ((v >> 11) & 0x1Fu) * 255u / 31u;
    const uint32_t g = ((v >> 5) & 0x3Fu) * 255u / 63u;
    const uint32_t b = (v & 0x1Fu) * 255u / 31u;
    return 0xFF000000u | (r << 16) | (g << 8) | b;
}

uint32_t vf3_pvr2_pixel(const vf3_pvr2 *p, unsigned x, unsigned y)
{
    if (!p->fb || x >= VF3_PVR2_WIDTH || y >= VF3_PVR2_HEIGHT) return 0xFF000000u;
    return expand_pixel(p->fb[y * VF3_PVR2_WIDTH + x], vf3_pvr2_reg32(p, REG_FB_R_CTRL));
}

void vf3_pvr2_frame_argb(const vf3_pvr2 *p, uint32_t out[VF3_PVR2_PIXELS])
{
    if (!p->fb) {
        for (unsigned i = 0; i < VF3_PVR2_PIXELS; ++i)
            out[i] = 0xFF000000u;
        return;
    }
    const uint32_t read_control = vf3_pvr2_reg32(p, REG_FB_R_CTRL);
    for (unsigned i = 0; i < VF3_PVR2_PIXELS; ++i)
        out[i] = expand_pixel(p->fb[i], read_control);
}

void vf3_pvr2_scanout_argb(const vf3_pvr2 *p, unsigned field,
                          uint32_t out[VF3_PVR2_PIXELS])
{
    const uint32_t control = vf3_pvr2_reg32(p, REG_FB_R_CTRL);
    if (!(control & 1u) || (vf3_pvr2_reg32(p, REG_VO_CONTROL) & 8u)) {
        const uint32_t border = vf3_pvr2_reg32(p, REG_BORDER_COL) & 0xffffffu;
        for (unsigned i = 0; i < VF3_PVR2_PIXELS; ++i)
            out[i] = 0xff000000u | (border == 0xffu ? 0u : border);
        return;
    }
    if (!p->vram || ((control >> 2) & 3u) != 1u) {
        vf3_pvr2_frame_argb(p, out);
        return;
    }
    unsigned w, h;
    vf3_pvr2_scanout_size(p, &w, &h);
    const uint32_t size = vf3_pvr2_reg32(p, REG_FB_R_SIZE);
    const unsigned modulus = (size >> 20) & 0x3ffu;
    const int interlace = (vf3_pvr2_reg32(p, REG_SPG_CONTROL) & 0x10u) != 0;
    const int interleaved = interleaved_scanout(p, w, modulus);
    const unsigned stride = interleaved ? w * 2u : ((size & 0x3ffu) + modulus) * 4u;
    uint32_t address = vf3_pvr2_reg32(p, interlace && !interleaved && (field & 1u) ?
                            REG_FB_R_SOF2 : REG_FB_R_SOF1) & ~1u;
    for (unsigned y = 0; y < h; ++y) {
        for (unsigned x = 0; x < w; ++x) {
            const uint32_t off = vf3_pvr2_vram_map(address + x * 2u);
            const uint16_t rgb = (uint16_t)(p->vram[off] | (p->vram[off + 1] << 8));
            out[y * VF3_PVR2_WIDTH + x] = expand_pixel(rgb, control);
        }
        address += stride;
    }
}
