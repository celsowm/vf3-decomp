#include "native_port_stage_select.h"
#include "fight.h"
#include "native_port_cells.h"

#include <stdio.h>

enum { SIDE = 512, TIME = 0x2BF, UPPER = 6, LOWER = 7, OPENING = 7, BOARD = 0, VIEW = 1 };

/* 0x0C112228: the stages as they stand on the screen. */
static const uint8_t stages[VF3_PORT_STAGES] = {14, 9, 12, 4, 1, 5, 2, 7, 11, 8, 6, 15, 13};
/* Their names, cells 0x4142 to 0x414E by 0x0C11226A. */
static const vf3_port_cell names[VF3_PORT_STAGES] = {
    {BOARD, 0, 36, 8, 7}, {BOARD, 8, 36, 8, 7}, {BOARD, 16, 36, 8, 7}, {BOARD, 24, 36, 8, 7},
    {BOARD, 32, 36, 8, 7}, {BOARD, 40, 36, 8, 7}, {BOARD, 56, 36, 8, 7}, {BOARD, 48, 36, 8, 7},
    {BOARD, 0, 43, 8, 7}, {BOARD, 8, 43, 8, 7}, {BOARD, 16, 43, 8, 7}, {BOARD, 24, 43, 8, 7},
    {BOARD, 32, 43, 8, 7}
};
/* Cells 0x4135 to 0x4141. */
static const vf3_port_cell faces[] = {
    {BOARD, 0, 24, 9, 6}, {BOARD, 0, 30, 9, 6}, {BOARD, 54, 24, 9, 6}, {BOARD, 45, 24, 9, 6},
    {BOARD, 18, 24, 9, 6}, {BOARD, 36, 24, 9, 6}, {BOARD, 9, 24, 9, 6}, {BOARD, 27, 24, 9, 6},
    {BOARD, 9, 30, 9, 6}, {BOARD, 0, 57, 9, 6}, {BOARD, 18, 30, 9, 6}, {BOARD, 27, 30, 9, 6},
    {BOARD, 36, 30, 9, 6}
};
static const vf3_port_cell heading = {BOARD, 0, 0, 62, 9}, tray = {BOARD, 0, 9, 62, 15};
static const vf3_port_cell challenger = {BOARD, 45, 30, 9, 1}, request = {BOARD, 0, 53, 60, 4};
static const vf3_port_cell cursors[2] = {{BOARD, 40, 43, 8, 7}, {BOARD, 48, 43, 8, 7}};

uint8_t vf3_port_stage_in_turn(unsigned match)
{
    static const uint8_t order[16] = {1, 4, 5, 6, 7, 8, 9, 12, 13, 2, 15, 11, 14, 1, 6, 12};
    return order[match & 15u];
}

static unsigned place(const vf3_port_stage_select *select)
{
    return select->row * UPPER + select->column;
}

bool vf3_port_stage_select_open(vf3_port_stage_select *select, SDL_Renderer *renderer,
                                const vf3_asset_pack *pack, const uint8_t kinds[2], unsigned chooser)
{
    for (unsigned i = 0; i <= VF3_PORT_STAGES; ++i) {
        SDL_Texture **page = i ? &select->views[i - 1u] : &select->board;
        char name[16] = "CP_SELST.BIN";
        loaded_asset file = {0};
        if (*page) continue;
        if (i) snprintf(name, sizeof name, "CP_ST%02X.BIN", stages[i - 1u]);
        if (vf3_port_asset_load(pack, name, &file) != 0) return SDL_SetError("cannot read %s", name);
        /* The views are compressed 5:6:5 pictures. */
        *page = vf3_port_cells_page(renderer, &file, 0, SIDE, SIDE, i ? 0x201 : 0);
        vf3_port_assets_release(&file, 1);
        if (!*page) return false;
    }
    select->kinds[0] = kinds[0];
    select->kinds[1] = kinds[1];
    select->chooser = chooser;
    select->row = select->column = select->fields = 0;
    select->fields_left = TIME;
    select->opened = 0;
    select->active = true;
    return true;
}

void vf3_port_stage_select_free(vf3_port_stage_select *select)
{
    if (select->board) SDL_DestroyTexture(select->board);
    for (unsigned i = 0; i < VF3_PORT_STAGES; ++i)
        if (select->views[i]) SDL_DestroyTexture(select->views[i]);
}

uint8_t vf3_port_stage_select_step(vf3_port_stage_select *select, uint32_t pressed)
{
    const unsigned before = place(select);
    ++select->fields;
    if (pressed & VF3_NATIVE_MOVE_BACK) select->row = 0;
    if (pressed & VF3_NATIVE_MOVE_FWD) select->row = 1;
    /* The lower row has one more. */
    const unsigned count = select->row ? LOWER : UPPER;
    if (select->column >= count) select->column = 0;
    if (pressed & VF3_NATIVE_MOVE_RIGHT) select->column = (select->column + 1u) % count;
    if (pressed & VF3_NATIVE_MOVE_LEFT) select->column = (select->column + count - 1u) % count;
    if (select->opened < OPENING) ++select->opened;
    if (place(select) != before) select->opened = 0;
    if (!--select->fields_left || (pressed & (VF3_NATIVE_PUNCH | VF3_NATIVE_KICK | VF3_NATIVE_START))) {
        select->active = false;
        return stages[place(select)];
    }
    return 0;
}

bool vf3_port_stage_select_draw(const vf3_port_stage_select *select, SDL_Renderer *renderer,
                                int width, int height)
{
    static const uint16_t sizes[][2] = {{SIDE, SIDE}, {SIDE, SIDE}};
    SDL_Texture *const pages[] = {select->board, select->views[place(select)]};
    const vf3_port_cells v = vf3_port_cells_view(renderer, pages, sizes, width, height);
    const float side = select->chooser ? 19 : 4;
    /* The view opens from the middle to both sides. */
    const uint8_t half = (uint8_t)SDL_min(31u, 4u * select->opened + 4u);
    const vf3_port_cell left = {VIEW, (uint8_t)(31u - half), 0, half, 24}, right = {VIEW, 31, 0, half, 24};
    const unsigned seconds = select->fields_left >> 6;
    const vf3_port_cell tens = {BOARD, (uint8_t)(3u * (seconds / 10u)), 50, 3, 3};
    const vf3_port_cell ones = {BOARD, (uint8_t)(3u * (seconds % 10u)), 50, 3, 3};
    const float column = (float)(8u * select->column + (select->row ? 3u : 7u));
    const float row = (float)(33u + 7u * select->row);
    bool ok = vf3_port_cells_put(&v, 0, 0, &heading, 1) && vf3_port_cells_put(&v, 0, 33, &tray, 1) &&
              vf3_port_cells_put(&v, 4, 2, &faces[select->kinds[0]], 1) &&
              vf3_port_cells_put(&v, 19, 2, &faces[select->kinds[1]], 1) &&
              vf3_port_cells_put(&v, side, 7, &challenger, 1) &&
              vf3_port_cells_put(&v, 47, 5, &tens, 1) && vf3_port_cells_put(&v, 50, 5, &ones, 1) &&
              vf3_port_cells_put(&v, (float)left.x, 9, &left, 1) &&
              vf3_port_cells_put(&v, 31, 9, &right, 1) &&
              vf3_port_cells_put(&v, column, row, &names[place(select)], 1);
    if (select->fields & 8u) ok = ok && vf3_port_cells_put(&v, column, row, &cursors[select->chooser], 1);
    if (select->fields & 16u) ok = ok && vf3_port_cells_put(&v, 1, 28, &request, 1);
    return ok;
}
