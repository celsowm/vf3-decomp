#include "native_port_training.h"
#include "native_port_cells.h"
#include "native_port_movelist.h"

#include <string.h>

enum { ART = 0, WORDS = 1, FIRST = 0x4320, LAST = 0x4382 };
static const uint16_t sizes[][2] = {{512, 512}, {512, 256}};

/* 0x0C11ABB0, from cell 0x4320. */
static const vf3_port_cell cells[LAST - FIRST + 1] = {
    {0, 0, 1, 8, 48}, {0, 9, 28, 27, 3}, {0, 9, 32, 43, 3}, {0, 9, 36, 40, 3},
    {0, 9, 40, 9, 6}, {0, 19, 40, 9, 6}, {0, 29, 40, 9, 7}, {0, 9, 48, 11, 10},
    {0, 21, 48, 10, 13}, {0, 32, 48, 11, 10}, {0, 9, 1, 9, 6}, {0, 18, 1, 9, 6},
    {0, 27, 1, 9, 6}, {0, 36, 1, 9, 6}, {0, 45, 1, 9, 6}, {0, 54, 1, 9, 6},
    {0, 9, 7, 9, 6}, {0, 18, 7, 9, 6}, {0, 27, 7, 9, 6}, {0, 36, 7, 9, 6},
    {0, 45, 7, 9, 6}, {0, 54, 7, 9, 6}, {0, 9, 13, 8, 7}, {0, 17, 13, 8, 7},
    {0, 25, 13, 8, 7}, {0, 33, 13, 8, 7}, {0, 41, 13, 8, 7}, {0, 49, 13, 8, 7},
    {0, 9, 20, 8, 7}, {0, 17, 20, 8, 7}, {0, 25, 20, 8, 7}, {0, 33, 20, 8, 7},
    {0, 41, 20, 8, 7}, {0, 49, 20, 8, 7}, {0, 52, 28, 8, 7}, {0, 52, 36, 9, 6},
    {0, 9, 1, 54, 12}, {0, 9, 13, 48, 7}, {0, 9, 20, 48, 7}, {1, 0, 0, 17, 2},
    {1, 0, 2, 17, 2}, {1, 0, 4, 17, 2}, {1, 0, 6, 17, 2}, {1, 0, 8, 17, 2},
    {1, 0, 10, 17, 2}, {1, 0, 12, 17, 2}, {1, 0, 14, 17, 2}, {1, 0, 16, 17, 2},
    {1, 0, 18, 17, 2}, {1, 0, 20, 17, 2}, {1, 0, 22, 17, 2}, {1, 17, 10, 9, 2},
    {1, 26, 10, 1, 2}, {1, 27, 10, 4, 2}, {1, 31, 10, 4, 2}, {1, 17, 12, 9, 2},
    {1, 17, 14, 9, 2}, {1, 17, 16, 9, 2}, {1, 17, 18, 9, 2}, {1, 17, 0, 36, 3},
    {1, 20, 0, 3, 3}, {1, 23, 0, 25, 2}, {1, 17, 3, 24, 2}, {1, 41, 3, 11, 2},
    {1, 17, 5, 11, 2}, {1, 28, 5, 8, 2}, {1, 36, 5, 10, 2}, {1, 17, 7, 9, 2},
    {1, 26, 7, 11, 2}, {1, 37, 7, 9, 2}, {1, 35, 10, 22, 2}, {1, 35, 14, 21, 3},
    {1, 35, 17, 12, 2}, {1, 0, 27, 3, 3}, {1, 3, 27, 3, 3}, {1, 6, 27, 3, 3},
    {1, 35, 12, 7, 2}, {1, 42, 12, 5, 2}, {1, 47, 12, 11, 2}, {1, 5, 24, 55, 2},
    {1, 5, 24, 5, 2}, {1, 10, 24, 5, 2}, {1, 15, 24, 5, 2}, {1, 20, 24, 5, 2},
    {1, 25, 24, 5, 2}, {1, 30, 24, 5, 2}, {1, 35, 24, 5, 2}, {1, 40, 24, 5, 2},
    {1, 45, 24, 5, 2}, {1, 50, 24, 5, 2}, {1, 0, 24, 5, 2}, {1, 17, 20, 5, 2},
    {1, 22, 20, 8, 2}, {1, 30, 20, 9, 2}, {1, 35, 17, 6, 2}, {1, 41, 17, 6, 2},
    {1, 10, 26, 13, 3}, {1, 23, 26, 13, 3}, {1, 10, 29, 49, 2}
};

/* A place of the screen as the game writes it: the row, seven bits up, and
 * twice the column. */
static bool put(const vf3_port_cells *view, unsigned at, unsigned number, float light)
{
    return vf3_port_cells_put(view, (float)(at >> 1 & 63u), (float)(at >> 7), &cells[number - FIRST], light);
}

static bool put_at(const vf3_port_cells *view, int column, int row, unsigned number)
{
    return vf3_port_cells_put(view, (float)column, (float)row, &cells[number - FIRST], 1);
}

bool vf3_port_training_open(vf3_port_training *screen, SDL_Renderer *renderer,
                            const vf3_asset_pack *pack)
{
    static const struct { const char *name; unsigned format; } files[] = {{"CP_PRC.BIN", 2}, {"CP_PRCS.BIN", 2}};
    for (unsigned i = 0; i < SDL_arraysize(files); ++i) {
        loaded_asset file = {0};
        if (screen->pages[i]) continue;
        if (vf3_port_asset_load(pack, files[i].name, &file) != 0)
            return SDL_SetError("cannot read %s", files[i].name);
        screen->pages[i] = vf3_port_cells_page(renderer, &file, 0, sizes[i][0], sizes[i][1], files[i].format);
        vf3_port_assets_release(&file, 1);
        if (!screen->pages[i]) return false;
    }
    vf3_training_open(&screen->choice);
    screen->choosing = true;
    screen->on = screen->paused = false;
    return true;
}

void vf3_port_training_free(vf3_port_training *screen)
{
    for (unsigned i = 0; i < SDL_arraysize(screen->pages); ++i)
        if (screen->pages[i]) SDL_DestroyTexture(screen->pages[i]);
}

/* ---- the choice, 0x0C08230C ---- */

/* 0x0C0F4540 and 0x0C0F4574: the pictures of the fighters and the stages. */
static const uint16_t face_cells[] = {
    0x432A, 0x4331, 0x4330, 0x432F, 0x432C, 0x432E, 0x432B, 0x432D, 0x4332, 0x4343, 0x4333, 0x4334, 0x4335
};
static const uint16_t stage_cells[] = {
    0x433A, 0x433A, 0x4342, 0x4342, 0x4339, 0x433B, 0x433F, 0x433C, 0x433E, 0x4337, 0x433D, 0x433D,
    0x4338, 0x4341, 0x4336, 0x4340
};
/* 0x0C1104AE and 0x0C0F4680: where they stand. */
static const uint8_t face_places[][2] = {
    {0, 0}, {1, 1}, {0, 1}, {5, 0}, {2, 0}, {4, 0}, {1, 0}, {3, 0}, {2, 1}, {0, 0}, {3, 1}, {4, 1}, {5, 1}
};
static const uint8_t stage_places[][2] = {
    {0, 0}, {32, 0}, {48, 0}, {0, 0}, {24, 0}, {40, 0}, {28, 7}, {4, 7}, {20, 7}, {8, 0}, {0, 0},
    {12, 7}, {16, 0}, {44, 7}, {0, 0}, {36, 7}
};
/* 0x0C0F45E8 and 0x0C0F45B4: the order they fly in; 0x0C0F4618: how fast, and
 * when each starts. */
static const uint8_t face_order[VF3_TRAIN_FACES] = {0, 2, 6, 1, 4, 8, 7, 10, 5, 11, 3, 12};
static const uint8_t stage_order[] = {14, 7, 9, 11, 12, 8, 4, 6, 1, 15, 5, 13, 2};
static const uint8_t flights[][2] = {
    {2, 20}, {2, 21}, {3, 16}, {3, 17}, {4, 13}, {5, 12}, {5, 9}, {5, 8}, {6, 4}, {6, 5}, {7, 1}, {8, 0}, {8, 0}
};

static bool draw_faces(const vf3_port_cells *view, const vf3_training_choice *choice, int time)
{
    bool ok = true;
    for (unsigned i = 0; ok && i < SDL_arraysize(face_order); ++i) {
        const unsigned kind = face_order[i];
        const bool from_right = choice->page == VF3_TRAIN_COM;
        const uint8_t *flight = flights[from_right ? SDL_arraysize(face_order) - 1u - i : i];
        const int since = time - flight[1], place = face_places[kind][0] * 9 + 4;
        if (since < 0) continue;
        const int column = from_right ? SDL_max(place, 56 + (flights[i][0] - 10) * since)
                                      : SDL_min(place, flight[0] * since - 9);
        ok = put_at(view, column, face_places[kind][1] * 6 + 14, face_cells[kind]);
    }
    return ok;
}

static bool draw_stages(const vf3_port_cells *view, const vf3_training_choice *choice, int time)
{
    const bool leaves = choice->page == VF3_TRAIN_CHOSEN;
    bool ok = true;
    for (unsigned i = 0; ok && i < SDL_arraysize(stage_order); ++i) {
        const unsigned stage = stage_order[i];
        const int since = time - flights[i][1], place = stage_places[stage][0] + 4;
        if (since < 0 && !leaves) continue;
        const int column = leaves ? place + flights[SDL_arraysize(stage_order) - 1u - i][0] * SDL_max(since, 0)
                                  : SDL_min(place, flights[i][0] * since - 8);
        if (column < 57) ok = put_at(view, column, stage_places[stage][1] + 14, stage_cells[stage]);
    }
    return ok;
}

static unsigned kind_of(uint8_t costume) { return costume % VF3_TRAIN_ALTERNATE; }

bool vf3_port_training_draw_choice(const vf3_port_training *screen, SDL_Renderer *renderer,
                                   int width, int height)
{
    /* For each page: what it asks, where, the frame around the cursor and the
     * frame below that is being filled. */
    static const struct { uint16_t title_at, title, cursor, label_at, label, picture_at; } pages[] = {
        {0x416, 0x4322, 0x4324, 0xE98, 0x4327, 0xF1A}, {0x416, 0x4323, 0x4325, 0xECE, 0x4329, 0xF50},
        {0x424, 0x4321, 0x4326, 0xEB4, 0x4328, 0xF36}
    };
    const vf3_training_choice *choice = &screen->choice;
    const vf3_port_cells view = vf3_port_cells_view(renderer, screen->pages, sizes, width, height);
    const unsigned page = choice->page;
    const int time = VF3_TRAIN_WAIT - choice->wait;
    const bool waits = choice->wait != 0, lit = waits || !(screen->fields & 16u);
    const int rise = page == VF3_TRAIN_CHOSEN ? -(time / 2) : 0;
    bool ok = true;
    /* The game stops at the eighth strip; a wide window has room for more. */
    for (int i = -2; ok && i < 10; ++i) ok = put_at(&view, 8 * i, 0, 0x4320);
    ok = ok && (page < VF3_TRAIN_STAGE ? draw_faces(&view, choice, time) : draw_stages(&view, choice, time));
    for (unsigned i = 0; ok && i < SDL_arraysize(pages); ++i) {
        const bool now = i == page;
        const unsigned picture = i == VF3_TRAIN_STAGE ? stage_cells[choice->stage]
                                                      : face_cells[kind_of(choice->costume[i])];
        const int column = (int)(pages[i].picture_at >> 1 & 63u), row = (int)(pages[i].picture_at >> 7) + rise;
        if (i < page || (now && !waits)) ok = put_at(&view, column, row, picture);
        if (ok && (!now || lit))
            ok = put_at(&view, (int)(pages[i].label_at >> 1 & 63u), (int)(pages[i].label_at >> 7) + rise,
                        pages[i].label);
        if (!ok || !now || !lit) continue;
        ok = put(&view, pages[i].title_at, pages[i].title, 1);
        if (!ok || waits) continue;
        const unsigned kind = page == VF3_TRAIN_STAGE ? 0 : kind_of(choice->costume[page]);
        if (page == VF3_TRAIN_STAGE)
            ok = put_at(&view, stage_places[choice->stage][0] + 4, stage_places[choice->stage][1] + 14, pages[i].cursor);
        else if (kind != VF3_TRAIN_DURAL)
            ok = put_at(&view, face_places[kind][0] * 9 + 4, face_places[kind][1] * 6 + 14, pages[i].cursor);
    }
    return ok;
}

/* ---- over the fight ---- */

enum { ZERO = 0x4370, AUTO = 0x437A, LEVEL_WORDS = 0x4368 };

static bool number(const vf3_port_cells *view, int column, int row, unsigned value)
{
    bool ok = true;
    if (value > 99u) ok = put_at(view, column, row, ZERO + value / 100u % 10u);
    if (ok && value > 9u) ok = put_at(view, column + 2, row, ZERO + value / 10u % 10u);
    return ok && put_at(view, column + 4, row, ZERO + value % 10u);
}

/* 0x0C07BA28: the best combination and the last one of each side. */
static bool draw_counters(const vf3_port_cells *view, const vf3_training *training, int width)
{
    const SDL_FRect band = {0, 0, (float)width, 8.0f * 6.5f * view->sy};
    bool ok = SDL_SetRenderDrawBlendMode(view->renderer, SDL_BLENDMODE_BLEND)
        && SDL_SetRenderDrawColor(view->renderer, 0, 0, 0, 102) && SDL_RenderFillRect(view->renderer, &band);
    for (int side = 0; ok && side < 2; ++side)
        ok = put_at(view, 1 + 40 * side, 2, 0x4380) && put_at(view, 1 + 40 * side, 4, 0x4381)
            && number(view, 13 + 40 * side, 2, training->most[side])
            && number(view, 13 + 40 * side, 4, training->damage[side]);
    if (!ok) return false;
    if (training->level == VF3_TRAIN_LEVEL_AUTO)
        return put_at(view, 21, 3, LEVEL_WORDS) && put_at(view, 33, 3, AUTO)
            && put_at(view, 37, 3, ZERO + 1u + training->reached);
    return put_at(view, 23, 3, LEVEL_WORDS) && put_at(view, 35, 3, ZERO + training->level);
}

/* 0x0C07E284 */
static bool draw_page(const vf3_port_cells *view, const vf3_training *training, unsigned fields)
{
    static const struct { uint16_t at, cell; } words[] = {
        {0x424, 0x435E}, {0x5A6, 0x4360}, {0x53C, 0x436A}, {0x5C2, 0x4361},
        {0x718, 0x435B}, {0x8A6, 0x4360}, {0x83C, 0x436B}, {0x8C2, 0x4361}
    };
    static const uint16_t often[] = {0x4353, 0x4357, 0x4358, 0x4359, 0x435A};
    const uint16_t values[VF3_TRAIN_LINES] = {
        training->commands ? 0x4355 : 0x4356,
        training->level == VF3_TRAIN_LEVEL_AUTO ? AUTO : (uint16_t)(ZERO + training->level),
        (uint16_t)(0x4347 + training->attack), often[training->frequency]
    };
    static const uint16_t names[VF3_TRAIN_LINES][2] = {{0x4366}, {LEVEL_WORDS}, {0x436C, 0x436D}, {0x436C, 0x436E}};
    bool ok = true;
    for (unsigned i = 0; ok && i < SDL_arraysize(words); ++i) ok = put(view, words[i].at, words[i].cell, 1);
    for (unsigned i = 0; ok && i < VF3_TRAIN_LINES; ++i) {
        const unsigned row = (26u + 4u * i) << 7;
        const float light = i >= vf3_training_lines(training) ? 0 : i == training->line ? 1 : 0.3f;
        if (light == 0) break; /* black on black */
        ok = put(view, row | 13u << 1, names[i][0], light)
            && (!names[i][1] || put(view, row | 20u << 1, names[i][1], light))
            && put(view, row | 36u << 1, 0x4354, light) && put(view, row | 38u << 1, values[i], light);
    }
    float glow = (float)(fields % 100u) * 0.02f;
    if (glow >= 1) glow = 2 - glow;
    return ok && put(view, 0x150C, 0x4382, SDL_min(glow + 0.25f, 1));
}

bool vf3_port_training_draw(const vf3_port_training *screen, SDL_Renderer *renderer,
                            SDL_Texture *icons, SDL_Texture *letters, int width, int height)
{
    const vf3_port_cells view = vf3_port_cells_view(renderer, screen->pages, sizes, width, height);
    const vf3_training *training = &screen->training;
    if (screen->paused) {
        const SDL_FRect all = {0, 0, (float)width, (float)height};
        return SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND)
            && SDL_SetRenderDrawColor(renderer, 0, 0, 0, 176) && SDL_RenderFillRect(renderer, &all)
            && draw_counters(&view, training, width) && draw_page(&view, training, screen->fields);
    }
    if (!draw_counters(&view, training, width)) return false;
    for (unsigned i = 0; training->commands && i < VF3_TRAIN_INPUTS && training->inputs[i].fields; ++i)
        vf3_port_movelist_pad(renderer, icons, letters, 16.0f, 8.0f * (44.0f - 2.0f * (float)i) * view.sy,
                              training->inputs[i].pad, training->inputs[i].fields);
    return true;
}
