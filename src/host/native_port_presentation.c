/* Intro logo and stage sky presentation. */
#include "native_port_presentation.h"
#include "pol.h"
#include "pvr_texture.h"
#include <stdlib.h>
#include <string.h>
#define WIDTH 960
#define HEIGHT 540
SDL_Texture *vf3_port_load_stage_sky(SDL_Renderer *renderer, const uint8_t *data, size_t size)
{
    /* Both captured sky packages use 1024x1024 RGB565 VQ pages. */
    const PolTextureDesc desc = { .width = 1024, .height = 1024, .raw_flags = 0x301 };
    const size_t count = (size_t)desc.width * desc.height;
    uint32_t *pixels = malloc(count * sizeof(*pixels));
    if (!pixels)
        return NULL;
    SDL_Texture *texture = NULL;
    if (vf3_pvr_texture_decode(data, size, &desc, pixels, count) == 0) {
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                    SDL_TEXTUREACCESS_STATIC, desc.width, desc.height);
        if (texture &&
            (!SDL_UpdateTexture(texture, NULL, pixels, desc.width * sizeof(*pixels)) ||
             !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE) ||
             !SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR))) {
            SDL_DestroyTexture(texture);
            texture = NULL;
        }
    } else {
        SDL_SetError("invalid stage sky texture");
    }
    free(pixels);
    return texture;
}

bool vf3_port_load_title_stage(SDL_Renderer *renderer, const vf3_asset_pack *pack,
    vf3_fighter_raster *raster, vf3_fighter_view *arena, vf3_fighter_view *environment,
    SDL_Texture **sky)
{
    static const char *const names[] = {"ST0C.POL", "ST0C.TEX", "ST0C_E.POL", "ST0C_E.TEX", "CP_SKY09.BIN"};
    loaded_asset assets[SDL_arraysize(names)] = {{0}};
    bool loaded = false;
    for (size_t i = 0; i < SDL_arraysize(names); ++i) {
        if (vf3_port_asset_load(pack, names[i], &assets[i]) != 0)
            goto done;
    }
    if (assets[0].size > UINT32_MAX || assets[2].size > UINT32_MAX ||
        assets[4].size != 2048u + 1024u * 1024u / 4u ||
        vf3_fighter_view_init_raster(renderer, assets[0].data, (uint32_t)assets[0].size,
                                     assets[1].data, assets[1].size, raster, arena) != 0 ||
        vf3_fighter_view_init_raster(renderer, assets[2].data, (uint32_t)assets[2].size,
                                     assets[3].data, assets[3].size, raster, environment) != 0)
        goto done;
    arena->shadow_receivers = VF3_ST0C_SHADOW_RECEIVERS;
    *sky = vf3_port_load_stage_sky(renderer, assets[4].data, assets[4].size);
    loaded = *sky != NULL;
done:
    vf3_port_assets_release(assets, SDL_arraysize(assets));
    return loaded;
}

static SDL_Texture *load_opening_logo(SDL_Renderer *renderer, const vf3_asset_pack *pack)
{
    enum { SIDE = 512, PIXELS = SIDE * SIDE };
    const PolTextureDesc desc = { .width = SIDE, .height = SIDE, .raw_flags = 0x100 };
    uint8_t *asset = malloc(PIXELS * 2u);
    uint32_t *pixels = malloc(PIXELS * sizeof *pixels);
    SDL_Texture *logo = NULL;
    size_t size = 0;
    if (asset && pixels &&
        vf3_asset_pack_read(pack, "CP_LOGO.BIN", asset, PIXELS * 2u, &size) == 0 &&
        size == PIXELS * 2u &&
        vf3_pvr_texture_decode(asset, size, &desc, pixels, PIXELS) == 0) {
        logo = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, SIDE, SIDE);
        if (logo && (!SDL_UpdateTexture(logo, NULL, pixels, SIDE * (int)sizeof *pixels) ||
                     !SDL_SetTextureBlendMode(logo, SDL_BLENDMODE_BLEND) ||
                     !SDL_SetTextureScaleMode(logo, SDL_SCALEMODE_LINEAR))) {
            SDL_DestroyTexture(logo);
            logo = NULL;
        }
    }
    free(pixels);
    free(asset);
    return logo;
}

/* The retail title submits the CP_LOGO sprite for 128 NTSC fields. The
 * texture coordinates and vertex positions come from TA frame 24. */
int vf3_port_play_opening_logo(SDL_Renderer *renderer, const vf3_asset_pack *pack)
{
    SDL_Texture *logo = load_opening_logo(renderer, pack);
    if (!logo) return -1;
    if (!SDL_SetRenderLogicalPresentation(renderer, 640, 476, SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
        SDL_DestroyTexture(logo);
        return -1;
    }
    const float left = 0.0000019669532776f;
    const float right = 0.96875f;
    const float top = 0.99609375f, bottom = 0.25f;
    SDL_Vertex vertices[] = {
        {{0, 8},           {1, 1, 1, 1}, {left, top}},
        {{639.84375f, 8},  {1, 1, 1, 1}, {right, top}},
        {{0, 486.75f},     {1, 1, 1, 1}, {left, bottom}},
        {{639.84375f, 486.75f}, {1, 1, 1, 1}, {right, bottom}},
    };
    const int indices[] = {0, 1, 2, 1, 3, 2};
    const uint64_t start = SDL_GetTicksNS();
    const uint64_t field_ns = 16683350u;
    unsigned shown = 128u;
    int result = 0;
    for (;;) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT ||
                (ev.type == SDL_EVENT_KEY_DOWN && ev.key.scancode == SDL_SCANCODE_ESCAPE)) {
                result = 1;
                goto done;
            }
        }
        const unsigned field = (unsigned)((SDL_GetTicksNS() - start) / field_ns);
        if (field >= 128u) break;
        if (field != shown) {
            const float alpha = (float)SDL_min(255u, 5u + 8u * (field / 2u)) / 255.0f;
            for (unsigned i = 0; i < SDL_arraysize(vertices); ++i)
                vertices[i].color.a = alpha;
            if (!SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255) ||
                !SDL_RenderClear(renderer) ||
                !SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255) ||
                !SDL_RenderFillRect(renderer, NULL) ||
                !SDL_RenderGeometry(renderer, logo, vertices, SDL_arraysize(vertices),
                                    indices, SDL_arraysize(indices)) ||
                !SDL_RenderPresent(renderer)) {
                result = -1;
                break;
            }
            shown = field;
        }
        SDL_Delay(1);
    }
done:
    SDL_DestroyTexture(logo);
    return result;
}

static void draw_sky_sprite(SDL_Renderer *renderer, SDL_Texture *texture,
                            vf3_stage_sky_sprite sprite, float fog, uint32_t tint)
{
    const float scale = HEIGHT / 480.0f;
    const float x = (WIDTH - 640.0f * scale) * 0.5f + sprite.x * scale;
    const float y = sprite.y * scale;
    const float width = sprite.width * scale;
    const float height = sprite.height * scale;
    const float left = SDL_max(0.0f, x), right = SDL_min((float)WIDTH, x + width);
    const float top = SDL_max(0.0f, y), bottom = SDL_min((float)HEIGHT, y + height);
    if (left >= right || top >= bottom)
        return;
    const float u_origin = 9.83476639e-7f;
    const float u_per_pixel = (sprite.u_end - u_origin) / width;
    const float v_per_pixel = (sprite.v_end - sprite.v_start) / height;
    const float u_start = u_origin + (left - x) * u_per_pixel;
    const float u_end = u_origin + (right - x) * u_per_pixel;
    const float v_start = sprite.v_start + (top - y) * v_per_pixel;
    const float v_end = sprite.v_start + (bottom - y) * v_per_pixel;
    const SDL_Vertex vertices[] = {
        {{left, top},     {1, 1, 1, 1}, {u_start, v_start}},
        {{right, top},    {1, 1, 1, 1}, {u_end,   v_start}},
        {{right, bottom}, {1, 1, 1, 1}, {u_end,   v_end}},
        {{left, bottom},  {1, 1, 1, 1}, {u_start, v_end}},
    };
    const int indices[] = {0, 1, 2, 0, 2, 3};
    SDL_SetTextureScaleMode(texture, sprite.nearest ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
    SDL_RenderGeometry(renderer, texture, vertices, SDL_arraysize(vertices),
                       indices, SDL_arraysize(indices));
    if (fog > 0.0f) {
        /* A constant-depth sprite blends toward the fog colour by one factor. */
        SDL_Vertex veil[SDL_arraysize(vertices)];
        memcpy(veil, vertices, sizeof veil);
        for (size_t i = 0; i < SDL_arraysize(veil); ++i)
            veil[i].color = (SDL_FColor){(tint >> 16 & 255u) / 255.0f,
                (tint >> 8 & 255u) / 255.0f, (tint & 255u) / 255.0f, fog};
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_RenderGeometry(renderer, NULL, veil, SDL_arraysize(veil),
                           indices, SDL_arraysize(indices));
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }
}

void vf3_port_draw_stage_sky(SDL_Renderer *renderer, SDL_Texture *const textures[2],
    const vf3_camera_filter *camera, uint8_t stage, uint64_t tick, float fog, uint32_t tint)
{
    vf3_stage_sky_sprite sprites[VF3_STAGE_SKY_MAX_SPRITES];
    const float left_edge = (640.0f - WIDTH * 480.0f / HEIGHT) * 0.5f;
    const size_t count = vf3_stage_sky(stage, camera, left_edge, 640.0f - left_edge, sprites);
    /* Continue the first tile into the SDL view's extra left margin. */
    for (size_t i = 0; i < count; ++i) {
        SDL_Texture *texture = textures[sprites[i].texture_page];
        if (stage == 0x0d && i + 2 >= count) {
            /* The second ST0D tile wraps by the full width (0x8C0C5A00). */
            sprites[i].x = sprites[count - 2].x + (i + 1 == count ? sprites[i].width : 0.0f);
            vf3_stage_sky_sprite rows[VF3_ST0D_SKY_ROWS];
            const size_t row_count = vf3_stage_st0d_sky_rows(sprites[i], tick, rows);
            for (size_t row = 0; row < row_count; ++row) {
                if (i + 2 == count && rows[row].x > left_edge) {
                    vf3_stage_sky_sprite extra = rows[row];
                    extra.x -= extra.width;
                    draw_sky_sprite(renderer, texture, extra, fog, tint);
                }
                draw_sky_sprite(renderer, texture, rows[row], fog, tint);
            }
            continue;
        }
        if ((!sprites[i].nearest && stage == 1) || (stage != 1 && i + 1 != count &&
            sprites[i].x > left_edge)) {
            vf3_stage_sky_sprite extra = sprites[i];
            extra.x -= extra.width;
            draw_sky_sprite(renderer, texture, extra, fog, tint);
        }
        draw_sky_sprite(renderer, texture, sprites[i], fog, tint);
    }
}

