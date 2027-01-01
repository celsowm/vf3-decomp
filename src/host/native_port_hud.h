#ifndef VF3_NATIVE_PORT_HUD_H
#define VF3_NATIVE_PORT_HUD_H

#include <SDL3/SDL.h>
#include "arcade.h"
#include "fight.h"

SDL_Texture *vf3_port_hud_load(SDL_Renderer *renderer, const void *data, size_t size,
                              bool digits);
/* The first page of CP_ASC.BIN, with the 8 x 16 letters. */
SDL_Texture *vf3_port_letters_load(SDL_Renderer *renderer, const void *data, size_t size);
SDL_Texture *vf3_port_title_credits_load(SDL_Renderer *renderer, const void *data, size_t size);
bool vf3_port_title_overlay(SDL_Renderer *renderer, SDL_Texture *atlas, SDL_Texture *wordmark,
                            SDL_Texture *credits, uint64_t tick, int width, int height);
void vf3_port_hud_status(SDL_Renderer *renderer, SDL_Texture *atlas, SDL_Texture *font,
    const vf3_native_fight *fight, const SDL_FRect names[2], unsigned seconds, int width, int height);
void vf3_port_draw_ui(SDL_Renderer *renderer, SDL_Texture *atlas, SDL_Texture *font,
    const vf3_native_fight *fight, const SDL_FRect names[2], const char *const labels[2],
    unsigned fps, int width, int height, bool main_menu, const vf3_arcade_run *arcade);

#endif
