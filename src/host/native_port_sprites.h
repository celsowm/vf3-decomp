#ifndef VF3_NATIVE_PORT_SPRITES_H
#define VF3_NATIVE_PORT_SPRITES_H

#include <SDL3/SDL.h>
#include "asset_pack.h"

typedef struct {
    unsigned char *data;
    const unsigned char *frames;
    const unsigned char *rects;
    SDL_Texture *textures[32];
    uint32_t frame_count;
} vf3_port_sprites;

bool vf3_port_sprites_load(vf3_port_sprites *sprites, SDL_Renderer *renderer,
                           const vf3_asset_pack *pack, const char *archive);
bool vf3_port_sprites_has_frame(const vf3_port_sprites *sprites, uint64_t frame);
bool vf3_port_sprites_draw(const vf3_port_sprites *sprites, SDL_Renderer *renderer,
                           uint64_t frame, int width, int height);
void vf3_port_sprites_free(vf3_port_sprites *sprites);

#endif
