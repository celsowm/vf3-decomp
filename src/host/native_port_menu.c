#include "native_port_menu.h"
#include "fight.h"

bool vf3_port_menu_step(vf3_port_menu *menu, uint32_t pressed)
{
    const int direction = !!(pressed & VF3_NATIVE_MOVE_FWD) -
                          !!(pressed & VF3_NATIVE_MOVE_BACK);
    if (pressed & VF3_NATIVE_KICK) {
        menu->active = false;
        return false;
    }
    if (direction) {
        menu->mode = (menu->mode + VF3_PORT_MODE_COUNT + direction) % VF3_PORT_MODE_COUNT;
        menu->unavailable = false;
    }
    if (pressed & (VF3_NATIVE_PUNCH | VF3_NATIVE_START)) {
        if (menu->mode == VF3_PORT_NORMAL || menu->mode == VF3_PORT_TRAINING ||
            menu->mode == VF3_PORT_TEAM_BATTLE || menu->mode == VF3_PORT_OPTIONS) {
            menu->active = false;
            return true;
        }
        menu->unavailable = true;
    }
    return false;
}

typedef struct {
    float x0, y0, x1, y1;
    float u0, v0, u1, v1;
} menu_sprite;

/* Scene 23, main-cycle capture. The arrows and labels sample CP_ASC+0x48000. */
static const menu_sprite arrows[] = {
    {309.60f, 398, 330.24f, 416.75f, .625f, .9375f, .6875f, .875f},
    {309.60f, 438, 330.24f, 456.75f, .6875f, .9375f, .7500f, .875f}
};

static const menu_sprite labels[][3] = {
    [VF3_PORT_TEAM_BATTLE] = { /* TA 212 */
        {175.44f, 418, 247.68f, 436.75f, .000003934f, .125f, .21875f, .063964844f},
        {258.00f, 418, 361.20f, 436.75f, .21875f, .125f, .53125f, .063964844f},
        {371.52f, 418, 454.08f, 436.75f, .71875f, .1875f, .96875f, .125976563f}
    },
    [VF3_PORT_NORMAL] = { /* TA 234 */
        {216.72f, 418, 330.24f, 436.75f, .000003934f, .1875f, .34375f, .125976563f},
        {340.56f, 418, 423.12f, 436.75f, .71875f, .1875f, .96875f, .125976563f}
    },
    [VF3_PORT_TRAINING] = { /* TA 259 */
        {196.08f, 418, 340.56f, 436.75f, .000003934f, .0625f, .4375f, .00164032f},
        {350.88f, 418, 433.44f, 436.75f, .71875f, .1875f, .96875f, .125976563f}
    },
    [VF3_PORT_VS_RECORDS] = { /* TA 284 */
        {237.36f, 418, 278.64f, 436.75f, .8125f, .0625f, .9375f, .00164032f},
        {288.96f, 418, 412.80f, 436.75f, .34375f, .1875f, .71875f, .125976563f}
    },
    [VF3_PORT_HISTORY] = { /* TA 309 */
        {258.00f, 418, 381.84f, 436.75f, .4375f, .0625f, .8125f, .00164032f}
    },
    [VF3_PORT_OPTIONS] = { /* TA 334 */
        {258.00f, 418, 392.16f, 436.75f, .5625f, .125f, .96875f, .063964844f}
    }
};

static bool draw_sprite(SDL_Renderer *renderer, SDL_Texture *texture,
                        menu_sprite sprite, float scale, float left, float light)
{
    const float x0 = left + sprite.x0 * scale, x1 = left + sprite.x1 * scale;
    const float y0 = sprite.y0 * scale, y1 = sprite.y1 * scale;
    const SDL_FColor color = {light, light, light, 1};
    const SDL_Vertex vertices[] = {
        {{x0, y0}, color, {sprite.u0, sprite.v0}},
        {{x1, y0}, color, {sprite.u1, sprite.v0}},
        {{x0, y1}, color, {sprite.u0, sprite.v1}},
        {{x1, y1}, color, {sprite.u1, sprite.v1}}
    };
    const int indices[] = {0, 1, 2, 1, 3, 2};
    return SDL_RenderGeometry(renderer, texture, vertices, 4, indices, 6);
}

bool vf3_port_menu_draw(const vf3_port_menu *menu, SDL_Renderer *renderer,
                        SDL_Texture *title, SDL_Texture *font, int width, int height)
{
    const float scale = height / 480.0f;
    const float left = (width - 640.0f * scale) * 0.5f;
    const SDL_Rect aperture = {(int)left, 0, (int)(640.0f * scale), height};
    const menu_sprite background = {
        0, 8, 639.84f, 486.75f, .000001967f, .99609375f, .96875f, .25f
    };
    /* Black table fog leaves 0.20414 of the title page at z = 1/300. */
    bool ok = SDL_SetRenderClipRect(renderer, &aperture) &&
              draw_sprite(renderer, title, background, scale, left, .20414f);
    for (unsigned i = 0; ok && i < SDL_arraysize(arrows); ++i)
        ok = draw_sprite(renderer, font, arrows[i], scale, left, 1);
    const menu_sprite *words = labels[menu->mode];
    for (unsigned i = 0; ok && i < SDL_arraysize(labels[0]) && words[i].x1; ++i)
        ok = draw_sprite(renderer, font, words[i], scale, left, 1);
    if (ok && menu->unavailable) {
        const char *message = "Mode unavailable in this build";
        ok = SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255) &&
             SDL_RenderDebugText(renderer, (width - 8 * SDL_strlen(message)) * .5f,
                                 464 * scale, message);
    }
    return SDL_SetRenderClipRect(renderer, NULL) && ok;
}
