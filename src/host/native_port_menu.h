#ifndef VF3_NATIVE_PORT_MENU_H
#define VF3_NATIVE_PORT_MENU_H

#include <SDL3/SDL.h>

typedef enum {
    VF3_PORT_TEAM_BATTLE, VF3_PORT_NORMAL, VF3_PORT_VS_TEAM, VF3_PORT_VS_NORMAL, VF3_PORT_TRAINING,
    VF3_PORT_VS_RECORDS, VF3_PORT_HISTORY, VF3_PORT_OPTIONS, VF3_PORT_MODE_COUNT
} vf3_port_mode;

typedef struct {
    vf3_port_mode mode;
    bool active;
    bool unavailable;
} vf3_port_menu;

/* Returns true when `mode` was chosen.  The VS modes are only there for
 * `two` players. */
bool vf3_port_menu_step(vf3_port_menu *menu, uint32_t pressed, bool two);
bool vf3_port_menu_draw(const vf3_port_menu *menu, SDL_Renderer *renderer,
                        SDL_Texture *title, SDL_Texture *font, int width, int height);

#endif
