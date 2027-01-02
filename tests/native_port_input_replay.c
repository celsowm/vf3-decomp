#include "native_port_input.h"
#include "fight.h"
#include <SDL3/SDL.h>
#include <stdio.h>

static void key(SDL_Scancode scancode, Uint32 type)
{
    SDL_Event event = {0};
    event.type = type;
    event.key.scancode = scancode;
    vf3_port_input_event(&event);
}

static uint32_t first(void)
{
    uint32_t players[2];
    vf3_port_input_read(players);
    return players[1] ? ~0u : players[0];
}

int main(void)
{
    key(SDL_SCANCODE_LEFT, SDL_EVENT_KEY_DOWN);
    key(SDL_SCANCODE_Z, SDL_EVENT_KEY_DOWN);
    if (first() != (VF3_NATIVE_MOVE_LEFT | VF3_NATIVE_PUNCH)) return 1;
    key(SDL_SCANCODE_Z, SDL_EVENT_KEY_UP);
    key(SDL_SCANCODE_R, SDL_EVENT_KEY_DOWN);
    if (first() != (VF3_NATIVE_MOVE_LEFT | VF3_NATIVE_REMATCH)) return 1;
    if (first() != VF3_NATIVE_MOVE_LEFT) return 1;
    key(SDL_SCANCODE_LEFT, SDL_EVENT_KEY_UP);
    key(SDL_SCANCODE_R, SDL_EVENT_KEY_UP);
    if (first() != 0) return 1;
    key(SDL_SCANCODE_R, SDL_EVENT_KEY_DOWN);
    if (first() != VF3_NATIVE_REMATCH) return 1;
    vf3_port_input_close();
    puts("native input: held keys, release and rematch edges pass");
    return 0;
}
