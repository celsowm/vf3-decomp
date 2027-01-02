/* The move list and the combos: every fighter's attacks and throws with their commands,
 * frames and damage from the disc, drawn with the game's icons and letters. */
#ifndef VF3_NATIVE_PORT_MOVELIST_H
#define VF3_NATIVE_PORT_MOVELIST_H

#include <SDL3/SDL.h>

#include "retail/combos.h"
#include "retail/move_list.h"

enum { VF3_PORT_MOVES_MAX = 256 };

typedef struct {
    bool open;
    bool combos; /* the second page */
    unsigned fighter;
    int count, top;
    unsigned held_ticks;
    const void *program, *mothead; /* borrowed */
    size_t program_size, mothead_size;
    vf3_move moves[VF3_PORT_MOVES_MAX];
} vf3_port_movelist;

void vf3_port_movelist_open(vf3_port_movelist *list, unsigned fighter);
/* One tick: up and down scroll, left and right change the fighter, and a
 * punch turns to the combos and back, and kick or the list's own key closes
 * it. */
void vf3_port_movelist_step(vf3_port_movelist *list, uint32_t input, uint32_t pressed);
/* `icons` is the HUD's atlas, `letters` the first page of CP_ASC.BIN. */
void vf3_port_movelist_draw(const vf3_port_movelist *list, SDL_Renderer *renderer,
                            SDL_Texture *icons, SDL_Texture *letters, int width, int height);

/* What a pad byte of retail_fight.h holds, and for how many fields. */
void vf3_port_movelist_pad(SDL_Renderer *renderer, SDL_Texture *icons, SDL_Texture *letters,
                           float x, float y, uint8_t pad, uint32_t fields);

#endif
