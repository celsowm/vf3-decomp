#include "native_port_records.h"
#include "fight.h"
#include "native_port_cells.h"

#include <stdarg.h>
#include <stdio.h>

enum { SIDE = 512, FONT_SIDE = 256, FRONT = 0, BOOK = 1, FONT = 2, LETTER_ROW = 8 };
enum { PAGE_TITLE, PAGE_DIAGRAM, PAGE_RANKING, PAGE_TOTALS, PAGE_FIRST, PAGES = PAGE_FIRST + VF3_RECORD_FIGHTERS };
enum { LINE_HISTORY, LINE_ENDING, LINE_EXIT, LINES };

static char *records_path(void)
{
    char *folder = SDL_GetPrefPath("vf3-decomp", "vf3port"), *path = NULL;
    if (folder && SDL_asprintf(&path, "%srecords.txt", folder) < 0) path = NULL;
    SDL_free(folder);
    return path;
}

void vf3_port_records_init(vf3_port_records *screen, bool remember)
{
    char *path = remember ? records_path() : NULL;
    char *text = path ? SDL_LoadFile(path, NULL) : NULL;
    *screen = (vf3_port_records){.remember = remember};
    vf3_records_read(&screen->records, text);
    SDL_free(text);
    SDL_free(path);
}

void vf3_port_records_keep(const vf3_port_records *screen)
{
    char text[VF3_RECORD_TEXT];
    if (!screen->remember) return;
    char *path = records_path();
    const int size = vf3_records_write(&screen->records, text, sizeof text);
    if (!path || size < 0 || !SDL_SaveFile(path, text, (size_t)size))
        fprintf(stderr, "vf3port: cannot keep the records: %s\n", SDL_GetError());
    SDL_free(path);
}

bool vf3_port_records_open(vf3_port_records *screen, SDL_Renderer *renderer,
                           const vf3_asset_pack *pack, bool history)
{
    if (!screen->pages[FRONT]) {
        loaded_asset file = {0};
        if (vf3_port_asset_load(pack, "CP_OPT.BIN", &file) != 0)
            return SDL_SetError("cannot read CP_OPT.BIN");
        for (unsigned i = 0; i < SDL_arraysize(screen->pages); ++i)
            screen->pages[i] = vf3_port_cells_page(renderer, &file, i * SIDE * SIDE * 2u, SIDE, SIDE, 0);
        vf3_port_assets_release(&file, 1);
        if (!screen->pages[FRONT] || !screen->pages[BOOK]) return false;
    }
    screen->history = history;
    screen->page = PAGE_TITLE;
    screen->line = LINE_HISTORY;
    screen->active = true;
    return true;
}

void vf3_port_records_free(vf3_port_records *screen)
{
    for (unsigned i = 0; i < SDL_arraysize(screen->pages); ++i)
        if (screen->pages[i]) SDL_DestroyTexture(screen->pages[i]);
}

const char *vf3_port_records_step(vf3_port_records *screen, uint32_t pressed)
{
    const bool choose = (pressed & (VF3_NATIVE_PUNCH | VF3_NATIVE_START)) != 0;
    if (pressed & VF3_NATIVE_KICK) screen->active = false;
    if (!screen->history) {
        const unsigned right = (pressed & VF3_NATIVE_MOVE_RIGHT) != 0, left = (pressed & VF3_NATIVE_MOVE_LEFT) != 0;
        screen->page = (screen->page + right + (PAGES - 1u) * left) % PAGES;
        /* The book keeps itself, so its first page has nothing but the way out. */
        if (choose && screen->page == PAGE_TITLE) screen->active = false;
        return NULL;
    }
    const unsigned down = (pressed & VF3_NATIVE_MOVE_FWD) != 0, up = (pressed & VF3_NATIVE_MOVE_BACK) != 0;
    if (down != up) {
        do screen->line = (screen->line + (down ? 1u : LINES - 1u)) % LINES;
        while (screen->line == LINE_ENDING && !screen->records.ending);
    }
    if (!choose) return NULL;
    if (screen->line == LINE_EXIT) screen->active = false;
    return screen->line == LINE_HISTORY ? "MOVIE_A.SFD" : screen->line == LINE_ENDING ? "MOVIE_B.SFD" : NULL;
}

/* ---- the picture, 0x0C083DE4 ---- */

typedef struct {
    uint8_t column, row;
    vf3_port_cell cell;
} piece;

/* 0x0C0F46A0 */
static const piece diagram[] = {
    {23, 2, {1, 31, 29, 19, 2}}, {19, 2, {1, 61, 16, 2, 2}}, {43, 2, {1, 61, 18, 2, 2}},
    {3, 3, {1, 0, 51, 56, 4}}, {3, 7, {1, 0, 55, 4, 9}}, {3, 16, {1, 4, 55, 4, 9}},
    {3, 25, {1, 8, 55, 4, 9}}, {3, 34, {1, 12, 55, 4, 9}}, {3, 43, {1, 16, 55, 4, 3}},
    {7, 7, {1, 24, 58, 8, 6}}, {7, 13, {1, 24, 58, 8, 6}}, {7, 19, {1, 24, 58, 8, 6}},
    {7, 25, {1, 24, 58, 8, 6}}, {7, 31, {1, 24, 58, 8, 6}}, {7, 37, {1, 24, 58, 8, 6}},
    {7, 43, {1, 24, 58, 8, 3}}, {15, 7, {1, 24, 58, 8, 6}}, {15, 13, {1, 24, 58, 8, 6}},
    {15, 19, {1, 24, 58, 8, 6}}, {15, 25, {1, 24, 58, 8, 6}}, {15, 31, {1, 24, 58, 8, 6}},
    {15, 37, {1, 24, 58, 8, 6}}, {15, 43, {1, 24, 58, 8, 3}}, {23, 7, {1, 24, 58, 8, 6}},
    {23, 13, {1, 24, 58, 8, 6}}, {23, 19, {1, 24, 58, 8, 6}}, {23, 25, {1, 24, 58, 8, 6}},
    {23, 31, {1, 24, 58, 8, 6}}, {23, 37, {1, 24, 58, 8, 6}}, {23, 43, {1, 24, 58, 8, 3}},
    {31, 7, {1, 24, 58, 8, 6}}, {31, 13, {1, 24, 58, 8, 6}}, {31, 19, {1, 24, 58, 8, 6}},
    {31, 25, {1, 24, 58, 8, 6}}, {31, 31, {1, 24, 58, 8, 6}}, {31, 37, {1, 24, 58, 8, 6}},
    {31, 43, {1, 24, 58, 8, 3}}, {39, 7, {1, 24, 58, 8, 6}}, {39, 13, {1, 24, 58, 8, 6}},
    {39, 19, {1, 24, 58, 8, 6}}, {39, 25, {1, 24, 58, 8, 6}}, {39, 31, {1, 24, 58, 8, 6}},
    {39, 37, {1, 24, 58, 8, 6}}, {39, 43, {1, 24, 58, 8, 3}}, {47, 7, {1, 24, 58, 8, 6}},
    {47, 13, {1, 24, 58, 8, 6}}, {47, 19, {1, 24, 58, 8, 6}}, {47, 25, {1, 24, 58, 8, 6}},
    {47, 31, {1, 24, 58, 8, 6}}, {47, 37, {1, 24, 58, 8, 6}}, {47, 43, {1, 24, 58, 8, 3}},
    {55, 7, {1, 32, 58, 4, 6}}, {55, 13, {1, 32, 58, 4, 6}}, {55, 19, {1, 32, 58, 4, 6}},
    {55, 25, {1, 32, 58, 4, 6}}, {55, 31, {1, 32, 58, 4, 6}}, {55, 37, {1, 32, 58, 4, 6}},
    {55, 43, {1, 24, 55, 4, 3}}
};
/* 0x0C0F484A */
static const piece ranking[] = {
    {17, 2, {1, 0, 14, 31, 2}}, {13, 2, {1, 61, 16, 2, 2}}, {50, 2, {1, 61, 18, 2, 2}},
    {1, 4, {1, 0, 17, 61, 3}}, {7, 7, {1, 0, 20, 55, 6}}, {7, 13, {1, 0, 20, 55, 6}},
    {7, 19, {1, 0, 20, 55, 6}}, {7, 25, {1, 0, 20, 55, 6}}, {7, 31, {1, 0, 20, 55, 6}},
    {7, 37, {1, 0, 20, 55, 6}}, {7, 43, {1, 0, 26, 55, 3}}, {1, 7, {1, 32, 14, 6, 3}},
    {1, 10, {1, 38, 14, 6, 3}}, {1, 13, {1, 32, 14, 6, 3}}, {1, 16, {1, 38, 14, 6, 3}},
    {1, 19, {1, 32, 14, 6, 3}}, {1, 22, {1, 38, 14, 6, 3}}, {1, 25, {1, 32, 14, 6, 3}},
    {1, 28, {1, 38, 14, 6, 3}}, {1, 31, {1, 32, 14, 6, 3}}, {1, 34, {1, 38, 14, 6, 3}},
    {1, 37, {1, 32, 14, 6, 3}}, {1, 40, {1, 38, 14, 6, 3}}, {1, 43, {1, 32, 14, 6, 3}}
};
/* 0x0C0F4802 */
static const piece totals[] = {
    {17, 2, {1, 0, 14, 31, 2}}, {13, 2, {1, 61, 16, 2, 2}}, {50, 2, {1, 61, 18, 2, 2}},
    {7, 4, {1, 0, 32, 51, 4}}, {7, 7, {1, 0, 35, 51, 6}}, {7, 13, {1, 0, 35, 51, 6}},
    {7, 19, {1, 0, 35, 51, 6}}, {7, 25, {1, 0, 35, 51, 6}}, {7, 31, {1, 0, 35, 51, 6}},
    {7, 37, {1, 0, 35, 51, 6}}, {7, 43, {1, 0, 41, 51, 3}}
};
/* 0x0C0F48E0 */
static const piece single[] = {
    {8, 2, {1, 61, 16, 2, 2}}, {52, 2, {1, 61, 18, 2, 2}}, {7, 4, {1, 0, 48, 50, 3}},
    {7, 7, {1, 51, 29, 13, 6}}, {7, 13, {1, 51, 29, 13, 6}}, {7, 19, {1, 51, 29, 13, 6}},
    {7, 25, {1, 51, 29, 13, 6}}, {7, 31, {1, 51, 29, 13, 6}}, {7, 37, {1, 51, 29, 13, 6}},
    {7, 43, {1, 40, 55, 14, 3}}, {20, 7, {1, 51, 36, 1, 6}}, {20, 13, {1, 51, 36, 1, 6}},
    {20, 19, {1, 51, 36, 1, 6}}, {20, 25, {1, 51, 36, 1, 6}}, {20, 31, {1, 51, 36, 1, 6}},
    {20, 37, {1, 51, 36, 1, 6}}, {21, 7, {0, 20, 9, 18, 6}}, {21, 13, {0, 20, 9, 18, 6}},
    {21, 19, {0, 20, 9, 18, 6}}, {21, 25, {0, 20, 9, 18, 6}}, {21, 31, {0, 20, 9, 18, 6}},
    {21, 37, {0, 20, 9, 18, 6}}, {39, 7, {0, 20, 9, 18, 6}}, {39, 13, {0, 20, 9, 18, 6}},
    {39, 19, {0, 20, 9, 18, 6}}, {39, 25, {0, 20, 9, 18, 6}}, {39, 31, {0, 20, 9, 18, 6}},
    {39, 37, {0, 20, 9, 18, 6}}, {21, 43, {1, 40, 58, 9, 4}}, {30, 43, {1, 40, 58, 9, 4}},
    {39, 43, {1, 40, 58, 9, 4}}, {48, 43, {1, 40, 58, 9, 4}}
};

/* The words of both first pages, as they are and as the chosen line. */
static const vf3_port_cell leave[2] = {{FRONT, 55, 27, 6, 2}, {FRONT, 55, 29, 6, 2}};
static const vf3_port_cell film[2][2] = {{{FRONT, 0, 3, 12, 3}, {FRONT, 0, 0, 12, 3}},
                                         {{FRONT, 22, 0, 10, 3}, {FRONT, 12, 0, 10, 3}}};
static const vf3_port_cell heading = {BOOK, 0, 0, 26, 3}, maker = {FRONT, 0, 12, 16, 13};

/* 0x0C0F49C8 */
static const char *const names[VF3_RECORD_FIGHTERS] = {
    "AKIRA", "JACKY", "SARAH", "KAGE", "LAU", "JEFFRY", "PAI", "WOLF", "SHUN", "DURAL", "LION", "AOI", "TAKA"
};

static bool print(const vf3_port_cells *v, unsigned column, unsigned row, const char *format, ...)
{
    char text[80];
    va_list values;
    va_start(values, format);
    SDL_vsnprintf(text, sizeof text, format, values);
    va_end(values);
    bool ok = true;
    for (const char *c = text; ok && *c; ++c, ++column) {
        const unsigned letter = (unsigned char)*c & 127u;
        const vf3_port_cell cell = {FONT, (uint8_t)(letter & 15u), (uint8_t)(LETTER_ROW + (letter >> 4)), 1, 1};
        if (letter != ' ') ok = vf3_port_cells_put(v, (float)column, (float)row, &cell, 1);
    }
    return ok;
}

static bool pieces(const vf3_port_cells *v, const piece *list, size_t count)
{
    bool ok = true;
    for (size_t i = 0; ok && i < count; ++i)
        ok = vf3_port_cells_put(v, list[i].column, list[i].row, &list[i].cell, 1);
    return ok;
}

/* Each against each, in percent of the matches won. */
static bool draw_diagram(const vf3_port_cells *v, const vf3_records *r)
{
    bool ok = pieces(v, diagram, SDL_arraysize(diagram));
    for (unsigned i = 0; ok && i < VF3_RECORD_FIGHTERS; ++i)
        for (unsigned j = 0; ok && j < VF3_RECORD_FIGHTERS; ++j) {
            if (i == j) continue;
            if (!r->wins[i][j] && !r->wins[j][i]) ok = print(v, 7 + 4 * j, 8 + 3 * i, " - ");
            else ok = print(v, 7 + 4 * j, 8 + 3 * i, "%3.0f", (double)vf3_records_rate(r->wins[i][j], r->fights[i][j]));
        }
    return ok;
}

static bool draw_ranking(const vf3_port_cells *v, const vf3_records *r)
{
    uint8_t order[VF3_RECORD_FIGHTERS];
    vf3_records_ranking(r, order);
    bool ok = pieces(v, ranking, SDL_arraysize(ranking));
    for (unsigned i = 0; ok && i < VF3_RECORD_FIGHTERS; ++i) {
        const vf3_record *f = &r->fighter[order[i]];
        const unsigned row = 8 + 3 * i;
        char rate[8] = "---.-";
        if (f->fights) SDL_snprintf(rate, sizeof rate, "%5.1f", (double)vf3_records_rate(f->wins, f->fights));
        ok = print(v, 3, row, "%2d", i + 1) && print(v, 8, row, "%s", names[order[i]]) &&
             print(v, 17, row, "%s  %6d %6d %6d   %6d   %4d", rate, f->fights, f->wins,
                   f->ended[VF3_RECORD_KNOCKOUT], f->ended[VF3_RECORD_RING_OUT], f->ended[VF3_RECORD_JUDGE]);
    }
    return ok;
}

static bool draw_totals(const vf3_port_cells *v, const vf3_records *r)
{
    bool ok = pieces(v, totals, SDL_arraysize(totals));
    for (unsigned i = 0; ok && i < VF3_RECORD_FIGHTERS; ++i) {
        const vf3_record *f = &r->fighter[i];
        ok = print(v, 9, 8 + 3 * i, "%s", names[i]) &&
             print(v, 17, 8 + 3 * i, "%6d      %5.1f    %3d  hit       %3d %s", f->used,
                   (double)vf3_records_use(r, (uint8_t)i), f->hits, f->damage, f->damage >= 200 ? "  `" : "");
    }
    return ok;
}

static bool draw_single(const vf3_port_cells *v, const vf3_records *r, unsigned kind)
{
    bool ok = pieces(v, single, SDL_arraysize(single)) && print(v, 11, 3, "%s", names[kind]) &&
              print(v, 22, 3, "STRAIGHT WIN %3d", r->fighter[kind].straight) &&
              print(v, 43, 3, "%2d/13", kind + 1);
    for (unsigned i = 0; ok && i < VF3_RECORD_FIGHTERS; ++i) {
        const unsigned fights = r->fights[kind][i], wins = r->wins[kind][i];
        char rate[8] = "---.-";
        if (fights) SDL_snprintf(rate, sizeof rate, "%5.1f", (double)vf3_records_rate(wins, fights));
        ok = print(v, 9, 8 + 3 * i, "%s", names[i]) &&
             print(v, 23, 8 + 3 * i, "%s   %6d   %6d   %6d", rate, fights, wins, fights - wins);
    }
    return ok;
}

bool vf3_port_records_draw(const vf3_port_records *screen, SDL_Renderer *renderer,
                           SDL_Texture *font, int width, int height)
{
    static const uint16_t sizes[][2] = {{SIDE, SIDE}, {SIDE, SIDE}, {FONT_SIDE, FONT_SIDE}};
    SDL_Texture *const pages[] = {screen->pages[FRONT], screen->pages[BOOK], font};
    const vf3_port_cells v = vf3_port_cells_view(renderer, pages, sizes, width, height);
    if (screen->history) {
        bool ok = vf3_port_cells_put(&v, 24, 10, &film[0][screen->line == LINE_HISTORY], 1);
        if (screen->records.ending) ok = ok && vf3_port_cells_put(&v, 25, 14, &film[1][screen->line == LINE_ENDING], 1);
        return ok && vf3_port_cells_put(&v, 27, 18, &leave[screen->line == LINE_EXIT], 1) &&
               vf3_port_cells_put(&v, 40, 31, &maker, 1);
    }
    switch (screen->page) {
    case PAGE_TITLE:
        return vf3_port_cells_put(&v, 19, 14, &heading, 1) && vf3_port_cells_put(&v, 29, 32, &leave[1], 1);
    case PAGE_DIAGRAM: return draw_diagram(&v, &screen->records);
    case PAGE_RANKING: return draw_ranking(&v, &screen->records);
    case PAGE_TOTALS: return draw_totals(&v, &screen->records);
    default: return draw_single(&v, &screen->records, screen->page - PAGE_FIRST);
    }
}
