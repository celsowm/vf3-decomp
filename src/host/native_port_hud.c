#include "native_port_hud.h"
#include "pvr_texture.h"

#include <stdlib.h>

enum { ATLAS_SIDE = 512, FONT_SIDE = 256, LIFE_SEGMENTS = 25 };

static SDL_Texture *load_atlas(SDL_Renderer *renderer, const void *data, size_t size,
                               PolTextureDesc desc, SDL_ScaleMode scale)
{
    const size_t count = (size_t)desc.width * desc.height;
    uint32_t *pixels = malloc(count * sizeof *pixels);
    if (!pixels)
        return NULL;
    SDL_Texture *atlas = NULL;
    if (vf3_pvr_texture_decode(data, size, &desc, pixels, count) == 0) {
        atlas = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                  SDL_TEXTUREACCESS_STATIC, desc.width, desc.height);
        if (atlas &&
            (!SDL_UpdateTexture(atlas, NULL, pixels, desc.width * (int)sizeof *pixels) ||
             !SDL_SetTextureBlendMode(atlas, SDL_BLENDMODE_BLEND) ||
             !SDL_SetTextureScaleMode(atlas, scale))) {
            SDL_DestroyTexture(atlas);
            atlas = NULL;
        }
    }
    free(pixels);
    return atlas;
}

SDL_Texture *vf3_port_hud_load(SDL_Renderer *renderer, const void *data, size_t size,
                              bool digits)
{
    const uint16_t side = digits ? FONT_SIDE : ATLAS_SIDE;
    /* Texture 5 is CP_GM_J. Texture 3 starts at CP_ASC+0x48000. */
    const PolTextureDesc desc = { .width = side, .height = side, .raw_flags = 0x100,
                                  .data_offset = digits ? 0x48000u : 0 };
    return load_atlas(renderer, data, size, desc, SDL_SCALEMODE_NEAREST);
}

SDL_Texture *vf3_port_title_credits_load(SDL_Renderer *renderer, const void *data, size_t size)
{
    const PolTextureDesc desc = { .width = 1024, .height = 64, .raw_flags = 0x100,
                                  .data_offset = 0x28000u };
    return load_atlas(renderer, data, size, desc, SDL_SCALEMODE_LINEAR);
}

static bool title_sprite(SDL_Renderer *renderer, SDL_Texture *atlas, float scale, float origin,
                         SDL_FRect bounds, SDL_FRect uv)
{
    const float x0 = origin + bounds.x * scale;
    const float x1 = x0 + bounds.w * scale;
    const float y0 = bounds.y * scale;
    const float y1 = y0 + bounds.h * scale;
    const SDL_Vertex vertices[] = {
        {{x0, y0}, {1, 1, 1, 1}, {uv.x, uv.y}},
        {{x1, y0}, {1, 1, 1, 1}, {uv.x + uv.w, uv.y}},
        {{x0, y1}, {1, 1, 1, 1}, {uv.x, uv.y + uv.h}},
        {{x1, y1}, {1, 1, 1, 1}, {uv.x + uv.w, uv.y + uv.h}},
    };
    const int indices[] = {0, 1, 2, 1, 3, 2};
    return SDL_RenderGeometry(renderer, atlas, vertices, 4, indices, 6);
}

bool vf3_port_title_overlay(SDL_Renderer *renderer, SDL_Texture *atlas, SDL_Texture *wordmark,
                            SDL_Texture *credits, uint64_t tick, int width, int height)
{
    const float scale = (float)height / 480.0f;
    const float left = ((float)width - 640.0f * scale) * 0.5f;
    /* The TA 220 title sprites use bilinear filtering and vertically descending V.
     * During the 3D title sequence the reference submits 24 on and 8 off
     * at one TA list per three NTSC fields. */
    const bool ok = SDL_SetTextureScaleMode(atlas, SDL_SCALEMODE_LINEAR) &&
        SDL_SetTextureScaleMode(wordmark, SDL_SCALEMODE_LINEAR) &&
        ((tick / 3u) % 32u >= 24u || title_sprite(renderer, atlas, scale, left,
            (SDL_FRect){206.399979f, 397.999969f, 237.35997f, 28.75f},
            (SDL_FRect){0.15625f, 0.375f, 0.359375f, -0.046875f})) &&
        title_sprite(renderer, credits, scale, left,
            (SDL_FRect){10.319999f, 427.999969f, 175.439965f, 28.75f},
            (SDL_FRect){0.296875f, 0.625f, 0.1328125f, -0.369140625f}) &&
        title_sprite(renderer, wordmark, scale, left,
            (SDL_FRect){454.079956f, 367.999969f, 165.119934f, 88.75f},
            (SDL_FRect){0.03125f, 0.46875f, 0.5f, -0.2802734375f});
    const bool atlas_restored = SDL_SetTextureScaleMode(atlas, SDL_SCALEMODE_NEAREST);
    const bool wordmark_restored = SDL_SetTextureScaleMode(wordmark, SDL_SCALEMODE_NEAREST);
    return ok && atlas_restored && wordmark_restored;
}

typedef struct {
    SDL_Renderer *renderer;
    SDL_Texture *atlas;
    float left, sx, sy, top;
    float side;
} hud_view;

static void tile(const hud_view *hud, float x, float y, SDL_FRect cell)
{
    const SDL_FRect source = {cell.x, hud->side - cell.y - cell.h, cell.w, cell.h};
    const SDL_FRect dest = {hud->left + x * hud->sx, hud->top + y * hud->sy,
                           cell.w * hud->sx, cell.h * hud->sy};
    SDL_RenderTextureRotated(hud->renderer, hud->atlas, &source, &dest, 0,
                             NULL, SDL_FLIP_VERTICAL);
}

/* 0x8C080CDC passes two 26-cell cursors to 0x8C0C2260. The edge tile
 * faces the center and its neighbors are eight logical pixels apart. */
static void life(const hud_view *hud, int health, bool right)
{
    const int current = SDL_clamp(health, 0, 100);
    const int units = SDL_max(current != 0, 8 * LIFE_SEGMENTS * current / 100);
    const int direction = right ? 8 : -8;
    const int edge = right ? 280 : 208;
    const int cell_y = right ? 384 : 360;
    for (int i = 0; i < LIFE_SEGMENTS; ++i) {
        const int remaining = units - 8 * i;
        const int column = remaining < -1 ? 11 : remaining == -1 ? 10 :
                           remaining == 9 ? 12 : remaining > 9 ? 13 : remaining + 1;
        tile(hud, (float)(edge + i * direction), 32.0f,
             (SDL_FRect){(float)((right ? 14 - column : column) * 8),
                         (float)cell_y, 8, 24});
    }
    tile(hud, (float)(edge + LIFE_SEGMENTS * direction), 32.0f,
         (SDL_FRect){right ? 112.0f : 0.0f, (float)cell_y, 8, 24});
}

static void rounds(const hud_view *hud, int wins, bool right)
{
    /* 0x8C080D14 uses cells 0x4128..0x412B at two-cell intervals. */
    for (int i = 0; i < 2; ++i)
        tile(hud, (float)(right ? 288 + 16 * i : 192 - 16 * i), 56.0f,
             (SDL_FRect){488, (float)((right ? 440 : 408) - (i < wins ? 16 : 0)), 16, 16});
}

static void round_result(const hud_view *hud, vf3_native_round_result result)
{
    /* Normal English result branch of 0x8C07EC92. The draw branch
     * supplies its own cell and cursor at 0x8C07E984. */
    switch (result) {
    case VF3_NATIVE_RESULT_KNOCKOUT:
        tile(hud, 208, 192, (SDL_FRect){232, 224, 96, 48});
        break;
    case VF3_NATIVE_RESULT_RING_OUT:
        tile(hud, 96, 160, (SDL_FRect){0, 64, 312, 64});
        break;
    case VF3_NATIVE_RESULT_TIMEOUT:
        tile(hud, 144, 160, (SDL_FRect){312, 64, 200, 64});
        break;
    case VF3_NATIVE_RESULT_DRAW:
        tile(hud, 184, 160, (SDL_FRect){328, 224, 112, 48});
        break;
    default:
        break;
    }
}

void vf3_port_hud_status(SDL_Renderer *renderer, SDL_Texture *atlas, SDL_Texture *font,
    const vf3_native_fight *fight, unsigned seconds, int width, int height)
{
    /* Sprite rectangle globals in the ST01 snapshot. Center the original
     * 640x480 display within the SDL viewport, as for the fight camera. */
    const float scale = (float)height / 480.0f;
    const hud_view hud = {renderer, atlas, ((float)width - 640.0f * scale) * 0.5f,
                          1.29f * scale, 1.25f * scale, 8.0f * scale, ATLAS_SIDE};
    life(&hud, fight->player.health, false);
    life(&hud, fight->cpu.health, true);
    tile(&hud, 216, 16, (SDL_FRect){120, 360, 64, 40}); /* 0x4126, 0x8C080BB6 */
    hud_view timer = hud;
    timer.atlas = font;
    timer.side = FONT_SIDE;
    seconds = SDL_min(seconds, 99u);
    /* 0x8C080C16 submits cursors 0x1b8 and 0x1bc under font 0x4003. */
    tile(&timer, 224, 24, (SDL_FRect){16.0f * (seconds / 10u), 40, 16, 24});
    tile(&timer, 240, 24, (SDL_FRect){16.0f * (seconds % 10u), 40, 16, 24});
    tile(&hud, 16, 56, (SDL_FRect){0, 408, 48, 16});   /* Akira, 0x40FF */
    tile(&hud, 432, 56, (SDL_FRect){144, 408, 48, 16}); /* Wolf, 0x4114 */
    rounds(&hud, fight->player.rounds, false);
    rounds(&hud, fight->cpu.rounds, true);
    if (fight->phase == VF3_NATIVE_ROUND_END)
        round_result(&hud, fight->round_result);
}
