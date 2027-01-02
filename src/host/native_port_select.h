#ifndef VF3_NATIVE_PORT_SELECT_H
#define VF3_NATIVE_PORT_SELECT_H

#include "native_port_assets.h"
#include "fighter_view.h"
#include "retail/portrait.h"
#include "team.h"

#include <SDL3/SDL.h>

enum { VF3_PORT_ROSTER_SIZE = 12, VF3_PORT_HEADS = 26 /* costumes */ };

/* Who chooses on one side of the screen. */
typedef struct {
    unsigned cursor;
    unsigned head_age; /* lists since the cursor arrived on the current head */
    bool first_head;   /* the head shown since the scene opened, not after a move */
    uint8_t kind;      /* the fighter taken */
    bool done;         /* of two players, the one who waits for the other */
    vf3_team_choice *team; /* the team being chosen, or NULL */
} vf3_port_select_side;

typedef struct {
    SDL_Texture *pages[2][2];   /* of CP_SELVF, then of Team Battle's CP_SELTB */
    vf3_portraits *portraits; /* NULL without the program: no heads */
    vf3_fighter_view heads[VF3_PORT_HEADS];
    vf3_fighter_view scenes[VF3_PORT_HEADS]; /* whole POL, for the head's rigid parts */
    vf3_port_select_side sides[2];
    unsigned players;  /* 1 or 2 */
    unsigned elapsed;
    bool active;
    bool rejected;
} vf3_port_select;

/* `program` is 1ST_READ.BIN, for the heads. */
bool vf3_port_select_load(vf3_port_select *select, SDL_Renderer *renderer,
                          const vf3_asset_pack *pack, const void *program, size_t size);
void vf3_port_select_free(vf3_port_select *select);
/* `teams`, one for each player, are borrowed while the screen is open; NULL to
 * choose a single fighter. */
void vf3_port_select_open(vf3_port_select *select, unsigned players, vf3_team_choice *teams);
/* One field; true when everybody has chosen.  `kinds` are the fighters taken
 * without teams.  Going back clears `active` without that. */
bool vf3_port_select_step(vf3_port_select *select, const uint32_t pressed[2],
                          uint32_t available_kinds, uint8_t kinds[2]);
bool vf3_port_select_draw(vf3_port_select *select, SDL_Renderer *renderer,
                          const vf3_asset_pack *pack, vf3_fighter_raster *raster,
                          SDL_Texture *font, int width, int height);

#endif
