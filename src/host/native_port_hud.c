#include "native_port_hud.h"
#include "native_port_retail.h"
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

SDL_Texture *vf3_port_letters_load(SDL_Renderer *renderer, const void *data, size_t size)
{
    const PolTextureDesc desc = { .width = FONT_SIDE, .height = FONT_SIDE, .raw_flags = 0x100 };
    return load_atlas(renderer, data, size, desc, SDL_SCALEMODE_LINEAR);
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
static void life(const hud_view *hud, int health, int limit, bool right)
{
    const int current = SDL_clamp(health, 0, limit);
    const int units = SDL_max(current != 0, 8 * LIFE_SEGMENTS * current / limit);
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

static void rounds(const hud_view *hud, int wins, int count, bool right)
{
    /* 0x8C080D14 uses cells 0x4128..0x412B at two-cell intervals. */
    for (int i = 0; i < count; ++i)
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
    const vf3_native_fight *fight, const SDL_FRect names[2], unsigned seconds, int width, int height)
{
    /* Sprite rectangle globals in the ST01 snapshot. Center the original
     * 640x480 display within the SDL viewport, as for the fight camera. */
    const float scale = (float)height / 480.0f;
    const hud_view hud = {renderer, atlas, ((float)width - 640.0f * scale) * 0.5f,
                          1.29f * scale, 1.25f * scale, 8.0f * scale, ATLAS_SIDE};
    life(&hud, fight->player.health, fight->health_limit, false);
    life(&hud, fight->cpu.health, fight->health_limit, true);
    tile(&hud, 216, 16, (SDL_FRect){120, 360, 64, 40}); /* 0x4126, 0x8C080BB6 */
    hud_view timer = hud;
    timer.atlas = font;
    timer.side = FONT_SIDE;
    seconds = SDL_min(seconds, 99u);
    /* 0x8C080C16 submits cursors 0x1b8 and 0x1bc under font 0x4003. */
    tile(&timer, 224, 24, (SDL_FRect){16.0f * (seconds / 10u), 40, 16, 24});
    tile(&timer, 240, 24, (SDL_FRect){16.0f * (seconds % 10u), 40, 16, 24});
    if (names[0].w > 0)
        tile(&hud, 16, 56, names[0]);
    if (names[1].w > 0)
        tile(&hud, 432, 56, names[1]);
    rounds(&hud, fight->player.rounds, fight->rounds_to_win, false);
    rounds(&hud, fight->cpu.rounds, fight->rounds_to_win, true);
    if (fight->phase == VF3_NATIVE_ROUND_END)
        round_result(&hud, fight->round_result);
}

static void color(SDL_Renderer *r, uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha)
{
    SDL_SetRenderDrawColor(r, red, green, blue, alpha);
}

static void fill(SDL_Renderer *r, float x, float y, float w, float h)
{
    SDL_FRect rect = { x, y, w, h };
    SDL_RenderFillRect(r, &rect);
}

/* Compact 5x7 font for the fight HUD and controls. */
static const uint8_t font[40][5] = {
    {0x7e,0x11,0x11,0x11,0x7e}, {0x7f,0x49,0x49,0x49,0x36},
    {0x3e,0x41,0x41,0x41,0x22}, {0x7f,0x41,0x41,0x22,0x1c},
    {0x7f,0x49,0x49,0x49,0x41}, {0x7f,0x09,0x09,0x09,0x01},
    {0x3e,0x41,0x49,0x49,0x7a}, {0x7f,0x08,0x08,0x08,0x7f},
    {0x00,0x41,0x7f,0x41,0x00}, {0x20,0x40,0x41,0x3f,0x01},
    {0x7f,0x08,0x14,0x22,0x41}, {0x7f,0x40,0x40,0x40,0x40},
    {0x7f,0x02,0x0c,0x02,0x7f}, {0x7f,0x04,0x08,0x10,0x7f},
    {0x3e,0x41,0x41,0x41,0x3e}, {0x7f,0x09,0x09,0x09,0x06},
    {0x3e,0x41,0x51,0x21,0x5e}, {0x7f,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31}, {0x01,0x01,0x7f,0x01,0x01},
    {0x3f,0x40,0x40,0x40,0x3f}, {0x1f,0x20,0x40,0x20,0x1f},
    {0x3f,0x40,0x38,0x40,0x3f}, {0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07}, {0x61,0x51,0x49,0x45,0x43},
    {0x3e,0x51,0x49,0x45,0x3e}, {0x00,0x42,0x7f,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4b,0x31},
    {0x18,0x14,0x12,0x7f,0x10}, {0x27,0x45,0x45,0x45,0x39},
    {0x3c,0x4a,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1e},
    {0x00,0x36,0x36,0x00,0x00}, {0x00,0x60,0x60,0x00,0x00},
    {0x08,0x08,0x08,0x08,0x08}, {0x00,0x08,0x3e,0x08,0x00}
};

static int glyph_index(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= '0' && c <= '9') return 26 + c - '0';
    if (c == ':') return 36;
    if (c == '.') return 37;
    if (c == '-') return 38;
    if (c == '+') return 39;
    return -1;
}

static void text(SDL_Renderer *r, int x, int y, int scale, const char *s)
{
    for (; *s; ++s, x += 6 * scale) {
        const int index = glyph_index(*s);
        if (index < 0) continue;
        for (int col = 0; col < 5; ++col)
            for (int row = 0; row < 7; ++row)
                if ((font[index][col] >> row) & 1u)
                    fill(r, (float)(x + col * scale), (float)(y + row * scale),
                         (float)scale, (float)scale);
    }
}

static void centred(SDL_Renderer *r, int width, int y, int scale, const char *s)
{
    text(r, (width - (int)SDL_strlen(s) * 6 * scale) / 2, y, scale, s);
}

/* Between the matches of the arcade run.  The order of fights is retail; these
 * screens are the port's. */
static void arcade_screen(SDL_Renderer *r, const vf3_arcade_run *run, int width)
{
    const char *title = "", *hint = "";
    char line[32] = "";
    switch (run->screen) {
    case VF3_ARCADE_WON:
        title = "YOU WIN";
        SDL_snprintf(line, sizeof line, "NEXT STAGE %u", run->fight + 1u);
        hint = "ENTER TO GO ON";
        break;
    case VF3_ARCADE_CONTINUE:
        title = "CONTINUE";
        SDL_snprintf(line, sizeof line, "%u", vf3_arcade_continue_count(run));
        hint = "ENTER TO CONTINUE - X FOR MAIN MENU";
        break;
    case VF3_ARCADE_GAME_OVER:
        title = "GAME OVER";
        hint = "ENTER FOR MAIN MENU";
        break;
    case VF3_ARCADE_ENDED:
        title = run->won ? "CONGRATULATIONS" : "THE END";
        SDL_snprintf(line, sizeof line, "%s", run->won ? "ALL STAGES CLEAR" : "DURAL ESCAPED");
        hint = "ENTER FOR MAIN MENU";
        break;
    default:
        return;
    }
    color(r, 255, 222, 153, 255);
    centred(r, width, 200, 5, title);
    centred(r, width, 255, 3, line);
    color(r, 242, 238, 218, 255);
    centred(r, width, 300, 2, hint);
}

void vf3_port_draw_ui(SDL_Renderer *r, SDL_Texture *hud, SDL_Texture *hud_font,
                      const vf3_native_fight *fight, const SDL_FRect names[2],
                      const char *const labels[2], unsigned fps, int width, int height,
                      bool main_menu, const vf3_arcade_run *arcade)
{
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    vf3_port_hud_status(r, hud, hud_font, fight, names,
                       (fight->timer_frames + fps - 1u) / fps, width, height);
    color(r, 242, 238, 218, 255);
    if (names[0].w <= 0)
        text(r, 150, 88, 2, labels[0]);
    if (names[1].w <= 0)
        text(r, 755, 88, 2, labels[1]);
    if (fight->phase == VF3_NATIVE_FIGHT || fight->phase == VF3_NATIVE_ROUND_END) {
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        color(r, 12, 24, 34, 215);
        fill(r, 0, 502, width, 38);
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    }
    if (fight->phase == VF3_NATIVE_FIGHT && fight->ready_frames &&
        fight->ready_frames <= VF3_PORT_SAY_ROUND) {
        char line[16];
        SDL_snprintf(line, sizeof line, fight->ready_frames > VF3_PORT_SAY_READY ? "ROUND %u" : "READY",
                     fight->round_number);
        color(r, 255, 222, 153, 255);
        centred(r, width, 220, 5, line);
    }
    if (fight->phase == VF3_NATIVE_ROUND_END) {
        color(r, 242, 238, 218, 255);
        text(r, 310, 514, 2, fight->round_result == VF3_NATIVE_RESULT_DRAW
             ? "ENTER OR WAIT TO REPLAY ROUND" : "ENTER OR WAIT FOR NEXT ROUND");
    } else if (arcade && arcade->screen != VF3_ARCADE_OFF &&
               arcade->screen != VF3_ARCADE_FIGHTING) {
        arcade_screen(r, arcade, width);
    } else if (fight->phase == VF3_NATIVE_MATCH_END) {
        color(r, 255, 222, 153, 255);
        text(r, fight->player.rounds > fight->cpu.rounds ? 359 : 365, 220, 5,
             fight->player.rounds > fight->cpu.rounds ? "YOU WIN MATCH" : "CPU WINS MATCH");
        color(r, 242, 238, 218, 255);
        text(r, 389, 275, 2, "ENTER REMATCH - R RESTART");
        if (main_menu)
            text(r, 396, 298, 2, "X OR B FOR MAIN MENU");
    } else {
        color(r, 221, 219, 202, 255);
        text(r, 42, 514, 2, "ARROWS MOVE  Z PUNCH  X KICK  C GUARD  B ESCAPE  V THROW  L MOVES  R RESTART");
    }
    if (arcade && arcade->screen == VF3_ARCADE_FIGHTING) {
        char line[24];
        SDL_snprintf(line, sizeof line, "STAGE %u", arcade->fight);
        color(r, 255, 222, 153, 255);
        centred(r, width, 112, 2, line);
    }
}

