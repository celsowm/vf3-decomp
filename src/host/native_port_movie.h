/* The movies of the disc (Sofdec: an MPEG-1 program stream with ADX sound),
 * played from the asset archive. */
#ifndef VF3_NATIVE_PORT_MOVIE_H
#define VF3_NATIVE_PORT_MOVIE_H

#include "asset_pack.h"

#include <SDL3/SDL.h>

typedef struct vf3_port_movie vf3_port_movie;

/* NULL, with SDL's error set, when it cannot be played. */
vf3_port_movie *vf3_port_movie_open(SDL_Renderer *renderer, const vf3_asset_pack *pack,
                                    const char *name);
void vf3_port_movie_close(vf3_port_movie *movie);
/* Moves the picture to `seconds` from the start; false at the end. */
bool vf3_port_movie_step(vf3_port_movie *movie, double seconds);
/* Where the sound is, for the picture to follow; negative without a device. */
double vf3_port_movie_heard(const vf3_port_movie *movie);
bool vf3_port_movie_draw(const vf3_port_movie *movie, SDL_Renderer *renderer, int width, int height);

#endif
