#ifndef VF3_NATIVE_PORT_HUD_H
#define VF3_NATIVE_PORT_HUD_H

#include <SDL3/SDL.h>
#include "fight.h"

SDL_Texture *vf3_port_hud_load(SDL_Renderer *renderer, const void *data, size_t size,
                              bool digits);
void vf3_port_hud_status(SDL_Renderer *renderer, SDL_Texture *atlas, SDL_Texture *font,
    const vf3_native_fight *fight, unsigned seconds, int width, int height);

#endif
