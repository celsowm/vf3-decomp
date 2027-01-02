/* The OPTIONS screen, drawn with the cells of CP_OPT.BIN. */
#ifndef VF3_NATIVE_PORT_SETTINGS_H
#define VF3_NATIVE_PORT_SETTINGS_H

#include "native_port_assets.h"
#include "settings.h"

#include <SDL3/SDL.h>

typedef struct {
    vf3_settings settings;
    SDL_Texture *pages[2];
    unsigned line;
    bool active;
    bool unavailable; /* the line chosen last has no screen yet */
} vf3_port_settings;

/* The values kept from the last time; `remember` is false in scripted runs,
 * which start from the game's defaults and keep nothing. */
void vf3_port_settings_init(vf3_port_settings *screen, bool remember);
bool vf3_port_settings_open(vf3_port_settings *screen, SDL_Renderer *renderer,
                            const vf3_asset_pack *pack);
void vf3_port_settings_free(vf3_port_settings *screen);
/* One field.  Leaving the screen clears `active` and, with `remember`, keeps
 * the values. */
void vf3_port_settings_step(vf3_port_settings *screen, uint32_t pressed, bool remember);
/* `font` is CP_ASC + 0x48000. */
bool vf3_port_settings_draw(const vf3_port_settings *screen, SDL_Renderer *renderer,
                            SDL_Texture *font, int width, int height);

#endif
