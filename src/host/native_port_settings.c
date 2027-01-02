#include "native_port_settings.h"
#include "fight.h"
#include "native_port_cells.h"

#include <stdio.h>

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

bool vf3_port_settings_open(vf3_port_settings *screen, SDL_Renderer *renderer,
                            const vf3_asset_pack *pack)
{
    if (!screen->pages[0]) {
        loaded_asset file = {0};
        if (vf3_port_asset_load(pack, "CP_OPT.BIN", &file) != 0)
            return SDL_SetError("cannot read CP_OPT.BIN");
        for (unsigned i = 0; i < SDL_arraysize(screen->pages); ++i)
            screen->pages[i] = vf3_port_cells_page(renderer, &file, i * SIDE * SIDE * 2u, SIDE, SIDE, 0);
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

typedef vf3_port_cell cell;
typedef vf3_port_cells view;

static bool put(const view *v, unsigned column, unsigned row, const cell *c)
{
    return vf3_port_cells_put(v, (float)column, (float)row, c, 1);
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
    static const uint16_t sizes[][2] = {{SIDE, SIDE}, {SIDE, SIDE}, {FONT_SIDE, FONT_SIDE}};
    SDL_Texture *const pages[] = {screen->pages[0], screen->pages[1], font};
    const view v = vf3_port_cells_view(renderer, pages, sizes, width, height);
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
                                   464.0f * (float)height / 480.0f, message);
    }
    return ok;
}
