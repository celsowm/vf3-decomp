#ifndef VF3_FIGHTER_RASTER_D3D11_H
#define VF3_FIGHTER_RASTER_D3D11_H

#include "fighter_view.h"

vf3_d3d11_raster *vf3_d3d11_raster_create(SDL_Renderer *renderer, int width, int height);
void vf3_d3d11_raster_destroy(vf3_d3d11_raster *gpu);
void vf3_d3d11_raster_clear(vf3_d3d11_raster *gpu);
/* Drop the texel copies.  They are keyed by the address of the texture, so
 * freed views must not stay here. */
void vf3_d3d11_raster_forget_textures(vf3_d3d11_raster *gpu);
void vf3_d3d11_raster_triangle(vf3_d3d11_raster *gpu, const SDL_Vertex vertices[3],
    const float depth[3], const vf3_fighter_texture *texture,
    bool ignore_alpha, bool translucent, bool receives_shadow,
    unsigned mirror);
void vf3_d3d11_raster_shadow_begin(vf3_d3d11_raster *gpu);
void vf3_d3d11_raster_shadow_triangle(vf3_d3d11_raster *gpu, const float vertices[3][3]);
void vf3_d3d11_raster_shadow_close(vf3_d3d11_raster *gpu, bool exclude);
void vf3_d3d11_raster_shadow_apply(vf3_d3d11_raster *gpu, float factor);
bool vf3_d3d11_raster_draw(vf3_d3d11_raster *gpu, SDL_Renderer *renderer,
    const vf3_fighter_fog_state *fog);

#endif
