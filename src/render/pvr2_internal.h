/* Shared device addressing and texture state inside the PVR2 model. */
#ifndef VF3_RENDER_PVR2_INTERNAL_H
#define VF3_RENDER_PVR2_INTERNAL_H

#include "render/pvr2.h"

#define REG_PARAM_BASE      0x20u
#define REG_REGION_BASE     0x2Cu
#define REG_BORDER_COL      0x40u
#define REG_FB_R_CTRL       0x44u
#define REG_FB_W_CTRL       0x48u
#define REG_FB_W_LINESTRIDE 0x4Cu
#define REG_FB_R_SOF1       0x50u
#define REG_FB_R_SOF2       0x54u
#define REG_FB_R_SIZE       0x5Cu
#define REG_FB_W_SOF1       0x60u
#define REG_FB_X_CLIP       0x68u
#define REG_FB_Y_CLIP       0x6Cu
#define REG_FPU_SHAD_SCALE  0x74u
#define REG_FPU_PARAM_CFG   0x7Cu
#define REG_ISP_BACKGND_D   0x88u
#define REG_ISP_BACKGND_T   0x8Cu
#define REG_ISP_FEED_CFG    0x98u
#define REG_SPG_CONTROL     0xD0u
#define REG_VO_CONTROL      0xE8u
#define REG_PT_ALPHA_REF    0x11Cu
#define REG_TA_OL_BASE      0x124u
#define REG_TA_ISP_BASE     0x128u
#define REG_TA_ITP_CURRENT  0x138u
#define REG_TA_LIST_INIT    0x144u

/* The texture's size, address and format, from the TSP and the texture
 * control word. */
typedef struct {
    uint32_t addr;
    uint32_t width, height;
    uint32_t bcx, bcy;
    uint32_t format;
    uint32_t bpp;
    int textured;
    int clamp_u, clamp_v, flip_u, flip_v;
    uint32_t shad_instr;
    int ignore_alpha;
    int vq;
    uint32_t data_addr;
    int mip;
    uint32_t filter;
    uint32_t mip_texels;
    int linear;
    uint32_t stride;
    uint32_t pal_base;
} texinfo;

uint32_t vf3_pvr2_reg32(const vf3_pvr2 *p, unsigned off);
uint32_t vf3_pvr2_vram_map(uint32_t offset);
uint32_t vf3_pvr2_decode_texel(uint32_t format, uint32_t v);
void vf3_pvr2_read_texture(const vf3_pvr2 *p, const vf3_ta_prim *prim, texinfo *t);
void vf3_pvr2_sample_filtered(const vf3_pvr2 *p, const texinfo *t, float u, float v,
                              float rgba[4]);

#endif
