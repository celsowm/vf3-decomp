#ifndef VF3_NATIVE_PORT_SELECT_H
#define VF3_NATIVE_PORT_SELECT_H

#include "native_port_assets.h"
#include "fighter_view.h"
#include "team.h"

#include <SDL3/SDL.h>

enum { VF3_PORT_ROSTER_SIZE = 12 };

typedef struct {
    SDL_Texture *pages[2][2];   /* of CP_SELVF, then of Team Battle's CP_SELTB */
    vf3_fighter_view heads[VF3_PORT_ROSTER_SIZE];
    vf3_fighter_view scenes[VF3_PORT_ROSTER_SIZE]; /* whole POL, for the head's rigid parts */
    unsigned cursor;
    unsigned elapsed;
    unsigned head_age; /* lists since the cursor arrived on the current head */
    bool first_head;   /* the head shown since the scene opened, not after a move */
    bool active;
    bool rejected;
    const vf3_team_choice *team; /* the team being chosen, or NULL */
} vf3_port_select;

bool vf3_port_select_load(vf3_port_select *select, SDL_Renderer *renderer,
                          const vf3_asset_pack *pack);
void vf3_port_select_free(vf3_port_select *select);
/* `team` is borrowed while the screen is open. */
void vf3_port_select_open(vf3_port_select *select, const vf3_team_choice *team);
bool vf3_port_select_step(vf3_port_select *select, uint32_t pressed, uint32_t available_kinds,
                          uint8_t *player_kind);
bool vf3_port_select_draw(vf3_port_select *select, SDL_Renderer *renderer,
                          const vf3_asset_pack *pack, vf3_fighter_raster *raster,
                          SDL_Texture *font, int width, int height);

#endif
