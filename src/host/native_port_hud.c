#include "native_port_hud.h"
#include "native_port_retail.h"
#include "pvr_texture.h"

#include <stdio.h>
#include <stdlib.h>

enum { ATLAS_SIDE = 512, FONT_SIDE = 256, LIFE_SEGMENTS = 25 };

/* Hard pixels with smooth edges at any window size. */
#define HUD_SCALE SDL_SCALEMODE_PIXELART

#ifdef VF3_UPSCALED_HUD
/* A column of the gauge cells that is one clean colour in the larger picture. */
static int gauge_donor(const uint32_t *page, int side, int column, int row)
{
    const uint32_t c = page[row * side + column];
    const unsigned red = c >> 16 & 255u, green = c >> 8 & 255u, blue = c & 255u;
    if (SDL_min(red, SDL_min(green, blue)) > 180u) return 51;  /* the bright edge */
    return green > 150u ? 110 : 92;
}

/* The larger picture (upscaled_hud/NAME beside the program) is opaque: where
 * the game's page is clear it shows a plain colour.  Cut it with the game's
 * own page, taking that colour out of the edges, and rebuild the gauge, whose
 * one-pixel columns did not survive, from its clean columns.  Returns NULL
 * without a usable picture; `page` is stored bottom up, like the result. */
static SDL_Surface *load_upscaled(const char *name, const uint32_t *page, int side, bool gauge)
{
    char path[1024];
    const char *base = SDL_GetBasePath();
    SDL_snprintf(path, sizeof path, "%supscaled_hud/%s", base ? base : "", name);
    SDL_Surface *png = SDL_LoadPNG(path);
    SDL_Surface *big = png ? SDL_ConvertSurface(png, SDL_PIXELFORMAT_ARGB8888) : NULL;
    SDL_DestroySurface(png);
    if (!big || big->w != big->h || big->w < side || !SDL_FlipSurface(big, SDL_FLIP_VERTICAL)) {
        fprintf(stderr, "vf3port: no upscaled %s, using the game's page\n", name);
        SDL_DestroySurface(big);
        return NULL;
    }
    const float step = (float)side / (float)big->w;
    float back[3] = {0}, back_square = 0;
    unsigned clear = 0;
#define BIG(x, y) ((uint32_t *)((uint8_t *)big->pixels + (y) * big->pitch))[x]
#define NEAR(x, y) (page[SDL_clamp(y, 0, side - 1) * side + SDL_clamp(x, 0, side - 1)] >> 31)
    uint8_t *cover = malloc((size_t)big->w * (size_t)big->h); /* 0 clear, 1 edge, 2 solid */
    if (!cover) {
        SDL_DestroySurface(big);
        return NULL;
    }
    for (int y = 0; y < big->h; ++y)
        for (int x = 0; x < big->w; ++x) {
            const int u = (int)(((float)x + 0.5f) * step), v = (int)(((float)y + 0.5f) * step);
            unsigned solid = 0;
            for (int dy = -1; dy <= 1; ++dy)
                for (int dx = -1; dx <= 1; ++dx) solid += NEAR(u + dx, v + dy);
            cover[y * big->w + x] = solid == 9u ? 2 : solid ? 1 : 0;
            if (solid) continue;
            for (int c = 0; c < 3; ++c) back[c] += (float)(BIG(x, y) >> (8 * c) & 255u);
            ++clear;
        }
    for (int c = 0; clear && c < 3; ++c) {
        back[c] /= (float)clear;
        back_square += back[c] * back[c];
    }
    for (int y = 0; y < big->h; ++y)
        for (int x = 0; x < big->w; ++x) {
            const uint8_t kind = cover[y * big->w + x];
            if (kind == 2 || back_square <= 0) continue;
            float c[3], distance = 0, mix = 0;
            for (int i = 0; i < 3; ++i) {
                c[i] = (float)(BIG(x, y) >> (8 * i) & 255u);
                mix += c[i] * back[i] / back_square;
            }
            mix = SDL_clamp(mix, 0.0f, 1.0f);
            /* The art has black outlines, so an edge is that colour darkened. */
            for (int i = 0; i < 3; ++i)
                distance += SDL_fabsf(c[i] - mix * back[i]);
            if (!kind)
                BIG(x, y) = 0;
            else if (distance < 60.0f)
                BIG(x, y) = (uint32_t)(255.0f * (1.0f - mix)) << 24;
        }
    free(cover);
    /* Cells 0x40D6 and 0x40D8: columns 8 to 111, between the caps. */
    for (int y = 0; gauge && y < big->h; ++y) {
        const int line = side - 1 - (int)(((float)y + 0.5f) * step);
        if (line < 360 || line >= 408) continue;
        uint32_t donors[3];
        static const int columns[3] = {51, 92, 110};
        const bool second = line >= 384;
        for (int i = 0; i < 3; ++i) {
            /* The second gauge is the first one mirrored. */
            const float column = (float)(second ? 119 - columns[i] : columns[i]) + 0.5f;
            int from = (int)(column / step);
            if (!i) { /* the edge wanders a little: take its brightest column */
                const int middle = (int)(((float)(side - 1 - (second ? 396 : 372)) + 0.5f) / step);
                unsigned best = 0;
                for (int x = (int)((column - 2.0f) / step); (float)x * step < column + 2.0f; ++x) {
                    const uint32_t c = BIG(x, middle);
                    const unsigned light = (c & 255u) + (c >> 16 & 255u);
                    if (light > best) {
                        best = light;
                        from = x;
                    }
                }
            }
            donors[i] = BIG(from, y);
        }
        /* The colour runs into the caps a little. */
        for (int x = (int)(7.0f / step) + 1; (float)x * step < 8.0f; ++x)
            BIG(x, y) = BIG((int)(7.0f / step), y);
        for (int x = (int)(112.0f / step); (float)x * step < 113.0f; ++x)
            BIG(x, y) = BIG((int)(113.0f / step) + 1, y);
        for (int x = (int)(8.0f / step) + 1; (float)x * step < 112.0f; ++x) {
            const int column = (int)(((float)x + 0.5f) * step);
            const int kind = gauge_donor(page, side, column, side - 1 - (second ? 396 : 372));
            BIG(x, y) = donors[kind == 51 ? 0 : kind == 92 ? 1 : 2];
        }
    }
#undef NEAR
#undef BIG
    return big;
}
#endif

static SDL_Texture *load_atlas(SDL_Renderer *renderer, const void *data, size_t size,
                               PolTextureDesc desc, SDL_ScaleMode scale, const char *upscaled)
{
    const size_t count = (size_t)desc.width * desc.height;
    uint32_t *pixels = malloc(count * sizeof *pixels);
    if (!pixels)
        return NULL;
    SDL_Texture *atlas = NULL;
    if (vf3_pvr_texture_decode(data, size, &desc, pixels, count) == 0) {
#ifdef VF3_UPSCALED_HUD
        SDL_Surface *big = upscaled ? load_upscaled(upscaled, pixels, desc.width,
                                                    desc.width == ATLAS_SIDE) : NULL;
        if (big) {
            atlas = SDL_CreateTextureFromSurface(renderer, big);
            SDL_DestroySurface(big);
            free(pixels);
            if (atlas) {
                SDL_SetTextureBlendMode(atlas, SDL_BLENDMODE_BLEND);
                SDL_SetTextureScaleMode(atlas, SDL_SCALEMODE_LINEAR);
            }
            return atlas;
        }
#else
        (void)upscaled;
#endif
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
    return load_atlas(renderer, data, size, desc, HUD_SCALE, digits ? "digits.png" : "messages.png");
}

SDL_Texture *vf3_port_letters_load(SDL_Renderer *renderer, const void *data, size_t size)
{
    const PolTextureDesc desc = { .width = FONT_SIDE, .height = 2 * FONT_SIDE, .raw_flags = 0x100 };
    return load_atlas(renderer, data, size, desc, SDL_SCALEMODE_LINEAR, NULL);
}

SDL_Texture *vf3_port_title_credits_load(SDL_Renderer *renderer, const void *data, size_t size)
{
    const PolTextureDesc desc = { .width = 1024, .height = 64, .raw_flags = 0x100,
                                  .data_offset = 0x28000u };
    return load_atlas(renderer, data, size, desc, SDL_SCALEMODE_LINEAR, NULL);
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
     * at one TA list per three NTSC fields. The opening starts at TA 149;
     * the reference has the prompt hidden at TA 149..151 and 400..407. */
    const bool ok = SDL_SetTextureScaleMode(atlas, SDL_SCALEMODE_LINEAR) &&
        SDL_SetTextureScaleMode(wordmark, SDL_SCALEMODE_LINEAR) &&
        (((tick / 3u + 29u) % 32u) >= 24u || title_sprite(renderer, atlas, scale, left,
            (SDL_FRect){206.399979f, 397.999969f, 237.35997f, 28.75f},
            (SDL_FRect){0.15625f, 0.375f, 0.359375f, -0.046875f})) &&
        title_sprite(renderer, credits, scale, left,
            (SDL_FRect){10.319999f, 427.999969f, 175.439965f, 28.75f},
            (SDL_FRect){0.296875f, 0.625f, 0.1328125f, -0.369140625f}) &&
        title_sprite(renderer, wordmark, scale, left,
            (SDL_FRect){454.079956f, 367.999969f, 165.119934f, 88.75f},
            (SDL_FRect){0.03125f, 0.46875f, 0.5f, -0.2802734375f});
#ifdef VF3_UPSCALED_HUD
    const bool atlas_restored = true, wordmark_restored = true; /* always linear */
#else
    const bool atlas_restored = SDL_SetTextureScaleMode(atlas, HUD_SCALE);
    const bool wordmark_restored = SDL_SetTextureScaleMode(wordmark, HUD_SCALE);
#endif
    return ok && atlas_restored && wordmark_restored;
}

typedef struct {
    SDL_Renderer *renderer;
    SDL_Texture *atlas;
    float left, sx, sy, top;
    float side; /* where the cells count their lines from */
    float page; /* the width of the game's page */
} hud_view;

static void tile(const hud_view *hud, float x, float y, SDL_FRect cell)
{
    SDL_FRect source = {cell.x, hud->side - cell.y - cell.h, cell.w, cell.h};
    float texels = 0;
    SDL_GetTextureSize(hud->atlas, &texels, NULL);
    texels /= hud->page;
    if (texels > 1.0f) /* an upscaled page; half a texel keeps its neighbours out */
        source = (SDL_FRect){source.x * texels + 0.5f, source.y * texels + 0.5f,
                             source.w * texels - 1.0f, source.h * texels - 1.0f};
    /* Whole pixels: the gauge is a row of tiles, and edges that fall between
     * two pixels would let the stage show through the seams. */
    const float x0 = SDL_roundf(hud->left + x * hud->sx);
    const float y0 = SDL_roundf(hud->top + y * hud->sy);
    const SDL_FRect dest = {x0, y0, SDL_roundf(hud->left + (x + cell.w) * hud->sx) - x0,
                            SDL_roundf(hud->top + (y + cell.h) * hud->sy) - y0};
    SDL_RenderTextureRotated(hud->renderer, hud->atlas, &source, &dest, 0,
                             NULL, SDL_FLIP_VERTICAL);
}

/* 0x8C080CDC passes two 26-cell cursors to 0x8C0C2260. The edge tile
 * faces the center and its neighbors are eight logical pixels apart.  The game
 * has 25 on its 4:3 screen; a wider one gets more of them. */
static void life(const hud_view *hud, int segments, int health, int limit, bool right)
{
    const int current = SDL_clamp(health, 0, limit);
    const int units = SDL_max(current != 0, 8 * segments * current / limit);
    const int direction = right ? 8 : -8;
    const int edge = right ? 280 : 208;
    const int cell_y = right ? 384 : 360;
    for (int i = 0; i < segments; ++i) {
        const int remaining = units - 8 * i;
        const int column = remaining < -1 ? 11 : remaining == -1 ? 10 :
                           remaining == 9 ? 12 : remaining > 9 ? 13 : remaining + 1;
        tile(hud, (float)(edge + i * direction), 32.0f,
             (SDL_FRect){(float)((right ? 14 - column : column) * 8),
                         (float)cell_y, 8, 24});
    }
    tile(hud, (float)(edge + segments * direction), 32.0f,
         (SDL_FRect){right ? 112.0f : 0.0f, (float)cell_y, 8, 24});
}

static void rounds(const hud_view *hud, int wins, int count, bool right)
{
    /* 0x8C080D14 uses cells 0x4128..0x412B at two-cell intervals. */
    for (int i = 0; i < count; ++i)
        tile(hud, (float)(right ? 288 + 16 * i : 192 - 16 * i), 56.0f,
             (SDL_FRect){488, (float)((right ? 440 : 408) - (i < wins ? 16 : 0)), 16, 16});
}

/* The game's cells for its messages, in the order of 0x0C11ABB0. */
static const SDL_FRect say_ready = {360, 0, 128, 64}, say_game_over = {288, 128, 224, 48},
    say_excellent = {0, 224, 232, 48}, say_continue = {280, 176, 224, 48},
    say_knockout = {232, 224, 96, 48}, say_draw = {328, 224, 112, 48},
    say_round = {0, 312, 80, 32}, say_stage = {320, 360, 64, 16},
    say_ring_out = {0, 64, 312, 64}, say_time_up = {312, 64, 200, 64},
    say_sudden_death = {0, 128, 288, 48},
    say_you_win = {0, 176, 176, 48}, say_you = {0, 176, 80, 48}, say_lose = {176, 176, 104, 48};

static int cpu_limit(const vf3_native_fight *fight)
{
    return fight->cpu_health_limit ? fight->cpu_health_limit : fight->health_limit;
}

static void round_result(const hud_view *hud, const vf3_native_fight *fight)
{
    /* Normal English result branch of 0x8C07EC92. The draw branch
     * supplies its own cell and cursor at 0x8C07E984. */
    switch (fight->round_result) {
    case VF3_NATIVE_RESULT_KNOCKOUT:
        if (fight->player.health >= fight->health_limit || fight->cpu.health >= cpu_limit(fight))
            tile(hud, 128, 240, say_excellent);
        else
            tile(hud, 208, 192, say_knockout);
        break;
    case VF3_NATIVE_RESULT_RING_OUT:
        tile(hud, 96, 160, say_ring_out);
        break;
    case VF3_NATIVE_RESULT_TIMEOUT:
        tile(hud, 144, 160, say_time_up);
        break;
    case VF3_NATIVE_RESULT_DRAW:
        tile(hud, 184, 160, say_draw);
        break;
    default:
        break;
    }
}

/* 0x8C07EC92 again, once the match is decided. */
static void match_result(const hud_view *hud, bool won)
{
    if (won) {
        tile(hud, 160, 240, say_you_win);
    } else {
        tile(hud, 160, 240, say_you);
        tile(hud, 256, 240, say_lose);
    }
}

/* 0x8C080920: a fighter's name; a team has them one below the other, in other
 * colours for those who have lost. */
static void name(const hud_view *hud, unsigned kind, unsigned line, bool right, bool lost, float wider)
{
    /* The cells of 0x0C0F4276, in units of eight texels. */
    static const struct { uint8_t x, y, w; } names[] = {
        {0, 51, 6}, {36, 51, 6}, {42, 51, 6}, {30, 51, 6}, {6, 51, 6}, {24, 51, 6}, {12, 51, 6},
        {18, 51, 6}, {48, 51, 6}, {55, 28, 6}, {54, 51, 6}, {55, 45, 6}, {48, 45, 7}
    };
    if (kind >= SDL_arraysize(names)) return;
    const float x = right ? 8.0f * (float)(60 - names[kind].w) + wider : 16.0f - wider;
    tile(hud, x, 56.0f + 16.0f * (float)line,
         (SDL_FRect){8.0f * names[kind].x, 8.0f * (float)(names[kind].y + (lost ? 2 : 4)),
                     8.0f * names[kind].w, 16});
}

static void roster(const hud_view *hud, const vf3_team *team, unsigned side, int lost, float wider)
{
    for (int i = 0; i < team->size; ++i)
        name(hud, team->costume[side][i] % VF3_TEAM_OTHER_SUIT, (unsigned)i, side != 0, i < lost, wider);
}

static void status(const hud_view *hud, SDL_Texture *font, const vf3_native_fight *fight,
                   unsigned seconds, int segments, const vf3_team *team)
{
    const float wider = 8.0f * (float)(segments - LIFE_SEGMENTS);
    life(hud, segments, fight->player.health, fight->health_limit, false);
    life(hud, segments, fight->cpu.health, cpu_limit(fight), true);
    tile(hud, 216, 16, (SDL_FRect){120, 360, 64, 40}); /* 0x4126, 0x8C080BB6 */
    hud_view timer = *hud;
    timer.atlas = font;
    timer.side = timer.page = FONT_SIDE;
    if (fight->round_time_frames >= 1000u * 60u) { /* no time limit: the sign, cell 0x429E */
        tile(&timer, 232, 24, (SDL_FRect){224, 136, 32, 24});
    } else {
        seconds = SDL_min(seconds, 99u);
        /* 0x8C080C16 submits cursors 0x1b8 and 0x1bc under font 0x4003. */
        tile(&timer, 224, 24, (SDL_FRect){16.0f * (seconds / 10u), 40, 16, 24});
        tile(&timer, 240, 24, (SDL_FRect){16.0f * (seconds % 10u), 40, 16, 24});
    }
    if (team) {
        roster(hud, team, 0, fight->cpu.rounds, wider);
        roster(hud, team, 1, fight->player.rounds, wider);
    } else {
        name(hud, fight->player.fighter_kind, 0, false, false, wider);
        name(hud, fight->cpu.fighter_kind, 0, true, false, wider);
    }
    rounds(hud, fight->player.rounds, fight->rounds_to_win, false);
    rounds(hud, fight->cpu.rounds, fight->rounds_to_win, true);
    if (fight->phase == VF3_NATIVE_ROUND_END)
        round_result(hud, fight);
}

/* The 8 x 16 letters of CP_ASC, from the space at line 160. */
static void text(const hud_view *letters, float x, float y, const char *s)
{
    for (; *s; ++s, x += 8) {
        const unsigned letter = (unsigned char)*s;
        if (letter > ' ' && letter < 0x7Fu)
            tile(letters, x, y, (SDL_FRect){(float)((letter & 15u) * 8u),
                                            (float)(160u + ((letter >> 4) - 2u) * 16u), 8, 16});
    }
}

/* The screen is 496 logical pixels wide. */
static void centred(const hud_view *letters, float y, const char *s)
{
    text(letters, (float)(248 - 4 * (int)SDL_strlen(s)), y, s);
}

/* Fonts 0x402D (40 lines high) and 0x402E (32): 0 to 4 end the first page of
 * CP_ASC and 5 to 9 are on the second. */
static void big_digit(const hud_view *letters, float x, float y, unsigned digit, bool tall)
{
    hud_view page = *letters;
    SDL_FRect cell = {136.0f + 24.0f * (float)digit, tall ? 0.0f : 40.0f, 24, tall ? 40.0f : 32.0f};
    if (digit >= 5u) {
        cell.x = 24.0f * (float)(digit - 5u);
        cell.y += 128.0f;
        page.side = 2 * FONT_SIDE;
    }
    tile(&page, x, y, cell);
}

/* Between the matches of the arcade run.  The order of fights, the words and
 * their places are retail; the small lines are the port's. */
static void arcade_screen(const hud_view *hud, const hud_view *letters, const vf3_arcade_run *run)
{
    char line[32];
    switch (run->screen) {
    case VF3_ARCADE_WON:
        match_result(hud, true);
        SDL_snprintf(line, sizeof line, "Next: stage %u", run->fight + 1u);
        centred(letters, 296, line);
        centred(letters, 316, "Enter to go on");
        break;
    case VF3_ARCADE_CONTINUE:
        tile(hud, 144, 160, say_continue);
        big_digit(letters, 236, 224, vf3_arcade_continue_count(run) % 10u, true);
        centred(letters, 296, "Enter to continue   X for the main menu");
        break;
    case VF3_ARCADE_GAME_OVER:
        tile(hud, 144, 160, say_game_over);
        centred(letters, 296, "Enter for the main menu");
        break;
    case VF3_ARCADE_ENDED:
        if (run->won)
            tile(hud, 128, 160, say_excellent);
        centred(letters, 224, run->won ? "All stages clear" : "Dural escaped");
        centred(letters, 296, "Enter for the main menu");
        break;
    default:
        break;
    }
}

void vf3_port_draw_ui(SDL_Renderer *r, SDL_Texture *atlas, SDL_Texture *font, SDL_Texture *page,
                      const vf3_native_fight *fight, unsigned fps, int width, int height,
                      bool main_menu, bool versus, const vf3_arcade_run *arcade, const vf3_team *team)
{
    /* Sprite rectangle globals in the ST01 snapshot. Center the original
     * 640x480 display within the SDL viewport, as for the fight camera. */
    const float scale = (float)height / 480.0f;
    const hud_view hud = {r, atlas, ((float)width - 640.0f * scale) * 0.5f,
                          1.29f * scale, 1.25f * scale, 8.0f * scale, ATLAS_SIDE, ATLAS_SIDE};
    hud_view letters = hud, digits = hud;
    letters.atlas = page;
    letters.side = letters.page = FONT_SIDE;
    digits.atlas = font;
    digits.side = digits.page = FONT_SIDE;

    /* What a wide screen adds at each side goes to the gauges. */
    const int segments = LIFE_SEGMENTS + (int)SDL_max(hud.left / hud.sx / 8.0f, 0.0f);
    const float wider = 8.0f * (float)(segments - LIFE_SEGMENTS);
    status(&hud, font, fight, (fight->timer_frames + fps - 1u) / fps, segments, team);
    if (arcade && arcade->screen == VF3_ARCADE_FIGHTING) {
        /* 0x8C080E60: on the side without a player. */
        tile(&hud, 384.0f + wider, 344, say_stage);
        tile(&digits, 456.0f + wider, 344, (SDL_FRect){16.0f * (float)(arcade->fight % 10u), 0, 16, 16});
    }
    if (fight->phase == VF3_NATIVE_FIGHT && fight->ready_frames &&
        fight->ready_frames <= VF3_PORT_SAY_ROUND) {
        if (fight->ready_frames > VF3_PORT_SAY_READY && fight->sudden_death) {
            tile(&hud, 104, 160, say_sudden_death);
        } else if (fight->ready_frames > VF3_PORT_SAY_READY) {
            tile(&hud, 192, 168, say_round);
            big_digit(&letters, 280, 168, fight->round_number % 10u, false);
        } else {
            tile(&hud, 184, 160, say_ready);
        }
    }
    if (fight->phase == VF3_NATIVE_ROUND_END)
        return;
    if (arcade && arcade->screen != VF3_ARCADE_OFF && arcade->screen != VF3_ARCADE_FIGHTING) {
        arcade_screen(&hud, &letters, arcade);
    } else if (versus && fight->phase == VF3_NATIVE_MATCH_END) {
        /* Two people see the same screen, so it names the side; the port's words. */
        if (fight->player.rounds == fight->cpu.rounds)
            tile(&hud, 184, 160, say_draw);
        else
            centred(&letters, 240, fight->player.rounds > fight->cpu.rounds ? "1P WINS" : "2P WINS");
        centred(&letters, 296, "Start to choose again   Kick for the main menu");
    } else if (fight->phase == VF3_NATIVE_MATCH_END) {
        match_result(&hud, fight->player.rounds > fight->cpu.rounds);
        centred(&letters, 296, "Enter for a rematch   R to restart");
        if (main_menu)
            centred(&letters, 316, "X or B for the main menu");
    }
}
