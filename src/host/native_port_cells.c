#include "native_port_cells.h"
#include "pvr_texture.h"

#include <stdlib.h>

vf3_port_cells vf3_port_cells_view(SDL_Renderer *renderer, SDL_Texture *const *pages,
                                   const uint16_t (*sizes)[2], int width, int height)
{
    const float scale = (float)height / 480.0f;
    return (vf3_port_cells){renderer, pages, sizes, ((float)width - 640.0f * scale) * 0.5f,
                            1.29f * scale, 1.25f * scale};
}

SDL_Texture *vf3_port_cells_page(SDL_Renderer *renderer, const loaded_asset *file, size_t offset,
                                 unsigned width, unsigned height, unsigned format)
{
    const PolTextureDesc desc = { .width = (uint16_t)width, .height = (uint16_t)height,
                                  .raw_flags = 0x100u | format, .data_offset = (uint32_t)offset };
    uint32_t *pixels = malloc((size_t)width * height * sizeof *pixels);
    SDL_Texture *texture = NULL;
    if (pixels && vf3_pvr_texture_decode(file->data, file->size, &desc, pixels, (size_t)width * height) == 0)
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC,
                                    (int)width, (int)height);
    if (texture && (!SDL_UpdateTexture(texture, NULL, pixels, (int)(width * sizeof *pixels))
                    || !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND)
                    || !SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_PIXELART))) {
        SDL_DestroyTexture(texture);
        texture = NULL;
    }
    free(pixels);
    return texture;
}

bool vf3_port_cells_put(const vf3_port_cells *view, float column, float row,
                        const vf3_port_cell *cell, float light)
{
    const float width = view->sizes[cell->page][0], height = view->sizes[cell->page][1];
    const float x0 = view->left + 8.0f * column * view->sx, x1 = x0 + 8.0f * cell->w * view->sx;
    const float y0 = 8.0f * row * view->sy, y1 = y0 + 8.0f * cell->h * view->sy;
    /* Half a texel in, or the filter takes in what stands next to the cell. */
    const float u0 = (8.0f * cell->x + 0.5f) / width, u1 = u0 + (8.0f * cell->w - 1.0f) / width;
    const float v0 = 1.0f - (8.0f * cell->y + 0.5f) / height, v1 = v0 - (8.0f * cell->h - 1.0f) / height;
    const SDL_FColor color = {light, light, light, 1};
    const SDL_Vertex corners[] = {
        {{x0, y0}, color, {u0, v0}}, {{x1, y0}, color, {u1, v0}},
        {{x0, y1}, color, {u0, v1}}, {{x1, y1}, color, {u1, v1}}
    };
    const int order[] = {0, 1, 2, 1, 3, 2};
    return SDL_RenderGeometry(view->renderer, view->pages[cell->page], corners, 4, order, 6);
}
