/* Fighter and stage software rasterization and shadow volumes. */
#include "fighter_view_internal.h"
#ifdef _WIN32
#include "fighter_raster_d3d11.h"
#endif
#include "render/pvr_filter.h"
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

struct vf3_fighter_translucent_triangle {
    SDL_Vertex vertices[3];
    float depth[3];
    const vf3_fighter_texture *texture;
    bool ignore_texture_alpha;
    uint8_t mirror;
    float far_depth;
    size_t order;
};

static void draw_translucent_triangles(vf3_fighter_raster *raster);

void vf3_fighter_raster_forget_textures(vf3_fighter_raster *raster)
{
#ifdef _WIN32
    if (raster->gpu)
        vf3_d3d11_raster_forget_textures(raster->gpu);
#else
    (void)raster;
#endif
}

void vf3_fighter_raster_free(vf3_fighter_raster *raster)
{
#ifdef _WIN32
    vf3_d3d11_raster_destroy(raster->gpu);
#endif
    if (raster->texture) SDL_DestroyTexture(raster->texture);
    free(raster->pixels);
    free(raster->depth);
    free(raster->translucent);
    free(raster->shadow);
    free(raster->receiver);
    *raster = (vf3_fighter_raster){0};
}

/* FOG_TABLE at TA 277: entry i interpolates from point i to i + 1. The table,
 * FOG_DENSITY 0x890d and FOG_COL_RAM 0xffc00040 are unchanged in every
 * opening checkpoint from TA 150 to 4150. */
static const vf3_fighter_fog_state OPENING_FOG = { 0xc00040u, 0x890du, {
        0xfe, 0xfd, 0xfb, 0xf9, 0xf7, 0xf6, 0xf4, 0xf2, 0xf0, 0xee, 0xed, 0xeb,
        0xe9, 0xe7, 0xe5, 0xe4, 0xe2, 0xe0, 0xde, 0xdc, 0xdb, 0xd9, 0xd7, 0xd5,
        0xd3, 0xd2, 0xd0, 0xce, 0xcc, 0xcb, 0xc9, 0xc7, 0xc5, 0xc3, 0xc2, 0xc0,
        0xbe, 0xbc, 0xba, 0xb9, 0xb7, 0xb5, 0xb3, 0xb1, 0xb0, 0xae, 0xac, 0xaa,
        0xa8, 0xa7, 0xa5, 0xa3, 0xa1, 0x9f, 0x9e, 0x9c, 0x9a, 0x98, 0x97, 0x95,
        0x93, 0x91, 0x8f, 0x8e, 0x8c, 0x8a, 0x88, 0x86, 0x85, 0x83, 0x81, 0x7f,
        0x7d, 0x7c, 0x7a, 0x78, 0x76, 0x74, 0x73, 0x71, 0x6f, 0x6d, 0x6b, 0x6a,
        0x68, 0x66, 0x64, 0x63, 0x61, 0x5f, 0x5d, 0x5b, 0x5a, 0x58, 0x56, 0x54,
        0x52, 0x51, 0x4f, 0x4d, 0x4b, 0x49, 0x48, 0x46, 0x44, 0x42, 0x40, 0x3f,
        0x3d, 0x3b, 0x39, 0x37, 0x36, 0x34, 0x32, 0x30, 0x2f, 0x2d, 0x2b, 0x29,
        0x27, 0x26, 0x24, 0x22, 0x20, 0x1e, 0x1d, 0x1b, 0x1b
} };

#include "opening_fade_fog.inc"

const vf3_fighter_fog_state *vf3_opening_fade_fog(uint32_t ta)
{
    const size_t rows = sizeof OPENING_FADE_FOG / sizeof OPENING_FADE_FOG[0];
    if (ta < OPENING_FADE_FIRST_TA) return NULL;
    const size_t row = ta - OPENING_FADE_FIRST_TA;
    return &OPENING_FADE_FOG[row < rows ? row : rows - 1];
}

float vf3_fighter_fog(float inverse_depth)
{
    return vf3_fighter_fog_at(NULL, inverse_depth);
}

float vf3_fighter_fog_at(const vf3_fighter_fog_state *state, float inverse_depth)
{
    if (!state) state = &OPENING_FOG;
    const uint8_t *table = state->table;
    /* FOG_DENSITY: unsigned mantissa over 128, signed eight-bit exponent. */
    const float density = ldexpf((float)(state->density >> 8) / 128.0f,
                                 (int8_t)(state->density & 0xffu));
    const float z = fminf(255.99998f, fmaxf(1.0f, inverse_depth * density));
    int exponent;
    const float mantissa = frexpf(z, &exponent) * 32.0f - 16.0f;
    const int index = (exponent - 1) * 16 + (int)mantissa;
    const float fraction = mantissa - floorf(mantissa);
    return (table[index] + (table[index + 1] - table[index]) * fraction) / 255.0f;
}

enum { SHADOW_AREA = 1, SHADOW_VOLUME = 2 };

int vf3_fighter_raster_shadow_begin(vf3_fighter_raster *raster)
{
#ifdef _WIN32
    if (raster->gpu) {
        vf3_d3d11_raster_shadow_begin(raster->gpu);
        return 0;
    }
#endif
    const size_t count = (size_t)raster->width * raster->height;
    if (!raster->shadow && !(raster->shadow = malloc(count)))
        return -1;
    memset(raster->shadow, 0, count);
    return 0;
}

void vf3_fighter_raster_shadow_triangle(vf3_fighter_raster *raster, const float v[3][3])
{
#ifdef _WIN32
    if (raster->gpu) {
        vf3_d3d11_raster_shadow_triangle(raster->gpu, v);
        return;
    }
#endif
    const float area = (v[1][0] - v[0][0]) * (v[2][1] - v[0][1]) -
                       (v[1][1] - v[0][1]) * (v[2][0] - v[0][0]);
    if (fabsf(area) < 0.001f) return;
    const int x0 = (int)fmaxf(0.0f, floorf(fminf(v[0][0], fminf(v[1][0], v[2][0]))));
    const int y0 = (int)fmaxf(0.0f, floorf(fminf(v[0][1], fminf(v[1][1], v[2][1]))));
    const int x1 = (int)fminf(raster->width, ceilf(fmaxf(v[0][0], fmaxf(v[1][0], v[2][0]))));
    const int y1 = (int)fminf(raster->height, ceilf(fmaxf(v[0][1], fmaxf(v[1][1], v[2][1]))));
    /* Shared edges of a volume must toggle a pixel once: give an edge to the
     * triangle for which it is top or left. */
    bool owns[3];
    const float winding = area > 0.0f ? 1.0f : -1.0f;
    for (unsigned i = 0; i < 3; ++i) {
        const float dx = v[(i + 2) % 3][0] - v[(i + 1) % 3][0];
        const float dy = v[(i + 2) % 3][1] - v[(i + 1) % 3][1];
        owns[i] = dy * winding < 0.0f || (dy == 0.0f && dx * winding > 0.0f);
    }
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            float w[3];
            bool inside = true;
            for (unsigned i = 0; i < 3 && inside; ++i) {
                const float *a = v[(i + 1) % 3], *b = v[(i + 2) % 3];
                const float edge = (b[0] - a[0]) * (y + 0.5f - a[1]) -
                                   (b[1] - a[1]) * (x + 0.5f - a[0]);
                w[i] = edge / area;
                inside = w[i] > 0.0f || (w[i] == 0.0f && owns[i]);
            }
            const size_t pixel = (size_t)y * raster->width + x;
            if (inside && (w[0] * v[0][2] + w[1] * v[1][2] + w[2] * v[2][2]) *
                          raster->depth[pixel] > 1.0f)
                raster->shadow[pixel] ^= SHADOW_VOLUME;
        }
    }
}

void vf3_fighter_raster_shadow_close(vf3_fighter_raster *raster, bool exclude)
{
#ifdef _WIN32
    if (raster->gpu) {
        vf3_d3d11_raster_shadow_close(raster->gpu, exclude);
        return;
    }
#endif
    const size_t count = (size_t)raster->width * raster->height;
    for (size_t i = 0; i < count; ++i) {
        uint8_t *mask = &raster->shadow[i];
        if (!(*mask & SHADOW_VOLUME)) continue;
        *mask = exclude ? 0 : SHADOW_AREA;
    }
}

void vf3_fighter_raster_shadow_apply(vf3_fighter_raster *raster, float factor)
{
#ifdef _WIN32
    if (raster->gpu) {
        vf3_d3d11_raster_shadow_apply(raster->gpu, factor);
        return;
    }
#endif
    const size_t count = (size_t)raster->width * raster->height;
    for (size_t i = 0; i < count; ++i) {
        if (!(raster->shadow[i] & SHADOW_AREA) || !raster->receiver[i]) continue;
        const uint32_t color = raster->pixels[i];
        uint32_t shaded = color & 0xff000000u;
        for (unsigned shift = 0; shift < 24; shift += 8)
            shaded |= (uint32_t)((color >> shift & 255u) * factor) << shift;
        raster->pixels[i] = shaded;
    }
}

int vf3_fighter_raster_init(SDL_Renderer *renderer, int width, int height,
                            vf3_fighter_raster *raster)
{
    if (!renderer || !raster || width <= 0 || height <= 0 ||
        width > INT_MAX / (int)sizeof(uint32_t) ||
        (size_t)width > SIZE_MAX / (size_t)height / sizeof(float))
        return -1;
    const size_t count = (size_t)width * height;
    raster->width = width;
    raster->height = height;
    raster->pixels = malloc(count * sizeof *raster->pixels);
    raster->depth = malloc(count * sizeof *raster->depth);
    raster->receiver = calloc(count, 1);
    raster->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                         SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!raster->pixels || !raster->depth || !raster->receiver || !raster->texture ||
        !SDL_SetTextureBlendMode(raster->texture, SDL_BLENDMODE_BLEND)) {
        vf3_fighter_raster_free(raster);
        return -1;
    }
    return 0;
}

bool vf3_fighter_raster_enable_gpu(SDL_Renderer *renderer, vf3_fighter_raster *raster)
{
#ifdef _WIN32
    if (!raster->gpu)
        raster->gpu = vf3_d3d11_raster_create(renderer, raster->width, raster->height);
    return raster->gpu != NULL;
#else
    (void)renderer;
    (void)raster;
    return false;
#endif
}

void vf3_fighter_raster_clear(vf3_fighter_raster *raster)
{
    raster->translucent_count = 0;
#ifdef _WIN32
    if (raster->gpu) {
        vf3_d3d11_raster_clear(raster->gpu);
        return;
    }
#endif
    const size_t count = (size_t)raster->width * raster->height;
    memset(raster->pixels, 0, count * sizeof *raster->pixels);
    memset(raster->receiver, 0, count);
    for (size_t i = 0; i < count; ++i) raster->depth[i] = INFINITY;
}

bool vf3_fighter_raster_present(SDL_Renderer *renderer, vf3_fighter_raster *raster)
{
    draw_translucent_triangles(raster);
#ifdef _WIN32
    if (raster->gpu)
        return vf3_d3d11_raster_draw(raster->gpu, renderer,
            raster->fog ? (raster->fog_state ? raster->fog_state : &OPENING_FOG) : NULL);
#endif
    return SDL_UpdateTexture(raster->texture, NULL, raster->pixels,
                              raster->width * (int)sizeof *raster->pixels) &&
           SDL_RenderTexture(renderer, raster->texture, NULL, NULL);
}

static float triangle_edge(SDL_FPoint a, SDL_FPoint b, float x, float y)
{
    return (b.x - a.x) * (y - a.y) - (b.y - a.y) * (x - a.x);
}

static uint32_t blend_fighter_pixel(uint32_t src, uint32_t dst)
{
    const uint32_t alpha = src >> 24;
    const uint32_t dst_alpha = dst >> 24;
    if (alpha == 255u || dst_alpha == 0u) return src;
    const uint32_t src_weight = alpha * 255u;
    const uint32_t dst_weight = dst_alpha * (255u - alpha);
    const uint32_t weight = src_weight + dst_weight;
    uint32_t pixel = ((weight + 127u) / 255u) << 24;
    for (unsigned shift = 0; shift < 24; shift += 8) {
        const uint32_t channel = ((src >> shift & 255u) * src_weight +
                                  (dst >> shift & 255u) * dst_weight + weight / 2u) / weight;
        pixel |= channel << shift;
    }
    return pixel;
}

/* A mirrored axis repeats every two textures: the second one runs backwards. */
static uint32_t wrap_texel(int i, uint32_t size, bool mirrored)
{
    if (mirrored && ((uint32_t)i & size))
        i = ~i;
    return (uint32_t)i & (size - 1u);
}

static uint32_t sample_texture(const vf3_fighter_texture *texture, unsigned mirror,
                               float u, float v)
{
    const bool mirror_u = (mirror & 2u) != 0, mirror_v = (mirror & 1u) != 0;
    const float x = (mirror_u ? 2.0f * (0.5f * u - floorf(0.5f * u)) : u - floorf(u)) *
                    texture->width - 0.5f;
    const float y = (mirror_v ? 2.0f * (0.5f * v - floorf(0.5f * v)) : v - floorf(v)) *
                    texture->height - 0.5f;
    const int x0 = (int)floorf(x), y0 = (int)floorf(y);
    unsigned weights[4];
    vf3_pvr_filter_weights((unsigned)((x - x0) * 256.0f + 0.5f),
                           (unsigned)((y - y0) * 256.0f + 0.5f), weights);
    const uint32_t *top = texture->pixels +
        wrap_texel(y0, texture->height, mirror_v) * texture->width;
    const uint32_t *bottom = texture->pixels +
        wrap_texel(y0 + 1, texture->height, mirror_v) * texture->width;
    const uint32_t left = wrap_texel(x0, texture->width, mirror_u);
    const uint32_t right = wrap_texel(x0 + 1, texture->width, mirror_u);
    const uint32_t texels[4] = {top[left], top[right], bottom[left], bottom[right]};
    uint32_t color = 0;
    for (unsigned shift = 0; shift < 32; shift += 8) {
        unsigned sum = 0;
        for (unsigned i = 0; i < 4; ++i)
            sum += ((texels[i] >> shift) & 255u) * weights[i];
        color |= ((sum + 128u) >> 8) << shift;
    }
    return color;
}

/* ISP culling of one triangle: mode 2 drops a negative screen area, mode 3 a
 * positive one.  `mirror` is -1 when the model is drawn mirrored. */
bool vf3_view_isp_culled(const vf3_fighter_view *view, uint32_t index, const SDL_Vertex *a,
                       const SDL_Vertex *b, const SDL_Vertex *c, int mirror)
{
    const unsigned cull = view->scene.triangle_cull ? view->scene.triangle_cull[index / 3u] : 0;
    const float area = triangle_edge(a->position, b->position, c->position.x, c->position.y) *
                       (float)mirror;
    return (cull == 2 && area < 0.0f) || (cull == 3 && area > 0.0f);
}

void vf3_view_raster_triangle(vf3_fighter_raster *raster, const vf3_fighter_texture *texture,
    bool ignore_texture_alpha, bool translucent, const SDL_Vertex *a, const SDL_Vertex *b,
    const SDL_Vertex *c, float za, float zb, float zc)
{
#ifdef _WIN32
    if (raster->gpu) {
        const SDL_Vertex vertices[3] = {*a, *b, *c};
        const float depth[3] = {za, zb, zc};
        vf3_d3d11_raster_triangle(raster->gpu, vertices, depth, texture,
                                 ignore_texture_alpha, translucent, raster->receiving,
                                 raster->mirror);
        return;
    }
#endif
    const SDL_FPoint pa = a->position, pb = b->position, pc = c->position;
    const float area = triangle_edge(pa, pb, pc.x, pc.y);
    if (fabsf(area) < 0.001f) return;
    const int x0 = (int)fmaxf(0.0f, floorf(fminf(pa.x, fminf(pb.x, pc.x))));
    const int y0 = (int)fmaxf(0.0f, floorf(fminf(pa.y, fminf(pb.y, pc.y))));
    const int x1 = (int)fminf(raster->width, ceilf(fmaxf(pa.x, fmaxf(pb.x, pc.x))));
    const int y1 = (int)fminf(raster->height, ceilf(fmaxf(pa.y, fmaxf(pb.y, pc.y))));
    const float inv_area = 1.0f / area;
    const float inv_za = 1.0f / za, inv_zb = 1.0f / zb, inv_zc = 1.0f / zc;
    for (int y = y0; y < y1; ++y) {
        for (int x = x0; x < x1; ++x) {
            const float wa = triangle_edge(pb, pc, x + 0.5f, y + 0.5f) * inv_area;
            const float wb = triangle_edge(pc, pa, x + 0.5f, y + 0.5f) * inv_area;
            const float wc = 1.0f - wa - wb;
            if (wa < 0.0f || wb < 0.0f || wc < 0.0f) continue;
            const size_t pixel = (size_t)y * raster->width + x;
            const float qa = wa * inv_za, qb = wb * inv_zb, qc = wc * inv_zc;
            const float depth = 1.0f / (qa + qb + qc);
            if (depth > raster->depth[pixel] ||
                (!translucent && depth == raster->depth[pixel])) continue;
            uint32_t color = 0xffffffffu;
            if (texture) {
                const float u = (qa * a->tex_coord.x + qb * b->tex_coord.x + qc * c->tex_coord.x) * depth;
                const float v = (qa * a->tex_coord.y + qb * b->tex_coord.y + qc * c->tex_coord.y) * depth;
                /* Retail TSP words select bilinear filtering for every list. */
                color = sample_texture(texture, raster->mirror, u, v);
                if (ignore_texture_alpha) color |= 0xff000000u;
                if (!(color >> 24)) continue;
            }
            const float light = (qa * a->color.r + qb * b->color.r + qc * c->color.r) * depth;
            uint32_t r = (uint32_t)((color >> 16 & 255u) * light);
            uint32_t g = (uint32_t)((color >> 8 & 255u) * light);
            uint32_t blue = (uint32_t)((color & 255u) * light);
            if (raster->fog) {
                const float fog = vf3_fighter_fog_at(raster->fog_state, 1.0f / depth);
                const uint32_t tint = raster->fog_state ? raster->fog_state->colour
                                                        : OPENING_FOG.colour;
                r = (uint32_t)(r + ((float)(tint >> 16 & 255u) - r) * fog);
                g = (uint32_t)(g + ((float)(tint >> 8 & 255u) - g) * fog);
                blue = (uint32_t)(blue + ((float)(tint & 255u) - blue) * fog);
            }
            if (!translucent) {
                raster->depth[pixel] = depth;
                raster->receiver[pixel] = raster->receiving;
            }
            const float vertex_alpha = a->color.a == b->color.a && a->color.a == c->color.a
                ? fmaxf(0.0f, fminf(1.0f, a->color.a))
                : fmaxf(0.0f, fminf(1.0f,
                    (qa * a->color.a + qb * b->color.a + qc * c->color.a) * depth));
            const uint32_t alpha = (uint32_t)((color >> 24) * vertex_alpha);
            const uint32_t shaded = (alpha << 24) | (r << 16) | (g << 8) | blue;
            raster->pixels[pixel] = blend_fighter_pixel(shaded, raster->pixels[pixel]);
        }
    }
}

bool vf3_view_queue_translucent_triangle(vf3_fighter_raster *raster,
    const vf3_fighter_texture *texture, bool ignore_texture_alpha,
    const SDL_Vertex *a, const SDL_Vertex *b,
    const SDL_Vertex *c, float za, float zb, float zc)
{
    if (raster->translucent_count == raster->translucent_capacity) {
        const size_t capacity = raster->translucent_capacity ?
                                2 * raster->translucent_capacity : 128;
        if (capacity > SIZE_MAX / sizeof *raster->translucent)
            return false;
        void *entries = realloc(raster->translucent, capacity * sizeof *raster->translucent);
        if (!entries)
            return false;
        raster->translucent = entries;
        raster->translucent_capacity = capacity;
    }
    const size_t index = raster->translucent_count++;
    raster->translucent[index] = (vf3_fighter_translucent_triangle){
        .vertices = {*a, *b, *c}, .depth = {za, zb, zc}, .texture = texture,
        .ignore_texture_alpha = ignore_texture_alpha, .mirror = raster->mirror,
        .far_depth = fmaxf(za, fmaxf(zb, zc)), .order = index
    };
    return true;
}

static int compare_translucent_triangle(const void *left, const void *right)
{
    const vf3_fighter_translucent_triangle *a = left, *b = right;
    if (a->far_depth > b->far_depth) return -1;
    if (a->far_depth < b->far_depth) return 1;
    return (a->order > b->order) - (a->order < b->order);
}

static void draw_translucent_triangles(vf3_fighter_raster *raster)
{
    if (raster->translucent_count > 1)
        qsort(raster->translucent, raster->translucent_count, sizeof *raster->translucent,
              compare_translucent_triangle);
    for (size_t i = 0; i < raster->translucent_count; ++i) {
        const vf3_fighter_translucent_triangle *item = &raster->translucent[i];
        raster->mirror = item->mirror;
        vf3_view_raster_triangle(raster, item->texture, item->ignore_texture_alpha, true,
            &item->vertices[0], &item->vertices[1], &item->vertices[2],
            item->depth[0], item->depth[1], item->depth[2]);
    }
    raster->translucent_count = 0;
    raster->mirror = 0;
}

