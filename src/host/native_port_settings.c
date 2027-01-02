#include "native_port_settings.h"
#include "fight.h"
#include "pvr_texture.h"

#include <stdio.h>
#include <stdlib.h>

enum { SIDE = 512, FONT_SIDE = 256, FONT = 2 };

static char *settings_path(void)
{
    char *folder = SDL_GetPrefPath("vf3-decomp", "vf3port"), *path = NULL;
    if (folder && SDL_asprintf(&path, "%ssettings.txt", folder) < 0) path = NULL;
    SDL_free(folder);
    return path;
}

void vf3_port_settings_init(vf3_port_settings *screen, bool remember)
{
    char *path = remember ? settings_path() : NULL;
    char *text = path ? SDL_LoadFile(path, NULL) : NULL;
    *screen = (vf3_port_settings){0};
    vf3_settings_read(&screen->settings, text);
    SDL_free(text);
    SDL_free(path);
}

static void keep(const vf3_settings *settings)
{
    char text[512], *path = settings_path();
    const int size = vf3_settings_write(settings, text, sizeof text);
    if (!path || size < 0 || !SDL_SaveFile(path, text, (size_t)size))
        fprintf(stderr, "vf3port: cannot keep the options: %s\n", SDL_GetError());
    SDL_free(path);
}

static SDL_Texture *load_page(SDL_Renderer *renderer, const loaded_asset *file, unsigned page)
{
    const PolTextureDesc desc = { .width = SIDE, .height = SIDE, .raw_flags = 0x100,
                                  .data_offset = page * SIDE * SIDE * 2u };
    uint32_t *pixels = malloc(SIDE * SIDE * sizeof *pixels);
    SDL_Texture *texture = NULL;
    if (pixels && vf3_pvr_texture_decode(file->data, file->size, &desc, pixels, SIDE * SIDE) == 0)
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, SIDE, SIDE);
    if (texture && (!SDL_UpdateTexture(texture, NULL, pixels, SIDE * (int)sizeof *pixels)
                    || !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND)
                    || !SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_PIXELART))) {
        SDL_DestroyTexture(texture);
        texture = NULL;
    }
    free(pixels);
    return texture;
}

bool vf3_port_settings_open(vf3_port_settings *screen, SDL_Renderer *renderer,
                            const vf3_asset_pack *pack)
{
    if (!screen->pages[0]) {
        loaded_asset file = {0};
        if (vf3_port_asset_load(pack, "CP_OPT.BIN", &file) != 0)
            return SDL_SetError("cannot read CP_OPT.BIN");
        for (unsigned i = 0; i < SDL_arraysize(screen->pages); ++i)
            screen->pages[i] = load_page(renderer, &file, i);
        vf3_port_assets_release(&file, 1);
        if (!screen->pages[0] || !screen->pages[1]) return false;
    }
    screen->line = 0;
    screen->unavailable = false;
    screen->active = true;
    return true;
}

void vf3_port_settings_free(vf3_port_settings *screen)
{
    for (unsigned i = 0; i < SDL_arraysize(screen->pages); ++i)
        if (screen->pages[i]) SDL_DestroyTexture(screen->pages[i]);
}

void vf3_port_settings_step(vf3_port_settings *screen, uint32_t pressed, bool remember)
{
    const int down = !!(pressed & VF3_NATIVE_MOVE_FWD) - !!(pressed & VF3_NATIVE_MOVE_BACK);
    const int right = !!(pressed & VF3_NATIVE_MOVE_RIGHT) - !!(pressed & VF3_NATIVE_MOVE_LEFT);
    bool leave = (pressed & (VF3_NATIVE_KICK | VF3_NATIVE_START)) != 0;
    if (down || right) screen->unavailable = false;
    screen->line = (screen->line + VF3_SET_LINES + (unsigned)down) % VF3_SET_LINES;
    vf3_settings_change(&screen->settings, screen->line, right);
    if (pressed & VF3_NATIVE_PUNCH) {
        if (screen->line == VF3_SET_DEFAULT) vf3_settings_reset(&screen->settings);
        else if (screen->line == VF3_SET_EXIT) leave = true;
        else if (screen->line >= VF3_SET_VALUES) screen->unavailable = true;
    }
    if (!leave) return;
    screen->active = false;
    if (remember) keep(&screen->settings);
}

/* A cell of the table at 0x0C11ABB0: the page, then x, y, width and height in
 * units of eight texels. */
typedef struct {
    uint8_t page, x, y, w, h;
} cell;

typedef struct {
    SDL_Renderer *renderer;
    SDL_Texture *const *pages;
    SDL_Texture *font;
    float left, sx, sy;
} view;

/* 0x8C081CE8: a cell at a column and row of the 62 x 48 screen. */
static bool put(const view *v, unsigned column, unsigned row, const cell *c)
{
    const float side = c->page == FONT ? FONT_SIDE : SIDE;
    const float x0 = v->left + 8.0f * (float)column * v->sx, x1 = x0 + 8.0f * c->w * v->sx;
    const float y0 = 8.0f * (float)row * v->sy, y1 = y0 + 8.0f * c->h * v->sy;
    const float u0 = 8.0f * c->x / side, u1 = u0 + 8.0f * c->w / side;
    const float v0 = 1.0f - 8.0f * c->y / side, v1 = v0 - 8.0f * c->h / side;
    const SDL_FColor white = {1, 1, 1, 1};
    const SDL_Vertex corners[] = {
        {{x0, y0}, white, {u0, v0}}, {{x1, y0}, white, {u1, v0}},
        {{x0, y1}, white, {u0, v1}}, {{x1, y1}, white, {u1, v1}}
    };
    const int order[] = {0, 1, 2, 1, 3, 2};
    return SDL_RenderGeometry(v->renderer, c->page == FONT ? v->font : v->pages[c->page],
                              corners, 4, order, 6);
}

/* 0x8C082E00.  Every line has its words twice, the chosen one first. */
static const struct {
    uint8_t row;
    cell words[2];
} rows[VF3_SET_LINES] = {
    {7, {{0, 41, 0, 16, 3}, {0, 0, 54, 15, 3}}},    {10, {{0, 41, 3, 16, 3}, {0, 16, 54, 16, 3}}},
    {13, {{0, 41, 6, 14, 3}, {0, 17, 57, 14, 3}}},  {16, {{0, 41, 9, 14, 3}, {0, 22, 51, 14, 3}}},
    {19, {{0, 41, 9, 14, 3}, {0, 22, 51, 14, 3}}},  {22, {{0, 41, 15, 17, 3}, {0, 32, 54, 17, 3}}},
    {25, {{0, 41, 18, 22, 3}, {0, 0, 51, 22, 3}}},  {28, {{0, 41, 21, 17, 3}, {0, 0, 57, 17, 3}}},
    {31, {{0, 41, 24, 14, 3}, {0, 49, 54, 14, 3}}}, {34, {{0, 41, 27, 14, 3}, {0, 31, 57, 14, 3}}},
    {37, {{0, 45, 60, 11, 3}, {0, 45, 57, 11, 3}}}, {41, {{0, 55, 29, 6, 2}, {0, 55, 27, 6, 2}}}
};
static const cell title = {1, 26, 0, 14, 3};
static const cell players[2][2] = {{{0, 55, 9, 6, 3}, {0, 36, 51, 6, 3}},
                                   {{0, 55, 6, 6, 3}, {0, 42, 51, 6, 3}}};
/* The words for the values, and the column they start at. */
static const struct {
    uint8_t column;
    cell words[4];
} values[VF3_SET_VALUES] = {
    [VF3_SET_DIFFICULTY] = {41, {{0, 33, 60, 11, 3}, {0, 22, 60, 11, 3}, {0, 11, 60, 11, 3}, {0, 0, 60, 11, 3}}},
    [VF3_SET_TIME_LIMIT] = {44, {{FONT, 28, 8, 4, 3}, {FONT, 28, 11, 4, 3}, {FONT, 28, 14, 4, 3}, {FONT, 28, 17, 4, 3}}},
    [VF3_SET_STAGE_SELECT] = {38, {{1, 42, 6, 16, 3}, {1, 0, 9, 16, 3}}},
    [VF3_SET_RECOVERY] = {40, {{1, 42, 3, 12, 3}, {1, 29, 6, 12, 3}, {1, 29, 3, 12, 3}}},
    [VF3_SET_RANKING] = {44, {{0, 57, 3, 5, 3}, {0, 57, 0, 5, 3}}}
};

static bool digit(const view *v, unsigned column, unsigned row, unsigned n)
{
    const cell c = {1, (uint8_t)(16u + 2u * n), 9, 2, 3};
    return put(v, column, row, &c);
}

bool vf3_port_settings_draw(const vf3_port_settings *screen, SDL_Renderer *renderer,
                            SDL_Texture *font, int width, int height)
{
    const float scale = (float)height / 480.0f;
    const view v = {renderer, screen->pages, font, ((float)width - 640.0f * scale) * 0.5f,
                    1.29f * scale, 1.25f * scale};
    bool ok = put(&v, 26, 3, &title);
    for (unsigned i = 0; ok && i < VF3_SET_LINES; ++i) {
        const unsigned row = rows[i].row, other = i != screen->line;
        ok = put(&v, 9, row, &rows[i].words[other]);
        if (!ok || i >= VF3_SET_VALUES) continue;
        const unsigned value = screen->settings.value[i];
        if (i == VF3_SET_MATCH_POINT) {
            ok = digit(&v, 45, row, value);
        } else if (i == VF3_SET_ENERGY_1P || i == VF3_SET_ENERGY_2P) {
            ok = put(&v, 23, row, &players[i == VF3_SET_ENERGY_2P][other])
                && digit(&v, 43, row, value / 100u) && digit(&v, 45, row, value / 10u % 10u)
                && digit(&v, 47, row, value % 10u);
        } else {
            ok = put(&v, values[i].column, row, &values[i].words[value]);
        }
    }
    if (ok && screen->unavailable) {
        const char *message = "Not in this build yet";
        ok = SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255)
            && SDL_RenderDebugText(renderer, ((float)width - 8.0f * (float)SDL_strlen(message)) * 0.5f,
                                   464.0f * scale, message);
    }
    return ok;
}
