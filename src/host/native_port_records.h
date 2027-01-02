/* VS Records and History, drawn with the cells of CP_OPT.BIN. */
#ifndef VF3_NATIVE_PORT_RECORDS_H
#define VF3_NATIVE_PORT_RECORDS_H

#include "native_port_assets.h"
#include "records.h"

#include <SDL3/SDL.h>

typedef struct {
    vf3_records records;
    SDL_Texture *pages[2];
    bool remember;
    bool active, history;
    unsigned page; /* of the book */
    unsigned line; /* of History */
} vf3_port_records;

/* `remember` as in native_port_settings.h. */
void vf3_port_records_init(vf3_port_records *screen, bool remember);
/* Writes them to disk, after a match or the ending. */
void vf3_port_records_keep(const vf3_port_records *screen);
bool vf3_port_records_open(vf3_port_records *screen, SDL_Renderer *renderer,
                           const vf3_asset_pack *pack, bool history);
void vf3_port_records_free(vf3_port_records *screen);
/* One field; leaving clears `active`.  Returns the movie chosen in History. */
const char *vf3_port_records_step(vf3_port_records *screen, uint32_t pressed);
/* `font` is CP_ASC + 0x48000. */
bool vf3_port_records_draw(const vf3_port_records *screen, SDL_Renderer *renderer,
                           SDL_Texture *font, int width, int height);

#endif
