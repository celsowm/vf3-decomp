#include "fighter_view.h"
#include "atan_turn.h"
#include "matrix.h"
#include "terrain_wrap.h"

#include "pol.h"
#include "pvr_texture.h"
#include "render/pvr_filter.h"

#include <fenv.h>
#include <limits.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

static const float stage_center_x = 480.0f;
static const float stage_center_y = 270.0f;
/* ST01 Flycast frame 8400. Map the 640x480 viewport to 720x540. */
static const float stage_focal_x = 831.0015f;
static const float stage_focal_y = 805.0326f;
static const float stage_near = 0.0039615f;
static const float radians_per_turn_unit = 6.28318530717958647692f / 65536.0f;

struct vf3_fighter_translucent_triangle {
    SDL_Vertex vertices[3];
    float depth[3];
    const vf3_fighter_texture *texture;
    float far_depth;
    size_t order;
};

static void draw_translucent_triangles(vf3_fighter_raster *raster);

static void stage_view_vector(float x, float y, float z, float view[3])
{
    view[0] = 0.7429438f * x - 0.6693538f * z;
    view[1] = -0.1143076f * x + 0.9853104f * y - 0.1268747f * z;
    view[2] = -0.6595213f * x - 0.1707730f * y - 0.7320302f * z;
}

static void stage_camera_prepare(vf3_stage_camera *camera)
{
    /* 0x8C03D4F0 uses cotangent of the half lens angle for the horizontal
     * projection. The vertical multiplier is 31/24 in the game viewport. */
    camera->lens_scale = (360.0f / stage_focal_x) /
        tanf((camera->filter.lens / 2u) * radians_per_turn_unit);
    vf3_native_camera_view(&camera->filter, camera->view);
}

vf3_stage_camera vf3_stage_camera_look_at(const float eye[3], const float target[3], uint16_t lens)
{
    vf3_stage_camera camera = { .filter = vf3_native_camera_look_at(eye, target, lens),
                                .tracking = true };
    stage_camera_prepare(&camera);
    return camera;
}

static bool stage_sky_scroll(const vf3_camera_filter *camera, int yaw_bias,
                             int pitch_bias, int *yaw_scroll, int *shift)
{
    /* Camera-to-sprite scroll at 0x8C0C4F16–0x8C0C4FD6. */
    const int lens = camera->lens;
    if (!lens)
        return false;
    *yaw_scroll = (uint16_t)(-camera->yaw - yaw_bias) * 496 /
                  (lens > 0x2600 ? 0x2aaa : 0x2000);
    vf3_native_aim angle = { .fpscr = 0x240001,
                            .fr = { [4] = tanf((lens / 2) * radians_per_turn_unit)
                                         * 0.7741934657f } };
    vf3_native_atan_turn(&angle);
    if (!angle.r[0])
        return false;
    *shift = (int16_t)camera->pitch * 192 / (int)angle.r[0] - pitch_bias;
    return true;
}

size_t vf3_stage_st01_sky(const vf3_camera_filter *camera, float left_edge, float right_edge,
                          vf3_stage_sky_sprite sprites[VF3_STAGE_SKY_MAX_SPRITES])
{
    int scroll, shift;
    if (!stage_sky_scroll(camera, -31232, 16, &scroll, &shift))
        return 0;
    const int rows = shift >= 0 ? shift / 8 : (shift - 7) / 8;
    const float sx = 1.29f;
    const float width = 1024.0f * sx;
    const float top = 8.0f + 1.25f * shift;
    size_t count = 0;
    /* 0x423E–0x4243 in the extended atlas at 0x0C11ABB0. The two
     * border strips repeat vertically (0x8C0C5222 and 0x8C0C5294). */
    if (rows >= 0) {
        const int top_rows = rows < 48 ? rows : 48;
        sprites[count++] = (vf3_stage_sky_sprite){
            0.0f, 0.0f, width, (top_rows + 2) * 10.0f, 1.0f, .99609375f, .9921875f
        };
    }
    if (rows + 35 < 48) {
        const int bottom_rows = rows + 35 > 0 ? rows + 35 : 0;
        sprites[count++] = (vf3_stage_sky_sprite){
            0.0f, 8.0f + bottom_rows * 10.0f, width, (49 - bottom_rows) * 10.0f,
            1.0f, .859375f, .8515625f
        };
    }
    /* 0x8C0C53F6 emits the three bands on page 52 and the tail on 53.
     * The first three advance by width minus one. The tail advances
     * by its full width before the first band repeats. */
    static const float v_start[] = {.99609375f, .7265625f, .453125f, .99609375f, .99609375f};
    static const float v_end[] = {.7265625f, .453125f, .1796875f, .7265625f, .7265625f};
    int left = -(scroll % (3 * 1024 + 896));
    if (left * sx > left_edge) {
        sprites[count++] = (vf3_stage_sky_sprite){
            (left - 896) * sx, top, 896.0f * sx, 350.0f, .875f,
            v_start[3], v_end[3], 1, true
        };
    }
    for (unsigned band = 0; band < SDL_arraysize(v_start); ++band) {
        const bool tail = band == 3;
        const int pixels = tail ? 896 : 1024;
        sprites[count++] = (vf3_stage_sky_sprite){
            left * sx, top, pixels * sx, 350.0f, tail ? .875f : 1.0f,
            v_start[band], v_end[band], tail ? 1 : 0, true
        };
        left += tail ? pixels : pixels - 1;
        if (left * sx > right_edge)
            break;
    }
    return count;
}

size_t vf3_stage_st0c_sky(const vf3_camera_filter *camera,
                         vf3_stage_sky_sprite sprites[4])
{
    int yaw_scroll, shift;
    if (!stage_sky_scroll(camera, 0, 0, &yaw_scroll, &shift))
        return 0;
    const int rows = shift >= 0 ? shift / 8 : (shift - 7) / 8;

    /* Tile 0x421D at 0x8C11B85E is 992x320, with 8px top and bottom
     * strips. 0x8C07B35C supplies the sprite scales and Y origin.
     * Texture endpoints below are the truncated TA UV halfwords. */
    const float width = 992.0f * 1.29f;
    const float left = -(yaw_scroll % 992) * 1.29f;
    const float top = 8.0f + 1.25f * shift;
    size_t count = 0;
    if (rows >= 0) {
        const int top_rows = rows < 48 ? rows : 48;
        sprites[count++] = (vf3_stage_sky_sprite){
            0.0f, 0.0f, width, (top_rows + 2) * 10.0f,
            0.96875f, 0.99609375f, 0.9921875f
        };
    }
    if (rows + 40 < 48) {
        const int bottom_rows = rows + 40 > 0 ? rows + 40 : 0;
        sprites[count++] = (vf3_stage_sky_sprite){
            0.0f, 8.0f + bottom_rows * 10.0f, width, (49 - bottom_rows) * 10.0f,
            0.96875f, 0.6953125f, 0.6875f
        };
    }
    sprites[count++] = (vf3_stage_sky_sprite){
        left, top, width, 400.0f, 0.96875f, 0.99609375f, 0.6875f
    };
    sprites[count++] = (vf3_stage_sky_sprite){
        left + 991.0f * 1.29f, top, width, 400.0f, 0.96484375f, 0.99609375f, 0.6875f
    };
    return count;
}

bool vf3_save_preview_png(SDL_Surface *surface, const char *path)
{
    if (!surface || !path)
        return SDL_SetError("surface and capture path are required");
    const char *extension = strrchr(path, '.');
    if (!extension || SDL_strcasecmp(extension, ".png"))
        return SDL_SetError("capture output must end with .png");
    return SDL_SavePNG(surface, path);
}

void vf3_fighter_view_free(vf3_fighter_view *view)
{
    if (!view)
        return;
    if (view->textures) {
        for (uint32_t i = 0; i < view->texture_count; ++i)
            if (view->textures[i])
                SDL_DestroyTexture(view->textures[i]);
    }
    free(view->textures);
    if (view->cpu_textures)
        for (uint32_t i = 0; i < view->texture_count; ++i)
            free(view->cpu_textures[i].pixels);
    free(view->cpu_textures);
    free(view->vertex_depth);
    free(view->vertices);
    free(view->indices);
    free(view->depth_order);
    pol_scene_free(&view->scene);
    memset(view, 0, sizeof *view);
}

int vf3_fighter_view_init_linked(SDL_Renderer *renderer,
                          const void *pol_data, uint32_t pol_size,
                          const void *tex_data, size_t tex_size,
                          vf3_fighter_raster *raster, const PolLinkNode *nodes,
                          uint32_t node_count,
                          vf3_fighter_view *out)
{
    PolHeader header;
    PolTextureDesc *descs = NULL;
    bool *texture_used = NULL;
    uint32_t desc_count = 0;
    vf3_fighter_view view;
    int result = -1;
    if (!renderer || !pol_data || !tex_data || !out)
        return -1;
    memset(out, 0, sizeof *out);
    memset(&view, 0, sizeof view);
    if (pol_header(pol_data, pol_size, &header) != 0 ||
        pol_textures(pol_data, pol_size, NULL, 0, &desc_count) != -2 ||
        desc_count != header.texture_count || desc_count == 0 ||
        desc_count > (uint32_t)INT_MAX)
        goto done;
    descs = (PolTextureDesc *)calloc(desc_count, sizeof *descs);
    texture_used = calloc(desc_count, sizeof *texture_used);
    view.textures = (SDL_Texture **)calloc(desc_count, sizeof *view.textures);
    if (!descs || !texture_used || !view.textures ||
        pol_textures(pol_data, pol_size, descs, desc_count, &desc_count) != 0 ||
        pol_scene_parse_linked(pol_data, pol_size, nodes, node_count, &view.scene) != 0)
        goto done;
    view.texture_count = desc_count;
    view.raster = raster;
    if (view.scene.vertex_count > (uint32_t)INT_MAX ||
        view.scene.index_count > (uint32_t)INT_MAX ||
        (uint64_t)view.scene.vertex_count * sizeof *view.vertices > SIZE_MAX ||
        (uint64_t)view.scene.index_count * sizeof *view.indices > SIZE_MAX)
        goto done;
    view.vertices = (SDL_Vertex *)malloc((size_t)view.scene.vertex_count *
                                         sizeof *view.vertices);
    view.indices = (int *)malloc((size_t)view.scene.index_count *
                                 sizeof *view.indices);
    view.vertex_depth = malloc((size_t)view.scene.vertex_count * sizeof *view.vertex_depth);
    if (view.scene.mesh_count > SIZE_MAX / sizeof *view.depth_order)
        goto done;
    view.depth_order = (uint32_t *)malloc((size_t)view.scene.mesh_count *
                                          sizeof *view.depth_order);
    if (raster) {
        view.cpu_textures = calloc(desc_count, sizeof *view.cpu_textures);
        if (!view.cpu_textures) goto done;
    }
    if ((view.scene.vertex_count && (!view.vertices || !view.vertex_depth)) ||
        (view.scene.index_count && !view.indices) ||
        (view.scene.mesh_count && !view.depth_order))
        goto done;
    for (uint32_t i = 0; i < view.scene.index_count; ++i) {
        if (view.scene.indices[i] > (uint32_t)INT_MAX)
            goto done;
        view.indices[i] = (int)view.scene.indices[i];
    }
    for (uint32_t i = 0; i < view.scene.mesh_count; ++i) {
        const uint32_t texture = view.scene.meshes[i].texture_index;
        if (texture != POL_TEXTURE_NONE) {
            if (texture >= desc_count)
                goto done;
            texture_used[texture] = true;
        }
        uint32_t at = i;
        view.depth_order[i] = i;
        /* SDL_RenderGeometry has no depth buffer. Fighter models use Y as
         * camera depth, so draw the far (smaller Y) mesh centers first. */
        while (at > 0 &&
               view.scene.meshes[view.depth_order[at - 1u]].center[1] >
                   view.scene.meshes[view.depth_order[at]].center[1]) {
            const uint32_t swap = view.depth_order[at - 1u];
            view.depth_order[at - 1u] = view.depth_order[at];
            view.depth_order[at] = swap;
            --at;
        }
    }
    for (uint32_t i = 0; i < desc_count; ++i) {
        if (!texture_used[i])
            continue;
        const uint64_t pixel_count = (uint64_t)descs[i].width * descs[i].height;
        uint32_t *pixels;
        if (!descs[i].width || !descs[i].height || pixel_count > SIZE_MAX / 4u ||
            (uint64_t)descs[i].width * 4u > INT_MAX)
            goto done;
        pixels = (uint32_t *)malloc((size_t)pixel_count * sizeof *pixels);
        if (!pixels)
            goto done;
        if (vf3_pvr_texture_decode(tex_data, tex_size, &descs[i], pixels,
                                   (size_t)pixel_count) != 0) {
            free(pixels);
            goto done;
        }
        if (raster) {
            view.cpu_textures[i] = (vf3_fighter_texture){ pixels, descs[i].width, descs[i].height };
            continue;
        }
        view.textures[i] = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                              SDL_TEXTUREACCESS_STATIC,
                                              descs[i].width, descs[i].height);
        if (!view.textures[i] ||
            !SDL_UpdateTexture(view.textures[i], NULL, pixels,
                               (int)descs[i].width * (int)sizeof *pixels) ||
            !SDL_SetTextureBlendMode(view.textures[i], SDL_BLENDMODE_BLEND) ||
            !SDL_SetTextureScaleMode(view.textures[i], SDL_SCALEMODE_NEAREST)) {
            free(pixels);
            goto done;
        }
        free(pixels);
    }
    *out = view;
    memset(&view, 0, sizeof view);
    result = 0;
done:
    free(texture_used);
    free(descs);
    vf3_fighter_view_free(&view);
    return result;
}

int vf3_fighter_view_init_raster(SDL_Renderer *renderer,
    const void *pol_data, uint32_t pol_size, const void *tex_data, size_t tex_size,
    vf3_fighter_raster *raster, vf3_fighter_view *out)
{
    return vf3_fighter_view_init_linked(renderer, pol_data, pol_size, tex_data,
                                         tex_size, raster, NULL, 0, out);
}

int vf3_fighter_view_init(SDL_Renderer *renderer, const void *pol_data,
    uint32_t pol_size, const void *tex_data, size_t tex_size, vf3_fighter_view *out)
{
    return vf3_fighter_view_init_raster(renderer, pol_data, pol_size, tex_data,
                                         tex_size, NULL, out);
}

void vf3_fighter_raster_free(vf3_fighter_raster *raster)
{
    if (raster->texture) SDL_DestroyTexture(raster->texture);
    free(raster->pixels);
    free(raster->depth);
    free(raster->translucent);
    free(raster->shadow);
    *raster = (vf3_fighter_raster){0};
}

/* FOG_TABLE at TA 277: entry i interpolates from point i to i + 1. The table,
 * FOG_DENSITY 0x890d and FOG_COL_RAM 0xffc00040 are unchanged in every
 * opening checkpoint from TA 150 to 4150. */
float vf3_fighter_fog(float inverse_depth)
{
    static const uint8_t table[129] = {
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
    };
    const float density = (float)0x89 / 128.0f * 8192.0f;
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
    const size_t count = (size_t)raster->width * raster->height;
    if (!raster->shadow && !(raster->shadow = malloc(count)))
        return -1;
    memset(raster->shadow, 0, count);
    return 0;
}

void vf3_fighter_raster_shadow_triangle(vf3_fighter_raster *raster, const float v[3][3])
{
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
    const size_t count = (size_t)raster->width * raster->height;
    for (size_t i = 0; i < count; ++i) {
        uint8_t *mask = &raster->shadow[i];
        if (!(*mask & SHADOW_VOLUME)) continue;
        *mask = exclude ? 0 : SHADOW_AREA;
    }
}

void vf3_fighter_raster_shadow_apply(vf3_fighter_raster *raster, float factor)
{
    const size_t count = (size_t)raster->width * raster->height;
    for (size_t i = 0; i < count; ++i) {
        if (!(raster->shadow[i] & SHADOW_AREA)) continue;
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
    raster->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                         SDL_TEXTUREACCESS_STREAMING, width, height);
    if (!raster->pixels || !raster->depth || !raster->texture ||
        !SDL_SetTextureBlendMode(raster->texture, SDL_BLENDMODE_BLEND)) {
        vf3_fighter_raster_free(raster);
        return -1;
    }
    return 0;
}

void vf3_fighter_raster_clear(vf3_fighter_raster *raster)
{
    raster->translucent_count = 0;
    const size_t count = (size_t)raster->width * raster->height;
    memset(raster->pixels, 0, count * sizeof *raster->pixels);
    for (size_t i = 0; i < count; ++i) raster->depth[i] = INFINITY;
}

bool vf3_fighter_raster_present(SDL_Renderer *renderer, vf3_fighter_raster *raster)
{
    draw_translucent_triangles(raster);
    return SDL_UpdateTexture(raster->texture, NULL, raster->pixels,
                              raster->width * (int)sizeof *raster->pixels) &&
           SDL_RenderTexture(renderer, raster->texture, NULL, NULL);
}

static void draw_mesh(SDL_Renderer *renderer, vf3_fighter_view *view,
                      const PolMesh *mesh)
{
    SDL_Texture *texture = NULL;
    if ((mesh->texture_index != POL_TEXTURE_NONE &&
         mesh->texture_index >= view->texture_count) || mesh->index_count < 3u ||
        mesh->first_index > view->scene.index_count ||
        mesh->index_count > view->scene.index_count - mesh->first_index)
        return;
    if (mesh->texture_index != POL_TEXTURE_NONE)
        texture = view->textures[mesh->texture_index];
    SDL_RenderGeometry(renderer, texture,
                       view->vertices, (int)view->scene.vertex_count,
                       view->indices + mesh->first_index,
                       (int)mesh->index_count);
}

static void draw_meshes(SDL_Renderer *renderer, vf3_fighter_view *view,
                        int filter_slot, uint32_t slot_index)
{
    for (uint32_t i = 0; i < view->scene.mesh_count; ++i) {
        const uint32_t mesh_index = filter_slot ? view->depth_order[i] : i;
        const PolMesh *mesh = &view->scene.meshes[mesh_index];
        if (filter_slot && mesh->slot_index != slot_index)
            continue;
        draw_mesh(renderer, view, mesh);
    }
}

static void fighter_view_draw(SDL_Renderer *renderer, vf3_fighter_view *view,
                              const vf3_native_fighter *fighter,
                              int filter_slot, uint32_t slot_index,
                              float center_x, float ground_y, float scale,
                              const float (*matrix)[16],
                              const float *root_translation)
{
    if (!renderer || !view || !fighter || !view->vertices ||
        !view->scene.vertex_count)
        return;
    for (uint32_t i = 0; i < view->scene.vertex_count; ++i) {
        const PolMeshVertex *source = &view->scene.vertices[i];
        SDL_Vertex *target = &view->vertices[i];
        const float bob = fighter->action == VF3_NATIVE_IDLE ? 0.0f : 0.012f;
        if (matrix) {
            const float point[3] = { source->x, source->y, source->z };
            float world[3];
            vf3_native_matrix_transform_point(matrix[0], point, world);
            world[0] -= root_translation[0];
            world[1] -= root_translation[1];
            world[2] -= root_translation[2];
            target->position.x = center_x + world[0] *
                                 (float)fighter->facing * scale;
            /* The matrix has moved local POL coordinates into scene space:
             * Y is vertical and Z is depth, as in the ST01 stage projection. */
            target->position.y = ground_y -
                (world[1] * 0.9759001f + world[2] * 0.2182179f + bob) * scale;
        } else {
            target->position.x = center_x + source->x * (float)fighter->facing * scale;
            /* Fighter POL vertices use X/Z for the body plane and Y for depth. */
            target->position.y = ground_y - (source->z + bob) * scale +
                                 source->y * scale * 0.16f;
        }
        target->color.r = 1.0f;
        target->color.g = 1.0f;
        target->color.b = 1.0f;
        target->color.a = 1.0f;
        target->tex_coord.x = source->u;
        target->tex_coord.y = -source->v;
    }
    draw_meshes(renderer, view, filter_slot, slot_index);
}

void vf3_fighter_view_draw(SDL_Renderer *renderer, vf3_fighter_view *view,
                           const vf3_native_fighter *fighter,
                           float center_x, float ground_y, float scale)
{
    fighter_view_draw(renderer, view, fighter, 0, 0, center_x, ground_y, scale,
                      NULL, NULL);
}

void vf3_fighter_view_draw_model_slot(SDL_Renderer *renderer,
                                      vf3_fighter_view *view,
                                      const vf3_native_fighter *fighter,
                                      uint32_t slot_index,
                                      float center_x, float ground_y,
                                      float scale)
{
    fighter_view_draw(renderer, view, fighter, 1, slot_index,
                      center_x, ground_y, scale, NULL, NULL);
}

void vf3_fighter_view_draw_model_bone(
    SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, uint32_t slot_index,
    const float matrices[VF3_NATIVE_BONE_COUNT][VF3_NATIVE_BONE_MATRIX_FLOATS],
    uint32_t bone_index, float center_x, float ground_y, float scale)
{
    if (!matrices || bone_index >= VF3_NATIVE_BONE_COUNT)
        return;
    fighter_view_draw(renderer, view, fighter, 1, slot_index,
                      center_x, ground_y, scale, &matrices[bone_index],
                      &matrices[0][12]);
}

void vf3_fighter_view_draw_model_attachment(
    SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, uint32_t slot_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                   [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    uint32_t attachment_index, float center_x, float ground_y, float scale)
{
    if (!matrices || attachment_index >= VF3_NATIVE_ATTACHMENT_COUNT)
        return;
    fighter_view_draw(renderer, view, fighter, 1, slot_index,
                      center_x, ground_y, scale, &matrices[attachment_index],
                      &matrices[0][12]);
}

static int attachment_transform(
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    const float scene_matrix[16], uint32_t attachment_index,
    float matrix[16], float root_translation[3])
{
    float root[16];
    if (!matrices || attachment_index >= VF3_NATIVE_ATTACHMENT_COUNT)
        return -1;
    if (scene_matrix) {
        vf3_native_matrix_multiply(scene_matrix, matrices[attachment_index], matrix);
        vf3_native_matrix_multiply(scene_matrix, matrices[0], root);
        root_translation[0] = root[12];
        root_translation[1] = root[13];
        root_translation[2] = root[14];
    } else {
        memcpy(matrix, matrices[attachment_index], sizeof root);
        root_translation[0] = matrices[0][12];
        root_translation[1] = matrices[0][13];
        root_translation[2] = matrices[0][14];
    }
    return 0;
}

static void transform_attachment_point(const float matrix[16],
                                       const float root_translation[3],
                                       const float point[3],
                                       float result[3])
{
    vf3_native_matrix_transform_point(matrix, point, result);
    result[0] -= root_translation[0];
    result[1] -= root_translation[1];
    result[2] -= root_translation[2];
}

/* Draw the border of the current mesh in the adjacent attachment's frame. */
static void attach_seam_vertex(const vf3_fighter_mesh_seam *seam,
    const float target_matrix[16], const float origin[3], const float point[3],
    float world[3])
{
    const float side = seam->mirror_z ? -1.0f : 1.0f;
    for (size_t i = 0; i < seam->point_count; ++i) {
        const vf3_fighter_seam_point *edge = &seam->points[i];
        if (fabsf(point[0] - edge->source[0]) > 0.0001f ||
            fabsf(point[1] - edge->source[1]) > 0.0001f ||
            fabsf(point[2] * side - edge->source[2]) > 0.0001f)
            continue;
        const float anchor[3] = {edge->target[0], edge->target[1], edge->target[2] * side};
        transform_attachment_point(target_matrix, origin, anchor, world);
        return;
    }
}

int vf3_fighter_view_attachment_mesh_depth(
    const vf3_fighter_view *view, uint32_t mesh_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    const float scene_matrix[16], uint32_t attachment_index,
    float *out_depth)
{
    const PolMesh *mesh;
    float matrix[16], root_translation[3], point[3], world[3];
    if (!view || !out_depth || !view->scene.meshes ||
        mesh_index >= view->scene.mesh_count ||
        attachment_transform(matrices, scene_matrix, attachment_index,
                             matrix, root_translation) != 0)
        return -1;
    mesh = &view->scene.meshes[mesh_index];
    memcpy(point, mesh->center, sizeof point);
    transform_attachment_point(matrix, root_translation, point, world);

    /* Match the existing matrix-driven fighter projection: attachment rows
     * are already in the renderer's Y-up frame, with low-camera depth along
     * (0, -0.2182, 0.9759). Larger camera depth is farther away. */
    *out_depth = -0.2182179f * world[1] + 0.9759001f * world[2];
    return 0;
}

int vf3_fighter_view_queue_mesh(vf3_fighter_mesh_draw *draws,
    size_t *count, size_t capacity, vf3_fighter_view *view,
    uint32_t mesh_index, uint32_t attachment_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], const float scene_matrix[16])
{
    vf3_fighter_mesh_draw item = {view, mesh_index, attachment_index, 0};
    if (*count >= capacity || vf3_fighter_view_attachment_mesh_depth(
            view, mesh_index, matrices, scene_matrix, attachment_index, &item.depth) != 0)
        return -1;
    size_t at = *count;
    while (at > 0 && draws[at - 1u].depth < item.depth) {
        draws[at] = draws[at - 1u];
        --at;
    }
    draws[at] = item;
    ++*count;
    return 0;
}

int vf3_fighter_view_queue_links(vf3_fighter_mesh_draw *draws,
    size_t *count, size_t capacity, vf3_fighter_view *view,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], const float scene_matrix[16])
{
    for (uint32_t mesh = 0; mesh < view->scene.mesh_count; ++mesh) {
        const PolMesh *linked = &view->scene.meshes[mesh];
        if (linked->linked && vf3_fighter_view_queue_mesh(draws, count, capacity,
                view, mesh, linked->attachment, matrices, scene_matrix) != 0)
            return -1;
    }
    return 0;
}

typedef struct {
    enum { VF3_FIGHTER_PART_NONE, VF3_FIGHTER_PART_BODY, VF3_FIGHTER_PART_HEAD } source;
    uint32_t slot;
} vf3_fighter_part;

static vf3_fighter_part fighter_title_part(uint32_t body_start, unsigned attachment)
{
    static const uint8_t body_offsets[VF3_NATIVE_ATTACHMENT_COUNT] = {
        0, 0, 1, 2, 3, 0, 4, 5, 6, 0, 7, 8, 9, 10, 0, 11, 12, 0
    };
    switch (attachment) {
    case 1: return (vf3_fighter_part){VF3_FIGHTER_PART_HEAD, 3};
    case 14: return (vf3_fighter_part){VF3_FIGHTER_PART_BODY, 36};
    case 17: return (vf3_fighter_part){VF3_FIGHTER_PART_BODY, 35};
    case 5:
    case 9: return (vf3_fighter_part){VF3_FIGHTER_PART_NONE, 0};
    default:
        return (vf3_fighter_part){VF3_FIGHTER_PART_BODY, body_start + body_offsets[attachment]};
    }
}

int vf3_fighter_view_queue_title_parts(vf3_fighter_mesh_draw *draws,
    size_t *count, size_t capacity, vf3_fighter_view *body, vf3_fighter_view *head,
    uint32_t body_start, const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    const float scene_matrix[16])
{
    if (!draws || !count || !body || !head || !matrices || body_start > UINT32_MAX - 12u)
        return -1;
    for (unsigned row = 0; row < VF3_NATIVE_ATTACHMENT_COUNT; ++row) {
        const vf3_fighter_part part = fighter_title_part(body_start, row);
        if (part.source == VF3_FIGHTER_PART_NONE)
            continue;
        vf3_fighter_view *view = part.source == VF3_FIGHTER_PART_BODY ? body : head;
        const PolModel *model = NULL;
        for (uint32_t i = 0; i < view->scene.model_count; ++i) {
            if (view->scene.models[i].slot_index == part.slot) {
                model = &view->scene.models[i];
                break;
            }
        }
        if (!model || model->mesh_count == 0 || model->first_mesh > view->scene.mesh_count ||
            model->mesh_count > view->scene.mesh_count - model->first_mesh)
            return -2;
        for (uint32_t mesh = 0; mesh < model->mesh_count; ++mesh) {
            if (vf3_fighter_view_queue_mesh(draws, count, capacity, view, model->first_mesh + mesh,
                                            row, matrices, scene_matrix) != 0)
                return -3;
        }
    }
    return 0;
}

int vf3_fighter_view_draw_queued(SDL_Renderer *renderer, const vf3_fighter_mesh_draw *draws,
    size_t count, const vf3_native_fighter *fighter,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], const float scene_matrix[16],
    const vf3_fighter_mesh_seam seams[VF3_NATIVE_ATTACHMENT_COUNT],
    float center_x, float ground_y, float scale)
{
    for (size_t i = 0; i < count; ++i) {
        const vf3_fighter_mesh_draw *item = &draws[i];
        const PolMesh *mesh = &item->view->scene.meshes[item->mesh_index];
        const vf3_fighter_mesh_seam *seam = seams && item->view->raster && !mesh->linked
            ? &seams[item->attachment_index] : NULL;
        if (vf3_fighter_view_draw_attachment_mesh(renderer, item->view, fighter,
                item->mesh_index, matrices, scene_matrix, item->attachment_index,
                seam, center_x, ground_y, scale) != 0)
            return -4;
    }
    return 0;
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

static uint32_t sample_translucent_texture(const vf3_fighter_texture *texture, float u, float v)
{
    const float x = (u - floorf(u)) * texture->width - 0.5f;
    const float y = (v - floorf(v)) * texture->height - 0.5f;
    const int x0 = (int)floorf(x), y0 = (int)floorf(y);
    unsigned weights[4];
    vf3_pvr_filter_weights((unsigned)((x - x0) * 256.0f + 0.5f),
                           (unsigned)((y - y0) * 256.0f + 0.5f), weights);
    const uint32_t mask_x = texture->width - 1u, mask_y = texture->height - 1u;
    const uint32_t *top = texture->pixels + ((uint32_t)y0 & mask_y) * texture->width;
    const uint32_t *bottom = texture->pixels + ((uint32_t)(y0 + 1) & mask_y) * texture->width;
    const uint32_t left = (uint32_t)x0 & mask_x, right = (uint32_t)(x0 + 1) & mask_x;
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

static void raster_triangle(vf3_fighter_raster *raster, const vf3_fighter_texture *texture,
    bool ignore_texture_alpha, bool translucent, const SDL_Vertex *a, const SDL_Vertex *b,
    const SDL_Vertex *c, float za, float zb, float zc)
{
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
                const uint32_t tx = (uint32_t)((u - floorf(u)) * texture->width) % texture->width;
                const uint32_t ty = (uint32_t)((v - floorf(v)) * texture->height) % texture->height;
                color = translucent ? sample_translucent_texture(texture, u, v) :
                        texture->pixels[(size_t)ty * texture->width + tx];
                if (ignore_texture_alpha) color |= 0xff000000u;
                if (!(color >> 24)) continue;
            }
            const float light = (qa * a->color.r + qb * b->color.r + qc * c->color.r) * depth;
            uint32_t r = (uint32_t)((color >> 16 & 255u) * light);
            uint32_t g = (uint32_t)((color >> 8 & 255u) * light);
            uint32_t blue = (uint32_t)((color & 255u) * light);
            if (raster->fog) {
                const float fog = vf3_fighter_fog(1.0f / depth);
                r = (uint32_t)(r + ((float)VF3_FIGHTER_FOG_RED - r) * fog);
                g = (uint32_t)(g + ((float)VF3_FIGHTER_FOG_GREEN - g) * fog);
                blue = (uint32_t)(blue + ((float)VF3_FIGHTER_FOG_BLUE - blue) * fog);
            }
            if (!translucent)
                raster->depth[pixel] = depth;
            const uint32_t shaded = (color & 0xff000000u) | (r << 16) | (g << 8) | blue;
            raster->pixels[pixel] = blend_fighter_pixel(shaded, raster->pixels[pixel]);
        }
    }
}

static bool queue_translucent_triangle(vf3_fighter_raster *raster,
    const vf3_fighter_texture *texture, const SDL_Vertex *a, const SDL_Vertex *b,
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
        raster_triangle(raster, item->texture, false, true,
            &item->vertices[0], &item->vertices[1], &item->vertices[2],
            item->depth[0], item->depth[1], item->depth[2]);
    }
    raster->translucent_count = 0;
}

int vf3_fighter_view_draw_attachment_mesh(
    SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, uint32_t mesh_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    const float scene_matrix[16], uint32_t attachment_index,
    const vf3_fighter_mesh_seam *seam, float center_x, float ground_y, float scale)
{
    const PolMesh *mesh;
    float matrix[16], root_translation[3];
    if (!renderer || !view || !fighter || !view->scene.meshes ||
        !view->scene.vertices || !view->scene.indices || !view->vertices ||
        mesh_index >= view->scene.mesh_count ||
        attachment_transform(matrices, scene_matrix, attachment_index,
                             matrix, root_translation) != 0)
        return -1;

    mesh = &view->scene.meshes[mesh_index];
    if (mesh->index_count < 3u ||
        mesh->first_index > view->scene.index_count ||
        mesh->index_count > view->scene.index_count - mesh->first_index ||
        (mesh->texture_index != POL_TEXTURE_NONE &&
         mesh->texture_index >= view->texture_count))
        return -1;

    const float bob = fighter->action == VF3_NATIVE_IDLE ? 0.0f : 0.012f;
    const bool attach_seam = seam && seam->point_count;
    float link_matrices[VF3_NATIVE_ATTACHMENT_COUNT][16];
    bool link_ready[VF3_NATIVE_ATTACHMENT_COUNT] = {false};
    float seam_matrix[16];
    if (attach_seam &&
        (!seam->points || attachment_transform(matrices, scene_matrix,
            seam->target_attachment, seam_matrix, root_translation) != 0))
        return -1;
    for (uint32_t at = mesh->first_index;
         at < mesh->first_index + mesh->index_count; ++at) {
        const uint32_t vertex_index = view->scene.indices[at];
        if (vertex_index >= view->scene.vertex_count)
            return -1;
        const PolMeshVertex *source = &view->scene.vertices[vertex_index];
        SDL_Vertex *target = &view->vertices[vertex_index];
        float world[3];
        const float point[3] = { source->x, source->y, source->z };
        const float *transform = matrix;
        if (mesh->linked) {
            const uint32_t row = source->attachment;
            if (row >= VF3_NATIVE_ATTACHMENT_COUNT)
                return -1;
            if (!link_ready[row]) {
                if (attachment_transform(matrices, scene_matrix, row,
                                         link_matrices[row], root_translation) != 0)
                    return -1;
                link_ready[row] = true;
            }
            transform = link_matrices[row];
        }
        transform_attachment_point(transform, root_translation, point, world);
        if (attach_seam)
            attach_seam_vertex(seam, seam_matrix, root_translation, point, world);
        float light = 1.0f;
        if (view->raster) {
            const float normal_y = transform[1] * source->nx + transform[5] * source->ny + transform[9] * source->nz;
            const float normal_z = transform[2] * source->nx + transform[6] * source->ny + transform[10] * source->nz;
            light = 0.70f + 0.30f * fmaxf(0.0f, fminf(1.0f, 0.8f * normal_y - 0.6f * normal_z));
            float offset[3];
            const float x = world[0] * (float)fighter->facing;
            const vf3_stage_camera *camera = view->raster->camera;
            if (camera && camera->tracking) {
                for (unsigned axis = 0; axis < 3; ++axis)
                    offset[axis] = camera->view[axis] * x +
                        camera->view[4 + axis] * (world[1] + bob) +
                        camera->view[8 + axis] * world[2];
                offset[2] = -offset[2];
            } else {
                stage_view_vector(x, world[1] + bob, world[2], offset);
            }
            const float anchor_depth = view->raster->actor_depth;
            const float depth = fmaxf(stage_near,
                anchor_depth + view->raster->actor_scale * offset[2]);
            const float perspective = anchor_depth / depth;
            view->vertex_depth[vertex_index] = depth;
            /* The anchor is already projected. Scale its displacement from
             * the camera center along with the local attachment offset. */
            target->position.x = stage_center_x + (center_x - stage_center_x +
                offset[0] * scale) * perspective;
            target->position.y = stage_center_y + (ground_y - stage_center_y -
                offset[1] * scale * (stage_focal_y / stage_focal_x)) * perspective;
        } else if (scene_matrix) {
            const float camera_distance = 105.0f;
            const float depth = camera_distance - world[1] * 0.2182179f +
                                world[2] * 0.9759001f;
            const float perspective = camera_distance /
                                     (depth > 1.0f ? depth : 1.0f);
            const float camera_up = world[1] * 0.9759001f +
                                    world[2] * 0.2182179f;
            target->position.x = center_x + world[0] *
                (float)fighter->facing * scale * perspective;
            target->position.y = ground_y - (camera_up + bob) *
                                 scale * perspective;
        } else {
            target->position.x = center_x +
                                 world[0] * (float)fighter->facing * scale;
            target->position.y = ground_y -
                (world[1] * 0.9759001f + world[2] * 0.2182179f + bob) * scale;
        }
        target->color.r = light;
        target->color.g = light;
        target->color.b = light;
        target->color.a = 1.0f;
        float uv[2] = {source->u, source->v};
        if (mesh->normal_texcoord)
            pol_normal_texcoord(source, transform, 1.0f, uv);
        target->tex_coord.x = uv[0];
        target->tex_coord.y = view->raster ? uv[1] : -uv[1];
    }

    if (view->raster) {
        /* The mesh's texture/shading control word sets bit 19 for surfaces
         * that use the texture's RGB channels independently of its alpha. */
        const bool ignore_texture_alpha = (mesh->flags & (1u << 19)) != 0;
        const vf3_fighter_texture *texture = mesh->texture_index == POL_TEXTURE_NONE
            ? NULL : &view->cpu_textures[mesh->texture_index];
        /* 0x94002440 is the bilinear source-alpha material used by the hair. */
        const bool translucent = texture && (mesh->flags & ~63u) == POL_MATERIAL_ALPHA_BILINEAR;
        for (uint32_t i = 0; i + 2 < mesh->index_count; i += 3) {
            const uint32_t *triangle = view->scene.indices + mesh->first_index + i;
            const uint32_t a = triangle[0], b = triangle[1], c = triangle[2];
            if (translucent) {
                const unsigned cull = view->scene.triangle_cull ?
                    view->scene.triangle_cull[(mesh->first_index + i) / 3u] : 0;
                const SDL_FPoint end = view->vertices[c].position;
                const float area = triangle_edge(view->vertices[a].position,
                                                 view->vertices[b].position, end.x, end.y);
                if ((cull == 2 && area < 0.0f) || (cull == 3 && area > 0.0f))
                    continue;
                if (!queue_translucent_triangle(view->raster, texture, &view->vertices[a],
                        &view->vertices[b], &view->vertices[c],
                        view->vertex_depth[a], view->vertex_depth[b], view->vertex_depth[c]))
                    return -2;
            } else {
                raster_triangle(view->raster, texture, ignore_texture_alpha, false,
                    &view->vertices[a], &view->vertices[b], &view->vertices[c],
                    view->vertex_depth[a], view->vertex_depth[b], view->vertex_depth[c]);
            }
        }
        return 0;
    }

    SDL_Texture *texture = mesh->texture_index == POL_TEXTURE_NONE
        ? NULL : view->textures[mesh->texture_index];
    if (!SDL_RenderGeometry(renderer, texture, view->vertices,
                            (int)view->scene.vertex_count,
                            view->indices + mesh->first_index,
                            (int)mesh->index_count))
        return -2;
    return 0;
}

void vf3_fighter_view_draw_model_attachment_scene(
    SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, uint32_t slot_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                   [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    const float scene_matrix[VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    uint32_t attachment_index, float center_x, float ground_y, float scale)
{
    float matrix[16], root[16];
    if (!matrices || !scene_matrix || attachment_index >= VF3_NATIVE_ATTACHMENT_COUNT)
        return;
    vf3_native_matrix_multiply(scene_matrix, matrices[attachment_index], matrix);
    vf3_native_matrix_multiply(scene_matrix, matrices[0], root);
    fighter_view_draw(renderer, view, fighter, 1, slot_index,
                      center_x, ground_y, scale, &matrix, &root[12]);
}

static float camera_ground_height(const void *terrain, float x, float z)
{
    return vf3_stage_height(terrain, x, z);
}

static void track_channel(vf3_camera_motion *channel, const float input[3],
    const vf3_camera_motion_parameters *parameters, bool reset)
{
    if (reset) {
        *channel = (vf3_camera_motion){0};
        memcpy(channel->position, input, sizeof channel->position);
    } else {
        vf3_native_camera_motion(channel, input, parameters, 0);
    }
}

vf3_stage_camera vf3_stage_camera_track(vf3_stage_camera camera,
    const vf3_stage_heightmap *terrain, const float anchors[2][3],
    const uint8_t kinds[2], bool snap)
{
    vf3_camera_motion_parameters anchor_motion = {0, .32f, .8f, .128f, .24f, .96f};
    const bool reset = snap || !camera.tracking;
    if (reset) {
        camera.filter = (vf3_camera_filter){ .lens = 8530u, .lens_ticks = 31 };
        camera.profile = vf3_native_camera_normal_profile();
        camera.profile_style = 0;
    }
    vf3_camera_framing framing = { .actor_kind = {kinds[0], kinds[1]}, .stage = terrain->stage,
                                   .follow_both = true, .reset = reset };
    for (unsigned i = 0; i < 2; ++i) {
        framing.anchor[i][0] = anchors[i][0];
        framing.anchor[i][1] = anchors[i][1];
        framing.anchor[i][2] = anchors[i][2];
        anchor_motion.radius = camera.profile.anchor_radius[i];
        track_channel(&camera.anchors[i], framing.anchor[i], &anchor_motion, reset);
        memcpy(framing.filtered_anchor[i], camera.anchors[i].position,
               sizeof framing.filtered_anchor[i]);
    }
    const bool initializing_lens = camera.filter.lens_ticks > 0;
    vf3_native_camera_orbit(&camera.orbit, framing.anchor,
        initializing_lens ? camera.eye.position : camera.filter.eye,
        initializing_lens ? camera.target.position : camera.filter.target, reset, &camera.profile);
    framing.yaw = camera.orbit.yaw;
    framing.reverse_orbit = camera.orbit.reverse;
    float eye[3], target[3];
    vf3_native_camera_frame(&framing, &camera.filter,
                                &camera.profile,
                                camera_ground_height, terrain, eye, target);
    /* The standalone combat loop is the regular two-actor view. Retail
     * applies the profile after framing and before advancing these channels. */
    const vf3_camera_profile_actor actors[2] = {{0}};
    vf3_native_camera_adjust_profile(&camera.profile, framing.stage, 0, 4u, actors, 0,
                                     &camera.profile_style, .064f);
    const vf3_camera_motion_parameters eye_motion =
        {camera.profile.eye_radius, .32f, .88f, .128f, .24f, .96f};
    const vf3_camera_motion_parameters target_motion =
        {camera.profile.target_radius, .32f, .72f, .128f, .24f, .96f};
    track_channel(&camera.eye, eye, &eye_motion, reset);
    track_channel(&camera.target, target, &target_motion, reset);
    vf3_camera_goal goal = {
        .eye_gain = {-0.049999997f, 0.119999997f, 0.079999998f},
        .target_gain = {-0.099999994f, 0.159999996f, 0.119999997f},
        .lens_floor = 28.0f,
        .lens_limit = 200.0f,
        .lens_offset = 0.61746573f,
        .lens_width = 21.956041f,
        .lens_distance = 50.0f,
        .snap = reset
    };
    memcpy(goal.eye, camera.eye.position, sizeof goal.eye);
    memcpy(goal.target, camera.target.position, sizeof goal.target);
    vf3_native_camera_filter(&camera.filter, &goal);
    stage_camera_prepare(&camera);
    camera.tracking = true;
    return camera;
}

vf3_stage_camera vf3_stage_camera_blend(vf3_stage_camera previous,
    vf3_stage_camera current, float alpha)
{
    for (unsigned i = 0; i < 3; ++i)
        current.filter.eye[i] = previous.filter.eye[i] +
            alpha * (current.filter.eye[i] - previous.filter.eye[i]);
    const int16_t turn = (int16_t)(current.filter.yaw - previous.filter.yaw);
    current.filter.yaw = (int16_t)(previous.filter.yaw + lroundf(alpha * turn));
    current.filter.pitch = (int16_t)lroundf(previous.filter.pitch +
        alpha * (current.filter.pitch - previous.filter.pitch));
    current.filter.lens = (uint16_t)lroundf(previous.filter.lens +
        alpha * (current.filter.lens - previous.filter.lens));
    stage_camera_prepare(&current);
    return current;
}

vf3_stage_projection vf3_stage_project(const vf3_stage_camera *camera,
                                        float x, float y, float z)
{
    float view[3];
    if (camera->tracking) {
        const float point[3] = {x, y, z};
        vf3_native_matrix_transform_point(camera->view, point, view);
        view[2] = -view[2];
    } else {
        stage_view_vector(x - camera->x, y - camera->y, z - camera->z, view);
        view[0] -= 0.0338732f;
        view[1] -= 1.3834645f;
        view[2] += camera->depth;
    }
    const float depth = view[2];
    const float lens_scale = camera->tracking ? camera->lens_scale : 1.0f;
    const float inverse_depth = lens_scale / fmaxf(depth, stage_near);
    const float scale = stage_focal_x * inverse_depth;
    return (vf3_stage_projection){
        stage_center_x + view[0] * scale,
        stage_center_y - view[1] * stage_focal_y * inverse_depth,
        scale, depth
    };
}

enum { HEIGHTMAP_SIDE = 128, HEIGHTMAP_BYTES = HEIGHTMAP_SIDE * HEIGHTMAP_SIDE * 4 };

static uint32_t heightmap_word(const uint8_t *bytes)
{
    uint32_t word;
    memcpy(&word, bytes, sizeof word);
    return SDL_Swap32LE(word);
}

bool vf3_stage_heightmap_open(vf3_stage_heightmap *map, uint8_t stage,
                              const void *data, size_t size)
{
    const uint8_t *bytes = data;
    *map = (vf3_stage_heightmap){0};
    if (!bytes || size < 0x18 || heightmap_word(bytes) != 0x18)
        return false;
    const uint32_t offset = heightmap_word(bytes + 4);
    if (offset < 0x18 || (offset & 3u) || offset > size || size - offset < HEIGHTMAP_BYTES)
        return false;
    map->samples = bytes + offset;
    map->stage = stage;
    return true;
}

static float heightmap_sample(const vf3_stage_heightmap *map, unsigned index)
{
    /* ST0C fixups made by the CLI loader at 0x8C068C36. */
    if (map->stage == 0x0cu) {
        if (index == 0x288cu / 4u)
            return 8.68574905f;
        if (index == 0xd08cu / 4u)
            return 9.70499992f;
    }
    const uint32_t word = heightmap_word(map->samples + 4u * index);
    float height;
    memcpy(&height, &word, sizeof height);
    return height;
}

float vf3_stage_height(const vf3_stage_heightmap *map, float x, float z)
{
    if (map->stage == 0x0bu && map->platforms)
        return vf3_st0b_terrain_height(map->samples, map->platforms, x, z);
    /* The stage transform at 0x8C068D54 precedes the common grid path. */
    x = vf3_native_terrain_axis(map->stage, x);
    z = vf3_native_terrain_axis(map->stage, z);
    const float gx = fmaf(5.0f, fminf(12.0f, fmaxf(-12.0f, x)), 64.0f);
    const float gz = fmaf(5.0f, fminf(12.0f, fmaxf(-12.0f, z)), 64.0f);
    const unsigned ix = (unsigned)gx, iz = (unsigned)gz;
    const float u = gx - (float)ix, v = gz - (float)iz;
    const unsigned index = iz * HEIGHTMAP_SIDE + ix;
    const float a = heightmap_sample(map, index) * (1.0f - u) * (1.0f - v);
    const float b = heightmap_sample(map, index + 1) * u * (1.0f - v);
    const float c = heightmap_sample(map, index + HEIGHTMAP_SIDE) * (1.0f - u);
    const float d = heightmap_sample(map, index + HEIGHTMAP_SIDE + 1) * u;
    return fmaf(v, c, a) + fmaf(v, d, b);
}

bool vf3_stage_title_position(const vf3_stage_heightmap *terrain,
    const vf3_title_placement *placement, float position[3])
{
    if (!terrain || terrain->stage != 0x0cu || !terrain->samples ||
        !placement || placement->costume == 0xffu || !position)
        return false;

    /* ST0C's descriptor at 0x0c110e88 has zero placement offset and rotation.
     * 0x0c0670a8 negates Z for actor space. The terrain call uses the
     * original Z and replaces the authored Y for the title costumes. */
    const float x = placement->position[0], z = placement->position[2];
    const int rounding = fegetround();
    fesetround(FE_TOWARDZERO);
    const float y = vf3_stage_height(terrain, x, z);
    fesetround(rounding);
    position[0] = x;
    position[1] = y;
    position[2] = -z;
    return true;
}

void vf3_stage_fighter_position(const vf3_stage_heightmap *terrain,
    const vf3_native_fighter *fighter, float position[3])
{
    const float x = (fighter->x - 0.5f) * VF3_NATIVE_RING_SCENE_WIDTH;
    const float z = (0.5f - fighter->depth) * VF3_NATIVE_RING_SCENE_DEPTH;
    position[0] = x;
    position[1] = vf3_stage_height(terrain, x, z);
    position[2] = z;
}

static SDL_Vertex near_plane_vertex(SDL_Vertex a, float da, SDL_Vertex b, float db)
{
    const float t = (stage_near - da) / (db - da);
    const float wa = (1.0f - t) * fmaxf(da, stage_near) / stage_near;
    const float wb = t * fmaxf(db, stage_near) / stage_near;
    const float light = a.color.r + t * (b.color.r - a.color.r);
    return (SDL_Vertex){
        .position = {
            stage_center_x + (a.position.x - stage_center_x) * wa +
                             (b.position.x - stage_center_x) * wb,
            stage_center_y + (a.position.y - stage_center_y) * wa +
                             (b.position.y - stage_center_y) * wb
        },
        .color = {light, light, light, 1.0f},
        .tex_coord = {
            a.tex_coord.x + t * (b.tex_coord.x - a.tex_coord.x),
            a.tex_coord.y + t * (b.tex_coord.y - a.tex_coord.y)
        }
    };
}

static void draw_stage_mesh(SDL_Renderer *renderer, vf3_fighter_view *view,
                            const PolMesh *mesh)
{
    const bool textured = mesh->texture_index != POL_TEXTURE_NONE;
    SDL_Texture *texture = !textured || view->raster
        ? NULL : view->textures[mesh->texture_index];
    const vf3_fighter_texture *cpu_texture = textured && view->raster
        ? &view->cpu_textures[mesh->texture_index] : NULL;
    const bool ignore_texture_alpha = (mesh->flags & (1u << 19)) != 0;
    int visible[768];
    int count = 0;
    for (uint32_t i = 0; i + 2 < mesh->index_count; i += 3) {
        const int *triangle = view->indices + mesh->first_index + i;
        float depth[3];
        unsigned front = 0;
        for (unsigned j = 0; j < 3; ++j) {
            depth[j] = view->vertex_depth[triangle[j]];
            front += depth[j] >= stage_near;
        }
        if (front == 3) {
            if (view->raster) {
                raster_triangle(view->raster, cpu_texture, ignore_texture_alpha, false,
                    &view->vertices[triangle[0]], &view->vertices[triangle[1]],
                    &view->vertices[triangle[2]], depth[0], depth[1], depth[2]);
                continue;
            }
            for (unsigned j = 0; j < 3; ++j)
                visible[count++] = triangle[j];
            if (count == (int)SDL_arraysize(visible)) {
                SDL_RenderGeometry(renderer, texture, view->vertices,
                    (int)view->scene.vertex_count, visible, count);
                count = 0;
            }
        } else if (front) {
            SDL_Vertex clipped[4];
            float clipped_depth[4];
            int vertices = 0;
            for (unsigned a = 0, b = 2; a < 3; b = a++) {
                const bool keep_a = depth[a] >= stage_near;
                const bool keep_b = depth[b] >= stage_near;
                if (keep_a != keep_b) {
                    clipped_depth[vertices] = stage_near;
                    clipped[vertices++] = near_plane_vertex(view->vertices[triangle[b]],
                        depth[b], view->vertices[triangle[a]], depth[a]);
                }
                if (keep_a) {
                    clipped_depth[vertices] = depth[a];
                    clipped[vertices++] = view->vertices[triangle[a]];
                }
            }
            if (view->raster) {
                for (int v = 1; v + 1 < vertices; ++v)
                    raster_triangle(view->raster, cpu_texture, ignore_texture_alpha, false,
                        &clipped[0], &clipped[v], &clipped[v + 1],
                        clipped_depth[0], clipped_depth[v], clipped_depth[v + 1]);
            } else {
                static const int fan[] = {0, 1, 2, 0, 2, 3};
                SDL_RenderGeometry(renderer, texture, clipped, vertices, fan,
                                   3 * (vertices - 2));
            }
        }
    }
    if (count)
        SDL_RenderGeometry(renderer, texture, view->vertices,
                           (int)view->scene.vertex_count, visible, count);
}

static void project_stage_vertex(vf3_fighter_view *view, uint32_t index,
                                 const vf3_stage_camera *camera, const float matrix[16])
{
    const PolMeshVertex *source = &view->scene.vertices[index];
    const float local[3] = {source->x, source->y, source->z};
    float world[3] = {source->x, source->y, source->z};
    if (matrix)
        vf3_native_matrix_transform_point(matrix, local, world);
    const vf3_stage_projection point = vf3_stage_project(camera, world[0], world[1], world[2]);
    SDL_Vertex *target = &view->vertices[index];
    target->position.x = point.x;
    target->position.y = point.y;
    view->vertex_depth[index] = point.depth;
    const float ambient = 0.85f + 0.15f * fmaxf(0.0f, fminf(1.0f, source->ny));
    target->color = (SDL_FColor){ambient, ambient, ambient, 1.0f};
    target->tex_coord = (SDL_FPoint){source->u, source->v};
}

bool vf3_stage_view_draw_model(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, uint32_t slot, const float region_matrix[16])
{
    if (!renderer || !view || !view->vertices || !view->vertex_depth || !camera ||
        !region_matrix)
        return false;
    const PolModel *model = NULL;
    for (uint32_t i = 0; i < view->scene.model_count; ++i) {
        if (view->scene.models[i].slot_index == slot) {
            model = &view->scene.models[i];
            break;
        }
    }
    if (!model)
        return false;

    float draw_matrix[16];
    memcpy(draw_matrix, region_matrix, sizeof draw_matrix);
    /* 0x0C088178 negates only the translation Z of the region matrix. */
    draw_matrix[14] = -draw_matrix[14];
    for (uint32_t i = 0; i < model->mesh_count; ++i) {
        const PolMesh *mesh = &view->scene.meshes[model->first_mesh + i];
        /* POL references may share a vertex across slots. Project it with
         * this model's matrix before submitting the mesh that uses it. */
        for (uint32_t j = 0; j < mesh->index_count; ++j)
            project_stage_vertex(view, view->scene.indices[mesh->first_index + j],
                                 camera, draw_matrix);
        draw_stage_mesh(renderer, view, mesh);
    }
    return true;
}

void vf3_stage_view_draw(SDL_Renderer *renderer, vf3_fighter_view *view,
                         vf3_stage_camera camera)
{
    if (!renderer || !view || !view->vertices || !view->vertex_depth ||
        !view->scene.vertex_count)
        return;
    for (uint32_t i = 0; i < view->scene.vertex_count; ++i)
        project_stage_vertex(view, i, &camera, NULL);
    /* Render the raised arena over scenery that extends beneath it. */
    for (uint32_t i = 0; i < view->scene.mesh_count; ++i)
        if (view->scene.meshes[i].slot_index != 0)
            draw_stage_mesh(renderer, view, &view->scene.meshes[i]);
    for (uint32_t i = 0; i < view->scene.mesh_count; ++i)
        if (view->scene.meshes[i].slot_index == 0)
            draw_stage_mesh(renderer, view, &view->scene.meshes[i]);
}
