#ifndef VF3_NATIVE_PORT_PRESENTATION_H
#define VF3_NATIVE_PORT_PRESENTATION_H
#include "native_port_assets.h"
#include "fighter_view.h"
#include <SDL3/SDL.h>
SDL_Texture *vf3_port_load_stage_sky(SDL_Renderer *renderer, const uint8_t *data, size_t size);
bool vf3_port_load_title_stage(SDL_Renderer *renderer, const vf3_asset_pack *pack,
    vf3_fighter_raster *raster, vf3_fighter_view *arena, vf3_fighter_view *environment,
    SDL_Texture **sky);
int vf3_port_play_opening_logo(SDL_Renderer *renderer, const vf3_asset_pack *pack);
void vf3_port_draw_stage_sky(SDL_Renderer *renderer, SDL_Texture *const textures[2],
    const vf3_camera_filter *camera, uint8_t stage, uint64_t tick, float fog, uint32_t tint);
#endif
