/* Where two people fight: the loser of the last match, or the second player
 * before the first one, chooses (0x0C0C80A8, 0x0C0C8268, 0x0C0C8324). */
#ifndef VF3_NATIVE_PORT_STAGE_SELECT_H
#define VF3_NATIVE_PORT_STAGE_SELECT_H

#include "native_port_assets.h"

#include <SDL3/SDL.h>

enum { VF3_PORT_STAGES = 13 };

typedef struct {
    SDL_Texture *board, *views[VF3_PORT_STAGES];
    uint8_t kinds[2];   /* of both players, for their portraits */
    unsigned chooser;   /* 0 or 1 */
    unsigned row, column, fields_left, opened;
    unsigned fields;
    bool active;
} vf3_port_stage_select;

bool vf3_port_stage_select_open(vf3_port_stage_select *select, SDL_Renderer *renderer,
                                const vf3_asset_pack *pack, const uint8_t kinds[2], unsigned chooser);
void vf3_port_stage_select_free(vf3_port_stage_select *select);
/* One field; the stage's number when it is chosen or the time is over, else 0. */
uint8_t vf3_port_stage_select_step(vf3_port_stage_select *select, uint32_t pressed);
bool vf3_port_stage_select_draw(const vf3_port_stage_select *select, SDL_Renderer *renderer,
                                int width, int height);
/* With the option off the stages follow each other (0x0C110940). */
uint8_t vf3_port_stage_in_turn(unsigned match);

#endif
