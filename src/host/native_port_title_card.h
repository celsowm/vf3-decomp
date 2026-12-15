/* The title screen retail shows between the opening demo and the idle fight. */
#ifndef VF3_NATIVE_PORT_TITLE_CARD_H
#define VF3_NATIVE_PORT_TITLE_CARD_H

#include "native_port_assets.h"

#include <SDL3/SDL.h>
#include <stdbool.h>
#include <stdint.h>

/* Captured list 4587 is the last of the demo and holds only the copyright on
 * white; the next 320 are scene 3, substate 7, one list per field. The
 * preview's field 0 is list 150, at three fields per demo list. */
enum { VF3_TITLE_CARD_FIELD = (4587 - 150) * 3 };

typedef struct {
    SDL_Texture *page;  /* CP_TITL.BIN page 0: the whole title picture */
    SDL_Texture *zoom;  /* CP_TITL.BIN page 1: the logo that zooms in */
} vf3_port_title_card;

bool vf3_port_title_card_load(vf3_port_title_card *card, SDL_Renderer *renderer,
                              const vf3_asset_pack *pack);
void vf3_port_title_card_free(vf3_port_title_card *card);

/* Draw field `field` of the card (0 = TA 4587) over the 640x480 aperture.
 * `hud` holds the prompt and `credits` the copyright line. */
bool vf3_port_title_card_draw(const vf3_port_title_card *card, SDL_Renderer *renderer,
                              SDL_Texture *hud, SDL_Texture *credits, uint64_t field,
                              int width, int height);

#endif
