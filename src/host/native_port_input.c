/* SDL keyboard and gamepad mapping. */
#include "native_port_input.h"
#include "fight.h"

enum { PADS = 2 };
static struct {
    SDL_Gamepad *pad;
    SDL_JoystickID id;
} g_pads[PADS];
static uint8_t g_keys[SDL_SCANCODE_COUNT];
static uint8_t g_rematch_was_down;

static bool in_use(SDL_JoystickID id)
{
    for (unsigned i = 0; i < PADS; ++i)
        if (g_pads[i].pad && g_pads[i].id == id) return true;
    return false;
}

void vf3_port_input_open(void)
{
    int count = 0;
    SDL_JoystickID *ids = SDL_GetGamepads(&count);
    if (!ids) return;
    for (int i = 0; i < count; ++i)
        for (unsigned place = 0; place < PADS && !in_use(ids[i]); ++place) {
            if (g_pads[place].pad) continue;
            g_pads[place].pad = SDL_OpenGamepad(ids[i]);
            g_pads[place].id = ids[i];
            break;
        }
    SDL_free(ids);
}

unsigned vf3_port_input_pads(void)
{
    return (g_pads[0].pad != NULL) + (g_pads[1].pad != NULL);
}

static uint32_t read_pad(SDL_Gamepad *pad)
{
    static const struct { SDL_GamepadButton button; uint32_t input; } buttons[] = {
        {SDL_GAMEPAD_BUTTON_DPAD_LEFT, VF3_NATIVE_MOVE_LEFT},
        {SDL_GAMEPAD_BUTTON_DPAD_RIGHT, VF3_NATIVE_MOVE_RIGHT},
        {SDL_GAMEPAD_BUTTON_DPAD_UP, VF3_NATIVE_MOVE_BACK},
        {SDL_GAMEPAD_BUTTON_DPAD_DOWN, VF3_NATIVE_MOVE_FWD},
        {SDL_GAMEPAD_BUTTON_SOUTH, VF3_NATIVE_PUNCH}, {SDL_GAMEPAD_BUTTON_EAST, VF3_NATIVE_KICK},
        {SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, VF3_NATIVE_THROW},
        {SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, VF3_NATIVE_ESCAPE},
        {SDL_GAMEPAD_BUTTON_WEST, VF3_NATIVE_GUARD}, {SDL_GAMEPAD_BUTTON_START, VF3_NATIVE_START},
        {SDL_GAMEPAD_BUTTON_BACK, VF3_NATIVE_MOVE_LIST}, {SDL_GAMEPAD_BUTTON_NORTH, VF3_NATIVE_REMATCH}
    };
    enum { TILTED = 9000 };
    uint32_t input = 0;
    if (!pad) return 0;
    for (size_t i = 0; i < SDL_arraysize(buttons); ++i)
        if (SDL_GetGamepadButton(pad, buttons[i].button)) input |= buttons[i].input;
    const int across = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTX);
    const int along = SDL_GetGamepadAxis(pad, SDL_GAMEPAD_AXIS_LEFTY);
    if (across < -TILTED) input |= VF3_NATIVE_MOVE_LEFT;
    if (across > TILTED) input |= VF3_NATIVE_MOVE_RIGHT;
    if (along < -TILTED) input |= VF3_NATIVE_MOVE_BACK;
    if (along > TILTED) input |= VF3_NATIVE_MOVE_FWD;
    return input;
}

static uint32_t read_keys(void)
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
    if (g_keys[SDL_SCANCODE_R]) input |= VF3_NATIVE_REMATCH;
    return input;
}

void vf3_port_input_read(uint32_t players[2])
{
    /* Two pads are one for each; with a single one the keyboard is the first
     * player. */
    const uint32_t first = read_pad(g_pads[0].pad), second = read_pad(g_pads[1].pad);
    const bool both = g_pads[0].pad && g_pads[1].pad;
    players[0] = read_keys() | (both ? first : 0);
    players[1] = both ? second : first | second;
    const bool down = ((players[0] | players[1]) & VF3_NATIVE_REMATCH) != 0;
    players[0] &= ~(uint32_t)VF3_NATIVE_REMATCH;
    players[1] &= ~(uint32_t)VF3_NATIVE_REMATCH;
    if (down && !g_rematch_was_down) players[0] |= VF3_NATIVE_REMATCH;
    g_rematch_was_down = down;
}

void vf3_port_input_event(const SDL_Event *event)
{
    if ((event->type == SDL_EVENT_KEY_DOWN || event->type == SDL_EVENT_KEY_UP) &&
        event->key.scancode < SDL_SCANCODE_COUNT)
        g_keys[event->key.scancode] = event->type == SDL_EVENT_KEY_DOWN;
    else if (event->type == SDL_EVENT_GAMEPAD_ADDED) vf3_port_input_open();
    else if (event->type == SDL_EVENT_GAMEPAD_REMOVED)
        for (unsigned i = 0; i < PADS; ++i)
            if (g_pads[i].pad && g_pads[i].id == event->gdevice.which) {
                SDL_CloseGamepad(g_pads[i].pad);
                g_pads[i].pad = NULL;
            }
}

void vf3_port_input_close(void)
{
    for (unsigned i = 0; i < PADS; ++i) {
        if (g_pads[i].pad) SDL_CloseGamepad(g_pads[i].pad);
        g_pads[i].pad = NULL;
    }
}
