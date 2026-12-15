/* Retail title screen, rebuilt from its TA lists (cold boot, TA 4587..4906).
 * Positions, texture coordinates, alphas and the draw order are the captured
 * sprite packets; see docs/re/boot_sdl_intro.md. */
#include "native_port_title_card.h"
#include "pvr_texture.h"
#include <stdlib.h>

enum { SIDE = 512, PIXELS = SIDE * SIDE, PAGE_BYTES = PIXELS * 2, ZOOM_COPIES = 6 };

static SDL_Texture *load_page(SDL_Renderer *renderer, const uint8_t *data)
{
    const PolTextureDesc desc = { .width = SIDE, .height = SIDE, .raw_flags = 0x100 };
    uint32_t *pixels = malloc(PIXELS * sizeof *pixels);
    SDL_Texture *texture = NULL;
    if (pixels && vf3_pvr_texture_decode(data, PAGE_BYTES, &desc, pixels, PIXELS) == 0) {
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                    SDL_TEXTUREACCESS_STATIC, SIDE, SIDE);
        if (texture && (!SDL_UpdateTexture(texture, NULL, pixels, SIDE * (int)sizeof *pixels) ||
                        !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND))) {
            SDL_DestroyTexture(texture);
            texture = NULL;
        }
    }
    free(pixels);
    return texture;
}

bool vf3_port_title_card_load(vf3_port_title_card *card, SDL_Renderer *renderer,
                              const vf3_asset_pack *pack)
{
    uint8_t *asset = malloc(2 * PAGE_BYTES);
    size_t size = 0;
    if (asset && vf3_asset_pack_read(pack, "CP_TITL.BIN", asset, 2 * PAGE_BYTES, &size) == 0 &&
        size == 2 * PAGE_BYTES) {
        card->page = load_page(renderer, asset);
        card->zoom = load_page(renderer, asset + PAGE_BYTES);
    }
    free(asset);
    /* The page is sampled bilinearly, the zooming logo by point (TSP words). */
    return card->page && card->zoom &&
           SDL_SetTextureScaleMode(card->page, SDL_SCALEMODE_LINEAR) &&
           SDL_SetTextureScaleMode(card->zoom, SDL_SCALEMODE_NEAREST);
}

void vf3_port_title_card_free(vf3_port_title_card *card)
{
    if (card->page) SDL_DestroyTexture(card->page);
    if (card->zoom) SDL_DestroyTexture(card->zoom);
    *card = (vf3_port_title_card){0};
}

/* A PVR sprite in 640x480 screen space: corners and matching texture corners. */
static bool sprite(SDL_Renderer *renderer, SDL_Texture *texture, float scale, float origin,
                   float x0, float y0, float x1, float y1,
                   float u0, float v0, float u1, float v1, float alpha)
{
    const float left = origin + x0 * scale, right = origin + x1 * scale;
    const float top = y0 * scale, bottom = y1 * scale;
    const SDL_Vertex vertices[] = {
        {{left, top},     {1, 1, 1, alpha}, {u0, v0}},
        {{right, top},    {1, 1, 1, alpha}, {u1, v0}},
        {{left, bottom},  {1, 1, 1, alpha}, {u0, v1}},
        {{right, bottom}, {1, 1, 1, alpha}, {u1, v1}},
    };
    const int indices[] = {0, 1, 2, 1, 3, 2};
    return SDL_RenderGeometry(renderer, texture, vertices, 4, indices, 6);
}

bool vf3_port_title_card_draw(const vf3_port_title_card *card, SDL_Renderer *renderer,
                              SDL_Texture *hud, SDL_Texture *credits, uint64_t field,
                              int width, int height)
{
    const float scale = (float)height / 480.0f;
    const float origin = ((float)width - 640.0f * scale) * 0.5f;
    const SDL_Rect aperture = { (int)origin, 0, (int)(640.0f * scale), height };
    /* The left and right edges of both title pages. */
    const float u0 = 0.0000019669532776f, u1 = 0.96875f;
    bool ok = SDL_SetRenderClipRect(renderer, &aperture) &&
              SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255) &&
              SDL_RenderFillRect(renderer, NULL);

    /* TA 4588..4594: each list adds a smaller copy over the previous ones. */
    if (field >= 1 && field <= 7) {
        const unsigned copies = field < ZOOM_COPIES ? (unsigned)field : ZOOM_COPIES;
        for (unsigned i = 0; i < copies && ok; ++i)
            ok = sprite(renderer, card->zoom, scale, origin,
                        -959.76f + 159.96f * i, -712.0f + 120.0f * i,
                        1599.6f - 159.96f * i, 1208.0f - 120.0f * i,
                        u0, 0.99609375f, u1, 0.25f, 1.0f);
    } else if (field >= 9) {
        /* TA 4596 on: alpha 5 for two lists, then eight more per list. */
        const uint64_t step = field > 10 ? field - 10 : 0;
        const float alpha = (step >= 32 ? 255.0f : (float)(5 + 8 * step)) / 255.0f;
        ok = ok && sprite(renderer, card->page, scale, origin, 0.0f, 8.0f, 639.84f, 486.75f,
                          u0, 0.99609375f, u1, 0.25f, alpha);
    }

    ok = ok && SDL_SetTextureScaleMode(credits, SDL_SCALEMODE_NEAREST) &&
         sprite(renderer, credits, scale, origin, 92.88f, 428.0f, 526.32f, 446.75f,
                0.296875f, 0.25f, 0.625f, 0.006640625f, 1.0f) &&
         SDL_SetTextureScaleMode(credits, SDL_SCALEMODE_LINEAR);
    /* The prompt blinks 24 lists on, 8 off; it is absent from TA 4587. */
    if (field >= 1 && (field + 18) % 32 < 24)
        ok = ok && sprite(renderer, hud, scale, origin, 206.4f, 398.0f, 443.76f, 426.75f,
                          0.15625f, 0.375f, 0.515625f, 0.328125f, 1.0f);
    return SDL_SetRenderClipRect(renderer, NULL) && ok;
}
