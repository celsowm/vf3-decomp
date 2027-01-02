/* Training: its choice of fighters and stage, the page behind START and the
 * counters, drawn with CP_PRC.BIN and CP_PRCS.BIN. */
#ifndef VF3_NATIVE_PORT_TRAINING_H
#define VF3_NATIVE_PORT_TRAINING_H

#include "native_port_assets.h"
#include "training.h"

#include <SDL3/SDL.h>

typedef struct {
    SDL_Texture *pages[2];
    vf3_training_choice choice;
    vf3_training training;
    bool choosing;
    bool on;      /* the match is a training one */
    bool paused;
    unsigned fields;
} vf3_port_training;

/* Opens the choice. */
bool vf3_port_training_open(vf3_port_training *screen, SDL_Renderer *renderer,
                            const vf3_asset_pack *pack);
void vf3_port_training_free(vf3_port_training *screen);
bool vf3_port_training_draw_choice(const vf3_port_training *screen, SDL_Renderer *renderer,
                                   int width, int height);
/* Over the fight: the counters, and the page behind START.  `icons` is the
 * HUD's atlas, `letters` the first page of CP_ASC.BIN. */
bool vf3_port_training_draw(const vf3_port_training *screen, SDL_Renderer *renderer,
                            SDL_Texture *icons, SDL_Texture *letters, int width, int height);

#endif
