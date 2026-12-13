#ifndef VF3_FIGHTER_VIEW_INTERNAL_H
#define VF3_FIGHTER_VIEW_INTERNAL_H

#include "fighter_view.h"
#include <math.h>

/* Shared projection constants for the 640x480 aperture in the SDL view. */
static const float stage_center_x = 480.0f;
static const float stage_center_y = 270.0f;
static const float stage_focal_x = 831.0015f;
static const float stage_focal_y = 805.0326f;
static const float stage_near = 0.0039615f;

static inline float retail_light(const float light[3], float x, float y, float z)
{
    const float diffuse = light[0] * x + light[1] * y + light[2] * z;
    return fminf(1.0f, 0.5f + fmaxf(0.0f, diffuse));
}

static inline void stage_view_vector(float x, float y, float z, float view[3])
{
    view[0] = 0.7429438f * x - 0.6693538f * z;
    view[1] = -0.1143076f * x + 0.9853104f * y - 0.1268747f * z;
    view[2] = -0.6595213f * x - 0.1707730f * y - 0.7320302f * z;
}

bool vf3_view_isp_culled(const vf3_fighter_view *view, uint32_t index,
    const SDL_Vertex *a, const SDL_Vertex *b, const SDL_Vertex *c, int mirror);
void vf3_view_raster_triangle(vf3_fighter_raster *raster, const vf3_fighter_texture *texture,
    bool ignore_texture_alpha, bool translucent, const SDL_Vertex *a, const SDL_Vertex *b,
    const SDL_Vertex *c, float za, float zb, float zc);
bool vf3_view_queue_translucent_triangle(vf3_fighter_raster *raster,
    const vf3_fighter_texture *texture, bool ignore_texture_alpha,
    const SDL_Vertex *a, const SDL_Vertex *b, const SDL_Vertex *c,
    float za, float zb, float zc);

#endif
