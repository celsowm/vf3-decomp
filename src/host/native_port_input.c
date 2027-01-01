/* SDL keyboard and gamepad mapping. */
#include "native_port_input.h"
#include "fight.h"
static SDL_Gamepad *g_gamepad;
static SDL_JoystickID g_gamepad_id;
static uint8_t g_keys[SDL_SCANCODE_COUNT];
static uint8_t g_rematch_was_down;
void vf3_port_input_open(void)
{
    if (g_gamepad) return;
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    if (!ids) return;
    for (int i = 0; i < count; ++i) {
        g_gamepad = SDL_OpenGamepad(ids[i]);
        if (g_gamepad) {
            g_gamepad_id = ids[i];
            break;
        }
    }
    SDL_free(ids);
}

uint32_t vf3_port_input_read(void)
{
    uint32_t input = 0;
    if (g_keys[SDL_SCANCODE_LEFT] || g_keys[SDL_SCANCODE_A]) input |= VF3_NATIVE_MOVE_LEFT;
    if (g_keys[SDL_SCANCODE_RIGHT] || g_keys[SDL_SCANCODE_D]) input |= VF3_NATIVE_MOVE_RIGHT;
    if (g_keys[SDL_SCANCODE_UP] || g_keys[SDL_SCANCODE_W]) input |= VF3_NATIVE_MOVE_BACK;
    if (g_keys[SDL_SCANCODE_DOWN] || g_keys[SDL_SCANCODE_S]) input |= VF3_NATIVE_MOVE_FWD;
    if (g_keys[SDL_SCANCODE_Z]) input |= VF3_NATIVE_PUNCH;
    if (g_keys[SDL_SCANCODE_X]) input |= VF3_NATIVE_KICK;
    if (g_keys[SDL_SCANCODE_V]) input |= VF3_NATIVE_THROW;
    if (g_keys[SDL_SCANCODE_B]) input |= VF3_NATIVE_ESCAPE;
    if (g_keys[SDL_SCANCODE_C]) input |= VF3_NATIVE_GUARD;
    if (g_keys[SDL_SCANCODE_RETURN] || g_keys[SDL_SCANCODE_SPACE]) input |= VF3_NATIVE_START;
    if (g_keys[SDL_SCANCODE_L] || g_keys[SDL_SCANCODE_TAB]) input |= VF3_NATIVE_MOVE_LIST;
    int rematch_down = g_keys[SDL_SCANCODE_R] != 0;
    if (!g_gamepad) {
        if (rematch_down && !g_rematch_was_down) input |= VF3_NATIVE_REMATCH;
        g_rematch_was_down = (uint8_t)rematch_down;
        return input;
    }
    if (SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_DPAD_LEFT) ||
        SDL_GetGamepadAxis(g_gamepad, SDL_GAMEPAD_AXIS_LEFTX) < -9000)
        input |= VF3_NATIVE_MOVE_LEFT;
    if (SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_DPAD_RIGHT) ||
        SDL_GetGamepadAxis(g_gamepad, SDL_GAMEPAD_AXIS_LEFTX) > 9000)
        input |= VF3_NATIVE_MOVE_RIGHT;
    if (SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_DPAD_UP) ||
        SDL_GetGamepadAxis(g_gamepad, SDL_GAMEPAD_AXIS_LEFTY) < -9000)
        input |= VF3_NATIVE_MOVE_BACK;
    if (SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_DPAD_DOWN) ||
        SDL_GetGamepadAxis(g_gamepad, SDL_GAMEPAD_AXIS_LEFTY) > 9000)
        input |= VF3_NATIVE_MOVE_FWD;
    if (SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_SOUTH)) input |= VF3_NATIVE_PUNCH;
    if (SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_EAST)) input |= VF3_NATIVE_KICK;
    if (SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)) input |= VF3_NATIVE_THROW;
    if (SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER)) input |= VF3_NATIVE_ESCAPE;
    if (SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_WEST)) input |= VF3_NATIVE_GUARD;
    if (SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_START)) input |= VF3_NATIVE_START;
    if (SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_BACK)) input |= VF3_NATIVE_MOVE_LIST;
    rematch_down = rematch_down ||
                   SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_NORTH);
    if (rematch_down && !g_rematch_was_down) input |= VF3_NATIVE_REMATCH;
    g_rematch_was_down = (uint8_t)rematch_down;
    return input;
}


void vf3_port_input_event(const SDL_Event *event)
{
    if ((event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_KEY_UP) &&
        event->key.scancode < SDL_SCANCODE_COUNT)
        g_keys[event->key.scancode] = event->type == SDL_EVENT_KEY_DOWN;
    else if (event->type == SDL_EVENT_GAMEPAD_ADDED) vf3_port_input_open();
    else if (event->type == SDL_EVENT_GAMEPAD_REMOVED && g_gamepad &&
             event->gdevice.which == g_gamepad_id) {
        SDL_CloseGamepad(g_gamepad);
        g_gamepad = NULL;
    }
}

void vf3_port_input_close(void)
{
    if (g_gamepad) SDL_CloseGamepad(g_gamepad);
    g_gamepad = NULL;
}
