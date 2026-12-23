/* render/pvr2.c - the PVR2 model.
 *
 * The model owns the PVR2's memory (the VRAM and the register file) and
 * rasterises the Tile Accelerator's command stream into a framebuffer.
 *
 * What the hardware does, and what this file does:
 *
 *   - The TA's vertices are already in screen space: x and y are pixels and z
 *     is 1/w, so the *nearest* surface is the one with the largest z.
 *   - A polygon is a triangle strip; the strip ends on the vertex whose own
 *     control word carries the EndOfStrip bit.
 *   - The texture coordinates are interpolated with perspective: the value at
 *     a pixel is (sum of l_i * u_i * z_i) / (sum of l_i * z_i).
 *   - The colour is the vertex's own colour (or the face colour scaled by the
 *     vertex's intensity), modulated by the texture, and then blended with the
 *     framebuffer the way the TSP's two instruction fields say.
 *   - The clip rectangle comes from the PVR2's registers.
 *
 * The texture is read the way the hardware's texture control word says: the
 * address is in units of eight bytes and the texels follow each other in the
 * VRAM's linear order.  (The bank interleaving applies to the *guest's* view
 * of the VRAM window, not to the TA's view of a texture.)
 *
 * Known omissions include mipmap level selection, YUV textures, translucent
 * modifier volumes and the user clip rectangle.
 */
#include "render/pvr2.h"
#include "render/pvr2_internal.h"
#include "render/pvr_filter.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "sys/env_cache.h"

VF3_DEFINE_ENV_FLAG(pvr_debug3, "VF3_PVR_DEBUG3")

/* ---------------------------------------------------------------- the rasteriser */

/* A vertex as the rasteriser works with it: the position, the texture
 * coordinates and the two colours, all as floats in 0..1. */
typedef struct {
    float x, y;          /* the screen position */
    float z;             /* 1/w: the depth */
    float u, v;          /* the texture coordinates */
    float r, g, b, a;    /* the base colour */
    float orr, og, ob, oa; /* the offset colour */
} rvertex;

/* The float-to-u8 conversion the hardware does: the value is clamped to the
 * 0..1 range and scaled by 255, with the fraction dropped. */
static uint8_t float_to_u8(float v)
{
    if (!(v == v)) return 255;         /* a NaN reads as white */
    if (v < 0.0f) v = 0.0f;
    if (v > 1.0f) v = 1.0f;
    return (uint8_t)(v * 255.0f);
}

static uint32_t pack_argb(float r, float g, float b, float a)
{
    const float bias = 0.5f / 255.0f;
    return ((uint32_t)float_to_u8(a + bias) << 24) |
           ((uint32_t)float_to_u8(r + bias) << 16) |
           ((uint32_t)float_to_u8(g + bias) << 8) | float_to_u8(b + bias);
}

static uint16_t pack565(uint32_t argb, int truncate)
{
    const uint32_t r8 = (argb >> 16) & 255u;
    const uint32_t g8 = (argb >> 8) & 255u;
    const uint32_t b8 = argb & 255u;
    const uint32_t r5 = truncate ? r8 >> 3 : (r8 * 31u + 127u) / 255u;
    const uint32_t g6 = truncate ? g8 >> 2 : (g8 * 63u + 127u) / 255u;
    const uint32_t b5 = truncate ? b8 >> 3 : (b8 * 31u + 127u) / 255u;
    return (uint16_t)(r5 << 11 | g6 << 5 | b5);
}


typedef enum {
    MODIFIER_NONE,
    MODIFIER_TOGGLE,
    MODIFIER_SET,
    MODIFIER_INCLUDE,
    MODIFIER_EXCLUDE
} modifier_operation;

enum {
    SHADOW_AREA = 1,     /* sum of completed groups */
    SHADOW_VOLUME = 2,   /* current group */
    SHADOW_RECEIVER = 4  /* visible opaque fragment accepts shadows */
};

/* The primitive's own settings, taken out of the parameter block once. */
typedef struct {
    uint32_t fog_ctrl;   /* 0: table, 1: per vertex, 2: none, 3: table (alpha only) */
    int textured;
    int gouraud;
    int offset;
    unsigned depth_mode;
    int z_write_dis;
    unsigned cull_mode;
    unsigned shad_instr;
    unsigned src_instr, dst_instr;
    int use_alpha;
    int colour_clamp;
    int ignore_alpha;
    unsigned list_type;
    uint32_t alpha_ref;
    uint8_t *shadow;
    modifier_operation modifier_op;
    int shadow_receiver;
} primstate;

static void read_prim(const vf3_ta_prim *prim, const vf3_pvr2 *p, primstate *s)
{
    const uint32_t pcw = prim->param.pcw;
    const uint32_t isp = prim->param.isp_tsp;
    const uint32_t tsp = prim->param.tsp;
    memset(s, 0, sizeof *s);
    s->textured = vf3_ta_texture(pcw) != 0;
    s->gouraud = ((pcw >> 1) & 1u) != 0;
    s->offset = ((pcw >> 2) & 1u) != 0;
    s->depth_mode = (isp >> 29) & 7u;
    s->z_write_dis = ((isp >> 26) & 1u) != 0;
    s->cull_mode = (isp >> 27) & 3u;
    s->shad_instr = (tsp >> 6) & 3u;
    s->fog_ctrl = (tsp >> 22) & 3u;
    s->src_instr = (tsp >> 29) & 7u;
    s->dst_instr = (tsp >> 26) & 7u;
    s->use_alpha = ((tsp >> 20) & 1u) != 0;
    s->colour_clamp = ((tsp >> 21) & 1u) != 0;
    s->ignore_alpha = ((tsp >> 19) & 1u) != 0;
    s->list_type = prim->list_type;
    s->alpha_ref = p->alpha_ref;
    s->shadow_receiver = (pcw & 0x80u) != 0;
}

/* The colour of a vertex: the packed colour, the float colour, or the face
 * colour scaled by the intensity.  The intensity does not touch the alpha. */
static void vertex_colour(const vf3_ta_prim *prim, const vf3_ta_vertex *v,
                           float *r, float *g, float *b, float *a)
{
    const unsigned col = vf3_ta_coltype(prim->param.pcw);
    if (col < 2 || prim->is_sprite) {
        const uint32_t c = v->colour;
        *r = (float)((c >> 16) & 0xFFu) / 255.0f;
        *g = (float)((c >> 8) & 0xFFu) / 255.0f;
        *b = (float)(c & 0xFFu) / 255.0f;
        *a = (float)((c >> 24) & 0xFFu) / 255.0f;
        return;
    }
    /* the intensity colour: the face colour scaled by the intensity */
    const float *face = prim->param.face;
    const uint32_t sat = vf3_ta_colour_u8(v->intensity);
    *r = (vf3_ta_colour_u8(face[1]) * sat / 256u) / 255.0f;
    *g = (vf3_ta_colour_u8(face[2]) * sat / 256u) / 255.0f;
    *b = (vf3_ta_colour_u8(face[3]) * sat / 256u) / 255.0f;
    *a = vf3_ta_colour_u8(face[0]) / 255.0f;
}

/* The offset colour of a vertex: the same, with the offset face colour. */
static void vertex_offset_colour(const vf3_ta_prim *prim, const vf3_ta_vertex *v,
                                  float *r, float *g, float *b, float *a)
{
    const unsigned col = vf3_ta_coltype(prim->param.pcw);
    if (col < 2 || prim->is_sprite) {
        const uint32_t c = v->offset_colour;
        *r = (float)((c >> 16) & 0xFFu) / 255.0f;
        *g = (float)((c >> 8) & 0xFFu) / 255.0f;
        *b = (float)(c & 0xFFu) / 255.0f;
        *a = (float)((c >> 24) & 0xFFu) / 255.0f;
        return;
    }
    const float *face = prim->param.face;
    const uint32_t sat = vf3_ta_colour_u8(v->offset_intensity);
    *r = (vf3_ta_colour_u8(face[5]) * sat / 256u) / 255.0f;
    *g = (vf3_ta_colour_u8(face[6]) * sat / 256u) / 255.0f;
    *b = (vf3_ta_colour_u8(face[7]) * sat / 256u) / 255.0f;
    *a = vf3_ta_colour_u8(face[4]) / 255.0f;
}

/* Flycast writes logarithmic reciprocal depth to a D24S8 attachment.
 * Coplanar surfaces can therefore compare equal at different input depths. */
static uint32_t framebuffer_depth(float z)
{
    const double depth = log2(1.0 + (double)z * 100000.0) / 34.0;
    const uint32_t max_depth = 0xffffffu;
    return (uint32_t)(fmin(depth, 1.0) * max_depth + 0.5);
}

static int depth_passes(unsigned mode, uint32_t frag, uint32_t stored)
{
    switch (mode) {
    case 0: return 0;                    /* never */
    case 1: return frag < stored;        /* less */
    case 2: return frag == stored;       /* equal */
    case 3: return frag <= stored;       /* less or equal */
    case 4: return frag > stored;        /* greater */
    case 5: return frag != stored;       /* not equal */
    case 6: return frag >= stored;       /* greater or equal */
    default: return 1;                   /* always */
    }
}

/* Blend against the 8-bit render target before the final RGB565 conversion. */
static void blend(uint32_t *dst, float sr, float sg, float sb, float sa,
                  unsigned src_instr, unsigned dst_instr)
{
    const uint32_t d = *dst;
    const float dr = (float)((d >> 16) & 255u) / 255.0f;
    const float dg = (float)((d >> 8) & 255u) / 255.0f;
    const float db = (float)(d & 255u) / 255.0f;
    const float da = (float)(d >> 24) / 255.0f;

    float sf[4], df[4];
    switch (src_instr) {
    case 0: sf[0] = sf[1] = sf[2] = sf[3] = 0.0f; break;
    case 1: sf[0] = sf[1] = sf[2] = sf[3] = 1.0f; break;
    case 2: sf[0] = dr; sf[1] = dg; sf[2] = db; sf[3] = da; break;
    case 3: sf[0] = 1.0f - dr; sf[1] = 1.0f - dg; sf[2] = 1.0f - db; sf[3] = 1.0f - da; break;
    case 4: sf[0] = sf[1] = sf[2] = sa; sf[3] = sa; break;
    case 5: sf[0] = sf[1] = sf[2] = 1.0f - sa; sf[3] = 1.0f - sa; break;
    case 6: sf[0] = sf[1] = sf[2] = da; sf[3] = da; break;
    default: sf[0] = sf[1] = sf[2] = 1.0f - da; sf[3] = 1.0f - da; break;
    }
    switch (dst_instr) {
    case 0: df[0] = df[1] = df[2] = df[3] = 0.0f; break;
    case 1: df[0] = df[1] = df[2] = df[3] = 1.0f; break;
    case 2: df[0] = sr; df[1] = sg; df[2] = sb; df[3] = sa; break;
    case 3: df[0] = 1.0f - sr; df[1] = 1.0f - sg; df[2] = 1.0f - sb; df[3] = 1.0f - sa; break;
    case 4: df[0] = df[1] = df[2] = sa; df[3] = sa; break;
    case 5: df[0] = df[1] = df[2] = 1.0f - sa; df[3] = 1.0f - sa; break;
    case 6: df[0] = df[1] = df[2] = da; df[3] = da; break;
    default: df[0] = df[1] = df[2] = 1.0f - da; df[3] = 1.0f - da; break;
    }
    const float r = sr * sf[0] + dr * df[0];
    const float g = sg * sf[1] + dg * df[1];
    const float b = sb * sf[2] + db * df[2];
    const float a = sa * sf[3] + da * df[3];
    *dst = pack_argb(r, g, b, a);
}

static float dither_color(float color, float offset)
{
    return fminf(255.0f, fmaxf(0.0f, floorf(color * 255.0f + offset))) / 255.0f;
}

/* Table fog uses reciprocal depth. FOG_DENSITY holds an unsigned mantissa
 * over 128 and a signed eight-bit exponent. Each entry holds both endpoint
 * coefficients for interpolation across its interval. */
static float fog_coefficient(const vf3_pvr2 *p, float z)
{
    const uint32_t dens = vf3_pvr2_reg32(p, 0xB8u);
    const int exponent = (int8_t)(dens & 0xFFu);
    const float density = ldexpf((float)((dens >> 8) & 0xFFu) / 128.0f, exponent);
    float zz = z * density;
    if (zz < 1.0f) zz = 1.0f;
    if (zz > 255.99998f) zz = 255.99998f;
    const int ex = (int)floorf(log2f(zz));
    const float m = zz * 16.0f / ldexpf(1.0f, ex) - 16.0f;
    int idx = (int)m + ex * 16;
    if (idx > 127) idx = 127;
    const unsigned frac = (unsigned)((m - floorf(m)) * 256.0f + 0.5f);
    const uint32_t entry = vf3_pvr2_reg32(p, 0x200u + (uint32_t)idx * 4u);
    const uint32_t hi = (entry >> 8) & 0xFFu;
    const uint32_t lo = entry & 0xFFu;
    return (float)vf3_pvr_filter_unorm16(hi * (256u - frac) + lo * frac) / 65535.0f;
}

/* Include the reference's clip-space conversion and viewport transform
 * before rounding a vertex to an even subpixel at a half-step. */
static float snap_subpixel(float position, float extent)
{
    const float ndc = position * (2.0f / extent) - 1.0f;
    const float screen = (ndc + 1.0f) * (extent * 0.5f);
    return nearbyintf(screen * 256.0f) / 256.0f;
}

/* Give shared edges to exactly one triangle in screen coordinates (Y down). */
static int top_left_edge(double dx, double dy, double winding)
{
    return dy * winding < 0.0f || (dy == 0.0f && dx * winding > 0.0f);
}

/* Draw one triangle. */
static void draw_triangle(vf3_pvr2 *p, const rvertex *a, const rvertex *b,
                          const rvertex *c, const texinfo *t, const primstate *s)
{
    float minx = a->x, maxx = a->x, miny = a->y, maxy = a->y;
    const rvertex *vs[3] = {a, b, c};
    for (int i = 1; i < 3; ++i) {
        if (vs[i]->x < minx) minx = vs[i]->x;
        if (vs[i]->x > maxx) maxx = vs[i]->x;
        if (vs[i]->y < miny) miny = vs[i]->y;
        if (vs[i]->y > maxy) maxy = vs[i]->y;
    }
    int x0 = (int)minx, x1 = (int)maxx + 1, y0 = (int)miny, y1 = (int)maxy + 1;
    if (x0 < (int)p->clip_x0) x0 = (int)p->clip_x0;
    if (y0 < (int)p->clip_y0) y0 = (int)p->clip_y0;
    if (x1 > (int)p->clip_x1 + 1) x1 = (int)p->clip_x1 + 1;
    if (y1 > (int)p->clip_y1 + 1) y1 = (int)p->clip_y1 + 1;
    if (x0 >= x1 || y0 >= y1) return;

    const float area = (b->x - a->x) * (c->y - a->y) - (b->y - a->y) * (c->x - a->x);
    if (area == 0.0f) return;
    if ((s->cull_mode == 2u && area < 0.0f) ||
        (s->cull_mode == 3u && area > 0.0f)) return;
    /* Subpixel edges and interpolation use the same grid as the samples
     * recovered from the OpenGL captures. */
    const double ax = snap_subpixel(a->x, VF3_PVR2_WIDTH);
    const double ay = snap_subpixel(a->y, VF3_PVR2_HEIGHT);
    const double bx = snap_subpixel(b->x, VF3_PVR2_WIDTH);
    const double by = snap_subpixel(b->y, VF3_PVR2_HEIGHT);
    const double cx = snap_subpixel(c->x, VF3_PVR2_WIDTH);
    const double cy = snap_subpixel(c->y, VF3_PVR2_HEIGHT);
    const double abx = bx - ax, aby = by - ay;
    const double bcx = cx - bx, bcy = cy - by;
    const double cax = ax - cx, cay = ay - cy;
    const double subpixel_area = aby * cax - abx * cay;
    if (subpixel_area == 0.0f) return;
    const double inv = 1.0 / subpixel_area;
    const int ab_top_left = top_left_edge(abx, aby, inv);
    const int bc_top_left = top_left_edge(bcx, bcy, inv);
    const int ca_top_left = top_left_edge(cax, cay, inv);

    /* The RGB565 framebuffer dither uses a 4x4 matrix. Its RGB offsets
     * cover one quantization step, as in Flycast's framebuffer shader. */
    const int dither = (vf3_pvr2_reg32(p, REG_FB_W_CTRL) & 15u) == 9u;
    static const uint8_t dither_table[4][4] = {
        {5, 13, 7, 15}, {9, 1, 11, 3}, {6, 14, 4, 12}, {10, 2, 8, 0}
    };

    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const float px = (float)x + 0.5f, py = (float)y + 0.5f;
            const double l2 = (abx * (py - ay) - aby * (px - ax)) * inv;
            const double l0 = (bcx * (py - by) - bcy * (px - bx)) * inv;
            const double edge_ca = (cax * (py - cy) - cay * (px - cx)) * inv;
            if (l2 < 0.0f || (l2 == 0.0f && !ab_top_left) ||
                l0 < 0.0f || (l0 == 0.0f && !bc_top_left) ||
                edge_ca < 0.0f || (edge_ca == 0.0f && !ca_top_left)) continue;
            const double l1 = 1.0 - l0 - l2;
            const float z = l0 * a->z + l1 * b->z + l2 * c->z;
            if (!(z > 0.0f)) continue;
            const uint32_t index = (uint32_t)y * VF3_PVR2_WIDTH + (uint32_t)x;
            const uint32_t frag_depth = framebuffer_depth(z);
            if (!depth_passes(s->depth_mode, frag_depth, p->depth[index])) continue;

            if (s->modifier_op != MODIFIER_NONE) {
                uint8_t *mask = &s->shadow[index];
                switch (s->modifier_op) {
                case MODIFIER_NONE: break;
                case MODIFIER_TOGGLE: *mask ^= SHADOW_VOLUME; break;
                case MODIFIER_SET: *mask |= SHADOW_VOLUME; break;
                case MODIFIER_INCLUDE:
                    if (*mask & SHADOW_VOLUME) *mask |= SHADOW_AREA;
                    *mask &= ~SHADOW_VOLUME;
                    break;
                case MODIFIER_EXCLUDE:
                    if (*mask & SHADOW_VOLUME) *mask &= ~(SHADOW_VOLUME | SHADOW_AREA);
                    break;
                }
                continue;
            }

            /* The vertex shader multiplies Gouraud colours by reciprocal depth.
             * Interpolate those float products, then divide once per channel. */
            float cr, cg, cb, ca;
            if (s->gouraud) {
                cr = (l0 * (a->r * a->z) + l1 * (b->r * b->z) + l2 * (c->r * c->z)) / z;
                cg = (l0 * (a->g * a->z) + l1 * (b->g * b->z) + l2 * (c->g * c->z)) / z;
                cb = (l0 * (a->b * a->z) + l1 * (b->b * b->z) + l2 * (c->b * c->z)) / z;
                ca = (l0 * (a->a * a->z) + l1 * (b->a * b->z) + l2 * (c->a * c->z)) / z;
            } else {
                /* The last vertex of the strip triangle supplies flat colour. */
                cr = c->r; cg = c->g; cb = c->b; ca = c->a;
            }
            if (!s->use_alpha) ca = 1.0f;
            float orr = 0.0f, og = 0.0f, ob = 0.0f;
            if (s->offset) {
                if (s->gouraud) {
                    orr = (l0 * (a->orr * a->z) + l1 * (b->orr * b->z) + l2 * (c->orr * c->z)) / z;
                    og = (l0 * (a->og * a->z) + l1 * (b->og * b->z) + l2 * (c->og * c->z)) / z;
                    ob = (l0 * (a->ob * a->z) + l1 * (b->ob * b->z) + l2 * (c->ob * c->z)) / z;
                } else {
                    orr = c->orr; og = c->og; ob = c->ob;
                }
            }

            if (s->textured && t->textured) {
                /* the texture coordinate, interpolated with perspective */
                const float zz = z != 0.0f ? z : 1.0f;
                const float u = (l0 * a->u * a->z + l1 * b->u * b->z + l2 * c->u * c->z) / zz;
                const float v = (l0 * a->v * a->z + l1 * b->v * b->z + l2 * c->v * c->z) / zz;
                float texel[4];
                vf3_pvr2_sample_filtered(p, t, u, v, texel);
                static int raw_cache = -1;
                if (raw_cache < 0) raw_cache = getenv("VF3_PVR_RAWTEX") != NULL;
                const int raw = raw_cache;
                const float tr = texel[0], tg = texel[1], tb = texel[2];
                const float ta = s->ignore_alpha ? 1.0f : texel[3];
                switch (raw ? 0u : s->shad_instr) {
                case 0:                 /* the texture replaces the colour */
                    cr = tr; cg = tg; cb = tb; ca = ta;
                    break;
                case 1:                 /* the texture modulates the colour */
                    cr *= tr; cg *= tg; cb *= tb; ca = ta;
                    break;
                case 2:                 /* the texture is mixed in by its alpha */
                    cr = cr + (tr - cr) * ta;
                    cg = cg + (tg - cg) * ta;
                    cb = cb + (tb - cb) * ta;
                    break;
                default:                /* the texture modulates everything */
                    cr *= tr; cg *= tg; cb *= tb; ca *= ta;
                    break;
                }
                if (s->offset) {
                    cr += orr; cg += og; cb += ob;
                }
            }
            if (s->fog_ctrl == 0 || (s->fog_ctrl == 1 && s->offset)) {
                float coef;
                uint32_t fc;
                if (s->fog_ctrl == 0) {
                    coef = fog_coefficient(p, z);
                    fc = vf3_pvr2_reg32(p, 0xB0u);
                } else {
                    coef = s->gouraud ? (l0 * (a->oa * a->z) + l1 * (b->oa * b->z) + l2 * (c->oa * c->z)) / z : c->oa;
                    fc = vf3_pvr2_reg32(p, 0xB4u);
                }
                cr += ((float)((fc >> 16) & 0xFFu) / 255.0f - cr) * coef;
                cg += ((float)((fc >> 8) & 0xFFu) / 255.0f - cg) * coef;
                cb += ((float)(fc & 0xFFu) / 255.0f - cb) * coef;
            }
            if (s->colour_clamp) {
                cr = cr < 0.0f ? 0.0f : (cr > 1.0f ? 1.0f : cr);
                cg = cg < 0.0f ? 0.0f : (cg > 1.0f ? 1.0f : cg);
                cb = cb < 0.0f ? 0.0f : (cb > 1.0f ? 1.0f : cb);
                ca = ca < 0.0f ? 0.0f : (ca > 1.0f ? 1.0f : ca);
            }

            /* the punch-through list tests the alpha against the register */
            if (s->list_type == VF3_TA_LIST_PUNCH_THROUGH) {
                if (float_to_u8(ca) < s->alpha_ref) continue;
            }

            if (dither) {
                const float offset = dither_table[y & 3][x & 3];
                cr = dither_color(cr, offset * 0.5f);
                cg = dither_color(cg, offset * 0.25f);
                cb = dither_color(cb, offset * 0.5f);
                ca = dither_color(ca, 1.0f);
            }
            if (s->src_instr != 1 || s->dst_instr != 0) {
                blend(&p->color[index], cr, cg, cb, ca, s->src_instr, s->dst_instr);
            } else {
                p->color[index] = pack_argb(cr, cg, cb, ca);
            }
            if (!s->z_write_dis) p->depth[index] = frag_depth;
            if (s->shadow) s->shadow[index] = s->shadow_receiver ? SHADOW_RECEIVER : 0;
            ++p->stats.pixels;
        }
    }
    if (s->modifier_op == MODIFIER_NONE) ++p->stats.triangles;
}

/* Build the rasteriser's vertex from the decoder's. */
static void make_vertex(const vf3_ta_prim *prim, const vf3_ta_vertex *src,
                        rvertex *dst)
{
    dst->x = src->x;
    dst->y = src->y;
    dst->z = src->z;
    dst->u = src->u;
    dst->v = src->v;
    vertex_colour(prim, src, &dst->r, &dst->g, &dst->b, &dst->a);
    vertex_offset_colour(prim, src, &dst->orr, &dst->og, &dst->ob, &dst->oa);
}

typedef struct {
    rvertex v[3];
    texinfo texture;
    primstate state;
    float depth;
    unsigned order;
} sorted_triangle;

typedef struct {
    sorted_triangle *triangles;
    unsigned count;
} translucent_list;

static void submit_triangle(vf3_pvr2 *p, translucent_list *list, const rvertex *a,
                            const rvertex *b, const rvertex *c, const texinfo *t,
                            const primstate *s)
{
    if (!list) {
        draw_triangle(p, a, b, c, t, s);
        return;
    }
    sorted_triangle *triangle = &list->triangles[list->count];
    triangle->v[0] = *a;
    triangle->v[1] = *b;
    triangle->v[2] = *c;
    triangle->texture = *t;
    triangle->state = *s;
    triangle->state.depth_mode = 6;
    triangle->state.z_write_dis = 1;
    triangle->depth = fminf(a->z, fminf(b->z, c->z));
    triangle->order = list->count++;
}

static int compare_translucent_depth(const void *left, const void *right)
{
    const sorted_triangle *a = left, *b = right;
    if (a->depth < b->depth) return -1;
    if (a->depth > b->depth) return 1;
    return (a->order > b->order) - (a->order < b->order);
}

/* Draw the strips of a polygon: a strip of n vertices is the triangles
 * (0,1,2), (1,2,3), ... */
static void draw_polygon(vf3_pvr2 *p, const vf3_ta_prim *prim,
                         const vf3_ta_vertex *verts, translucent_list *translucent,
                         uint8_t *shadow)
{
    if (prim->count < 3) return;
    texinfo t;
    primstate s;
    vf3_pvr2_read_texture(p, prim, &t);
    read_prim(prim, p, &s);
    s.shadow = shadow;
    if (pvr_debug3())
        fprintf(stderr, "prim list %u fmt %u %ux%u col %u shad %u src %u dst %u ua %d gour %d off %d v0 %08x oc %08x isp %08x\n",
                prim->list_type, t.format, t.width, t.height, vf3_ta_coltype(prim->param.pcw), s.shad_instr,
                s.src_instr, s.dst_instr, s.use_alpha, s.gouraud, s.offset, verts[0].colour,
                verts[0].offset_colour, prim->param.isp_tsp);

    rvertex *rv = malloc((size_t)prim->count * sizeof *rv);
    if (!rv) return;
    for (unsigned i = 0; i < prim->count; ++i)
        make_vertex(prim, &verts[i], &rv[i]);

    unsigned start = 0;
    const unsigned cull = s.cull_mode;
    for (unsigned i = 0; i < prim->count; ++i) {
        if (!verts[i].end_strip && i + 1 < prim->count) continue;
        const unsigned n = i - start + 1;
        for (unsigned k = 2; k < n; ++k) {
            /* Strip winding alternates even though the vertices stay in TA order. */
            s.cull_mode = cull ^ (k & 1u);
            submit_triangle(p, translucent, &rv[start + k - 2], &rv[start + k - 1],
                            &rv[start + k], &t, &s);
        }
        start = i + 1;
    }
    free(rv);
}

/* The sprite's fourth corner: the hardware works out the plane through the
 * other three and puts the corner on it, with the texture coordinates that go
 * with it.  The reference does the same; this is its arithmetic. */
static void sprite_plane(rvertex *base)
{
    const rvertex *A = &base[2];
    const rvertex *B = &base[3];
    const rvertex *C = &base[1];
    rvertex *P = &base[0];
    const float AC_x = C->x - A->x, AC_y = C->y - A->y, AC_z = C->z - A->z;
    const float AB_x = B->x - A->x, AB_y = B->y - A->y, AB_z = B->z - A->z;
    const float AP_x = P->x - A->x, AP_y = P->y - A->y;
    const float k3 = AC_x * AB_y - AC_y * AB_x;
    if (k3 == 0.0f) return;
    const float k2 = (AP_x * AB_y - AP_y * AB_x) / k3;
    float k1 = 0.0f;
    if (AB_x == 0.0f) {
        if (AB_y == 0.0f) return;
        k1 = (P->y - A->y - k2 * AC_y) / AB_y;
    } else {
        k1 = (P->x - A->x - k2 * AC_x) / AB_x;
    }
    P->z = A->z + k1 * AB_z + k2 * AC_z;
    P->u = A->u + k1 * (B->u - A->u) + k2 * (C->u - A->u);
    P->v = A->v + k1 * (B->v - A->v) + k2 * (C->v - A->v);
}

/* A sprite is a rectangle: the hardware turns the four corners into a
 * triangle strip in the order (x3,y3), (x2,y2), (x0,y0), (x1,y1). */
static void draw_sprite(vf3_pvr2 *p, const vf3_ta_prim *prim,
                        const vf3_ta_vertex *verts, translucent_list *translucent,
                        uint8_t *shadow)
{
    if (prim->count < 4) return;
    texinfo t;
    primstate s;
    vf3_pvr2_read_texture(p, prim, &t);
    read_prim(prim, p, &s);
    s.shadow = shadow;
    if (pvr_debug3())
        fprintf(stderr, "sprite list %u fmt %u %ux%u shad %u src %u dst %u ua %d ign %d col %08x off %08x tsp %08x\n",
                prim->list_type, t.format, t.width, t.height, s.shad_instr, s.src_instr, s.dst_instr, s.use_alpha, s.ignore_alpha, verts[0].colour, verts[0].offset_colour, prim->param.tsp);
    /* the sprite's cull mode is flipped by the hardware */
    s.cull_mode ^= 1;

    rvertex rv[4];
    /* the decoder keeps the corners in the order they are in the stream:
     * (x0,y0,z0), (x1,y1,z1), (x2,y2,z2), (x3,y3).  The hardware's strip is
     * (x3,y3), (x2,y2,z2), (x0,y0,z0), (x1,y1,z1). */
    make_vertex(prim, &verts[0], &rv[2]);
    make_vertex(prim, &verts[1], &rv[3]);
    make_vertex(prim, &verts[2], &rv[1]);
    make_vertex(prim, &verts[3], &rv[0]);
    sprite_plane(rv);
    if (pvr_debug3())
        for (int k = 0; k < 4; ++k)
            fprintf(stderr, "  rv%d x %.1f y %.1f z %g u %.3f v %.3f c %.2f %.2f %.2f %.2f\n", k, rv[k].x, rv[k].y, rv[k].z, rv[k].u, rv[k].v, rv[k].r, rv[k].g, rv[k].b, rv[k].a);

    submit_triangle(p, translucent, &rv[0], &rv[1], &rv[2], &t, &s);
    s.cull_mode ^= 1u;
    submit_triangle(p, translucent, &rv[1], &rv[2], &rv[3], &t, &s);
    if (pvr_debug3())
        fprintf(stderr, "  -> pixels %u depth_mode %u cull %u zwd %d\n", p->stats.pixels, s.depth_mode, s.cull_mode, s.z_write_dis);
}

static uint32_t vram_parameter(const vf3_pvr2 *p, uint32_t address)
{
    const uint8_t *b = p->vram + vf3_pvr2_vram_map(address & (VF3_PVR2_VRAM_SIZE - 1u));
    return (uint32_t)b[0] | ((uint32_t)b[1] << 8) | ((uint32_t)b[2] << 16) | ((uint32_t)b[3] << 24);
}

static int translucent_autosort(const vf3_pvr2 *p)
{
    if (!(vf3_pvr2_reg32(p, REG_FPU_PARAM_CFG) & (1u << 21)))
        return !(vf3_pvr2_reg32(p, REG_ISP_FEED_CFG) & 1u);
    if (!p->vram) return 0;
    uint32_t tile = vf3_pvr2_reg32(p, REG_REGION_BASE) & ~3u;
    /* Type 2 uses the first populated region's PreSort bit. */
    unsigned list = 1;
    while (list <= 5 && (vram_parameter(p, tile + list * 4u) & 0x80000000u))
        ++list;
    if (list == 6) tile += 24u;
    return !(vram_parameter(p, tile) & (1u << 29));
}

/* ISP_BACKGND_T points to a primitive in the parameter buffer. The game's
 * opaque solid plane has the same packed color at all three vertices. */
static void draw_solid_background(vf3_pvr2 *p)
{
    const uint32_t depth_bits = vf3_pvr2_reg32(p, REG_ISP_BACKGND_D);
    float depth;
    memcpy(&depth, &depth_bits, sizeof depth);
    if (!(depth > 0.0f) || !isfinite(depth) || p->vram_bytes != VF3_PVR2_VRAM_SIZE)
        return;

    const uint32_t tag = vf3_pvr2_reg32(p, REG_ISP_BACKGND_T);
    const uint32_t base = (vf3_pvr2_reg32(p, REG_PARAM_BASE) & 0xF00000u) + ((tag >> 3) & 0x1FFFFFu) * 4u;
    const uint32_t skip = (tag >> 24) & 7u;
    const uint32_t isp = vram_parameter(p, base);
    const uint32_t tsp = vram_parameter(p, base + 4u);
    if (!skip || (isp & 0x03000000u) || ((tsp >> 26) & 0x3Fu) != 8u || ((tsp >> 22) & 3u) != 2u)
        return;

    const int intensity_shadow = (tag & 0x08000000u) && (vf3_pvr2_reg32(p, REG_FPU_SHAD_SCALE) & 0x100u);
    const uint32_t stride = (3u + skip * (intensity_shadow ? 2u : 1u)) * 4u;
    const uint32_t color_at = base + 24u + (tag & 7u) * stride;
    const uint32_t color = vram_parameter(p, color_at);
    if (color != vram_parameter(p, color_at + stride) || color != vram_parameter(p, color_at + 2u * stride))
        return;

    const uint32_t background_depth = (isp & 0x04000000u) ? 0 : framebuffer_depth(fmaxf(depth - 1e-6f, 1e-11f));
    for (unsigned y = p->clip_y0; y <= p->clip_y1; ++y) {
        for (unsigned x = p->clip_x0; x <= p->clip_x1; ++x) {
            const unsigned index = y * VF3_PVR2_WIDTH + x;
            p->color[index] = 0xff000000u | color;
            p->depth[index] = background_depth;
        }
    }
}

static int opaque_modifier(const vf3_ta_prim *prim)
{
    return prim->is_modvol && prim->list_type == VF3_TA_LIST_OPAQUE_MODVOL && prim->count >= 3;
}

static void draw_modifier(vf3_pvr2 *p, const vf3_ta_list *list,
                          const vf3_ta_prim *prim, const primstate *s)
{
    const vf3_ta_vertex *verts = list->verts + prim->vstart;
    for (unsigned i = 0; i + 2 < prim->count; i += 3) {
        rvertex a = {.x = verts[i].x, .y = verts[i].y, .z = verts[i].z};
        rvertex b = {.x = verts[i + 1].x, .y = verts[i + 1].y, .z = verts[i + 1].z};
        rvertex c = {.x = verts[i + 2].x, .y = verts[i + 2].y, .z = verts[i + 2].z};
        draw_triangle(p, &a, &b, &c, NULL, s);
    }
}

static void apply_opaque_modifiers(vf3_pvr2 *p, const vf3_ta_list *list, uint8_t *shadow)
{
    unsigned start = 0;
    for (unsigned i = 0; i < list->count; ++i) {
        const vf3_ta_prim *prim = &list->prims[i];
        if (!opaque_modifier(prim)) continue;
        const unsigned mode = prim->param.isp_tsp >> 29;
        const int last = vf3_ta_volume(prim->param.pcw);
        primstate s = {
            .depth_mode = 4,
            .cull_mode = ((prim->param.isp_tsp >> 27) & 3u) ^ 1u,
            .shadow = shadow,
            .modifier_op = !last && mode ? MODIFIER_SET : MODIFIER_TOGGLE,
        };
        draw_modifier(p, list, prim, &s);
        if (mode != 1 && mode != 2) continue;

        /* Combine the accumulated volume with the shadow area over the group. */
        s.depth_mode = 7;
        s.modifier_op = mode == 1 ? MODIFIER_INCLUDE : MODIFIER_EXCLUDE;
        for (unsigned j = start; j <= i; ++j) {
            if (opaque_modifier(&list->prims[j])) draw_modifier(p, list, &list->prims[j], &s);
        }
        start = i + 1;
    }

    const float factor = (vf3_pvr2_reg32(p, REG_FPU_SHAD_SCALE) & 0xffu) / 256.0f;
    for (unsigned y = p->clip_y0; y <= p->clip_y1; ++y) {
        for (unsigned x = p->clip_x0; x <= p->clip_x1; ++x) {
            const unsigned index = y * VF3_PVR2_WIDTH + x;
            const unsigned enabled = SHADOW_AREA | SHADOW_RECEIVER;
            if ((shadow[index] & enabled) == enabled)
                blend(&p->color[index], 0.0f, 0.0f, 0.0f, 1.0f - factor, 4, 5);
        }
    }
}

static void draw_colour_list(vf3_pvr2 *p, const vf3_ta_list *list,
                             int draw_translucent, translucent_list *queue, uint8_t *shadow)
{
    /* Track TA face latches in submission order even when drawing one pass. */
    float last_face[8] = {1, 1, 1, 1, 1, 1, 1, 1};
    for (unsigned i = 0; i < list->count; ++i) {
        const vf3_ta_prim *prim = &list->prims[i];
        if (prim->is_modvol) continue;
        vf3_ta_prim shared;
        if (!prim->is_sprite && vf3_ta_coltype(prim->param.pcw) >= 2) {
            if (prim->param.param_type == VF3_TA_PARAM_FACE_OFFSET)
                memcpy(last_face, prim->param.face, sizeof last_face);
            else if (vf3_ta_coltype(prim->param.pcw) == 2)
                memcpy(last_face, prim->param.face, 4 * sizeof *last_face);
            shared = *prim;
            memcpy(shared.param.face, last_face, sizeof last_face);
            prim = &shared;
        }
        if ((prim->list_type == VF3_TA_LIST_TRANSLUCENT) != draw_translucent) continue;
        const vf3_ta_vertex *verts = list->verts + prim->vstart;
        if (prim->is_sprite) draw_sprite(p, prim, verts, queue, shadow);
        else draw_polygon(p, prim, verts, queue, shadow);
        if (vf3_ta_texture(prim->param.pcw)) ++p->stats.textured;
    }
}

unsigned vf3_pvr2_rasterise(vf3_pvr2 *p, const vf3_ta_list *list)
{
    if (!p->fb || !p->color || !p->depth) return 0;
    for (unsigned y = p->clip_y0; y <= p->clip_y1; ++y) {
        for (unsigned x = p->clip_x0; x <= p->clip_x1; ++x) {
            const unsigned index = y * VF3_PVR2_WIDTH + x;
            p->color[index] = vf3_pvr2_decode_texel(1, p->fb[index]);
        }
    }
    /* Reset per-render depth, then draw the surface named by the ISP tag. */
    memset(p->depth, 0, (size_t)VF3_PVR2_PIXELS * sizeof *p->depth);
    draw_solid_background(p);
    p->stats.pixels = 0;
    p->stats.triangles = 0;
    p->stats.textured = 0;
    translucent_list translucent = {0};
    if (translucent_autosort(p)) {
        size_t vertices = 0;
        for (unsigned i = 0; i < list->count; ++i) {
            if (list->prims[i].list_type == VF3_TA_LIST_TRANSLUCENT)
                vertices += list->prims[i].count;
        }
        if (vertices && vertices <= SIZE_MAX / sizeof *translucent.triangles)
            translucent.triangles = malloc(vertices * sizeof *translucent.triangles);
    }
    uint8_t *shadow = NULL;
    for (unsigned i = 0; i < list->count; ++i) {
        if (opaque_modifier(&list->prims[i])) {
            shadow = calloc(VF3_PVR2_PIXELS, 1);
            break;
        }
    }
    draw_colour_list(p, list, 0, NULL, shadow);
    if (shadow) apply_opaque_modifiers(p, list, shadow);
    free(shadow);
    draw_colour_list(p, list, 1, translucent.triangles ? &translucent : NULL, NULL);
    if (translucent.count) {
        qsort(translucent.triangles, translucent.count, sizeof *translucent.triangles,
              compare_translucent_depth);
        for (unsigned i = 0; i < translucent.count; ++i) {
            const sorted_triangle *triangle = &translucent.triangles[i];
            draw_triangle(p, &triangle->v[0], &triangle->v[1], &triangle->v[2],
                          &triangle->texture, &triangle->state);
        }
    }
    free(translucent.triangles);
    for (unsigned y = p->clip_y0; y <= p->clip_y1; ++y) {
        for (unsigned x = p->clip_x0; x <= p->clip_x1; ++x) {
            const unsigned index = y * VF3_PVR2_WIDTH + x;
            p->fb[index] = pack565(p->color[index], p->pack_mode == 1);
        }
    }
    return p->stats.pixels;
}
