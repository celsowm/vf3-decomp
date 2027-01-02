/* The game's 2D screens: cells of its picture pages on a grid of 62 by 48. */
#ifndef VF3_NATIVE_PORT_CELLS_H
#define VF3_NATIVE_PORT_CELLS_H

#include "native_port_assets.h"

#include <SDL3/SDL.h>

/* A cell of the table at 0x0C11ABB0: the page, then x, y, width and height in
 * units of eight texels. */
typedef struct {
    uint8_t page, x, y, w, h;
} vf3_port_cell;

typedef struct {
    SDL_Renderer *renderer;
    SDL_Texture *const *pages;
    const uint16_t (*sizes)[2]; /* of the pages, in the game's texels */
    float left, sx, sy;
} vf3_port_cells;

vf3_port_cells vf3_port_cells_view(SDL_Renderer *renderer, SDL_Texture *const *pages,
                                   const uint16_t (*sizes)[2], int width, int height);
/* A page of a CP_*.BIN file; `format` is the PowerVR pixel format. */
SDL_Texture *vf3_port_cells_page(SDL_Renderer *renderer, const loaded_asset *file, size_t offset,
                                 unsigned width, unsigned height, unsigned format);
/* 0x0C081CE8: a cell at a column and row, as bright as `light`. */
bool vf3_port_cells_put(const vf3_port_cells *view, float column, float row,
                        const vf3_port_cell *cell, float light);

#endif
