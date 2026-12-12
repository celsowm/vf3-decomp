/* Standalone native fight shell.  It loads extracted data from VFA and owns
 * input, presentation, and the frame clock directly through SDL3. */
#include <SDL3/SDL.h>

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "asset_pack.h"
#include "akira_parts.h"
#include "collision.h"
#include "fighter_view.h"
#include "fight.h"
#include "wolf_parts.h"
#include "motion_pose.h"
#include "pol.h"
#include "pose_data.h"
#include "pvr_texture.h"
#include "native_port_audio.h"
#include "native_port_hud.h"
#include "native_port_sprites.h"
#include "title_records.h"

#define WIDTH 960
#define HEIGHT 540
#define FPS 60
#define MAX_FRAME_LAG_DIVISOR 4u

static SDL_Gamepad *g_gamepad;
static SDL_JoystickID g_gamepad_id;
static uint8_t g_keys[SDL_SCANCODE_COUNT];
static uint8_t g_rematch_was_down;
static char g_asset_path[600];

static vf3_fighter_view *fighter_view_for_kind(
    vf3_fighter_view views[3], const vf3_native_fighter *fighter)
{
    if (!views || !fighter || !vf3_native_pose_kind_words(fighter->fighter_kind))
        return NULL;
    if (fighter->fighter_kind == 0)
        return &views[0];
    if (fighter->fighter_kind == 7)
        return &views[1];
    return NULL;
}

static void wait_for_next_tick(uint64_t sampled_at, uint64_t accumulator, uint64_t frequency)
{
    /* The simulation sampled the clock before rendering. Charge that time
     * to the same tick interval, including presentation if it blocked. */
    const uint64_t elapsed = SDL_GetPerformanceCounter() - sampled_at;
    const uint64_t spent = accumulator + elapsed * FPS;
    if (spent >= frequency)
        return;
    const uint64_t scaled_frequency = frequency * FPS;
    SDL_DelayPrecise(((frequency - spent) * SDL_NS_PER_SECOND) / scaled_frequency);
}

static const char *asset_path(void)
{
    const char *base = SDL_GetBasePath();
    if (base && *base) {
        const int written = snprintf(g_asset_path, sizeof g_asset_path,
                                     "%svf3_assets.vfa", base);
        if (written > 0 && (size_t)written < sizeof g_asset_path) {
            FILE *f = fopen(g_asset_path, "rb");
            if (f) { fclose(f); return g_asset_path; }
        }
    }
    FILE *f = fopen("vf3_assets.vfa", "rb");
    if (f) { fclose(f); return "vf3_assets.vfa"; }
    return "build/vf3_assets.vfa";
}

static void open_gamepad(void)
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

static uint32_t read_input(void)
{
    uint32_t input = 0;
    if (g_keys[SDL_SCANCODE_LEFT] || g_keys[SDL_SCANCODE_A]) input |= VF3_NATIVE_MOVE_LEFT;
    if (g_keys[SDL_SCANCODE_RIGHT] || g_keys[SDL_SCANCODE_D]) input |= VF3_NATIVE_MOVE_RIGHT;
    if (g_keys[SDL_SCANCODE_UP] || g_keys[SDL_SCANCODE_W]) input |= VF3_NATIVE_MOVE_BACK;
    if (g_keys[SDL_SCANCODE_DOWN] || g_keys[SDL_SCANCODE_S]) input |= VF3_NATIVE_MOVE_FWD;
    if (g_keys[SDL_SCANCODE_Z]) input |= VF3_NATIVE_PUNCH;
    if (g_keys[SDL_SCANCODE_X]) input |= VF3_NATIVE_KICK;
    if (g_keys[SDL_SCANCODE_V]) input |= VF3_NATIVE_THROW;
    if (g_keys[SDL_SCANCODE_C]) input |= VF3_NATIVE_GUARD;
    if (g_keys[SDL_SCANCODE_RETURN] || g_keys[SDL_SCANCODE_SPACE]) input |= VF3_NATIVE_START;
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
    if (SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_WEST)) input |= VF3_NATIVE_GUARD;
    if (SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_START)) input |= VF3_NATIVE_START;
    rematch_down = rematch_down ||
                   SDL_GetGamepadButton(g_gamepad, SDL_GAMEPAD_BUTTON_NORTH);
    if (rematch_down && !g_rematch_was_down) input |= VF3_NATIVE_REMATCH;
    g_rematch_was_down = (uint8_t)rematch_down;
    return input;
}

static void color(SDL_Renderer *r, uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha)
{
    SDL_SetRenderDrawColor(r, red, green, blue, alpha);
}

static void fill(SDL_Renderer *r, float x, float y, float w, float h)
{
    SDL_FRect rect = { x, y, w, h };
    SDL_RenderFillRect(r, &rect);
}

static void line(SDL_Renderer *r, float x0, float y0, float x1, float y1)
{
    SDL_RenderLine(r, x0, y0, x1, y1);
}

/* Compact 5x7 font for the fight HUD and controls. */
static const uint8_t font[40][5] = {
    {0x7e,0x11,0x11,0x11,0x7e}, {0x7f,0x49,0x49,0x49,0x36},
    {0x3e,0x41,0x41,0x41,0x22}, {0x7f,0x41,0x41,0x22,0x1c},
    {0x7f,0x49,0x49,0x49,0x41}, {0x7f,0x09,0x09,0x09,0x01},
    {0x3e,0x41,0x49,0x49,0x7a}, {0x7f,0x08,0x08,0x08,0x7f},
    {0x00,0x41,0x7f,0x41,0x00}, {0x20,0x40,0x41,0x3f,0x01},
    {0x7f,0x08,0x14,0x22,0x41}, {0x7f,0x40,0x40,0x40,0x40},
    {0x7f,0x02,0x0c,0x02,0x7f}, {0x7f,0x04,0x08,0x10,0x7f},
    {0x3e,0x41,0x41,0x41,0x3e}, {0x7f,0x09,0x09,0x09,0x06},
    {0x3e,0x41,0x51,0x21,0x5e}, {0x7f,0x09,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31}, {0x01,0x01,0x7f,0x01,0x01},
    {0x3f,0x40,0x40,0x40,0x3f}, {0x1f,0x20,0x40,0x20,0x1f},
    {0x3f,0x40,0x38,0x40,0x3f}, {0x63,0x14,0x08,0x14,0x63},
    {0x07,0x08,0x70,0x08,0x07}, {0x61,0x51,0x49,0x45,0x43},
    {0x3e,0x51,0x49,0x45,0x3e}, {0x00,0x42,0x7f,0x40,0x00},
    {0x42,0x61,0x51,0x49,0x46}, {0x21,0x41,0x45,0x4b,0x31},
    {0x18,0x14,0x12,0x7f,0x10}, {0x27,0x45,0x45,0x45,0x39},
    {0x3c,0x4a,0x49,0x49,0x30}, {0x01,0x71,0x09,0x05,0x03},
    {0x36,0x49,0x49,0x49,0x36}, {0x06,0x49,0x49,0x29,0x1e},
    {0x00,0x36,0x36,0x00,0x00}, {0x00,0x60,0x60,0x00,0x00},
    {0x08,0x08,0x08,0x08,0x08}, {0x00,0x08,0x3e,0x08,0x00}
};

static int glyph_index(char c)
{
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= '0' && c <= '9') return 26 + c - '0';
    if (c == ':') return 36;
    if (c == '.') return 37;
    if (c == '-') return 38;
    if (c == '+') return 39;
    return -1;
}

static void text(SDL_Renderer *r, int x, int y, int scale, const char *s)
{
    for (; *s; ++s, x += 6 * scale) {
        const int index = glyph_index(*s);
        if (index < 0) continue;
        for (int col = 0; col < 5; ++col)
            for (int row = 0; row < 7; ++row)
                if ((font[index][col] >> row) & 1u)
                    fill(r, (float)(x + col * scale), (float)(y + row * scale),
                         (float)scale, (float)scale);
    }
}

static void draw_ui(SDL_Renderer *r, SDL_Texture *hud, SDL_Texture *hud_font,
                    const vf3_native_fight *fight)
{
    SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    vf3_port_hud_status(r, hud, hud_font, fight,
                       (fight->timer_frames + FPS - 1u) / FPS, WIDTH, HEIGHT);
    if (fight->phase == VF3_NATIVE_FIGHT || fight->phase == VF3_NATIVE_ROUND_END) {
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        color(r, 12, 24, 34, 215);
        fill(r, 0, 502, WIDTH, 38);
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    }
    if (fight->phase == VF3_NATIVE_ROUND_END) {
        color(r, 242, 238, 218, 255);
        text(r, 310, 514, 2, fight->round_result == VF3_NATIVE_RESULT_DRAW
             ? "ENTER OR WAIT TO REPLAY ROUND" : "ENTER OR WAIT FOR NEXT ROUND");
    } else if (fight->phase == VF3_NATIVE_MATCH_END) {
        color(r, 255, 222, 153, 255);
        text(r, fight->player.rounds > fight->cpu.rounds ? 359 : 365, 220, 5,
             fight->player.rounds > fight->cpu.rounds ? "YOU WIN MATCH" : "CPU WINS MATCH");
        color(r, 242, 238, 218, 255);
        text(r, 389, 275, 2, "ENTER REMATCH - R RESTART");
    } else {
        color(r, 221, 219, 202, 255);
        text(r, 144, 514, 2, "ARROWS MOVE   Z PUNCH   X KICK   C GUARD   V THROW   R RESTART");
    }
}

typedef struct {
    uint8_t *data;
    size_t size;
} loaded_asset;

enum {
    ASSET_MKAO_AKI_POL = 0,
    ASSET_MKAO_AKI_TEX,
    ASSET_MKAO_WO2_POL,
    ASSET_MKAO_WO2_TEX,
    ASSET_ROB_AKI_POL,
    ASSET_ROB_AKI_TEX,
    ASSET_ROB_WO2_POL,
    ASSET_ROB_WO2_TEX,
    ASSET_STAGE_POL,
    ASSET_STAGE_TEX,
    ASSET_STAGE_ENV_POL,
    ASSET_STAGE_ENV_TEX,
    ASSET_STAGE_SKY,
    ASSET_FIGHT_MOTION,
    ASSET_STAGE_CLI,
    ASSET_HUD,
    ASSET_HUD_FONT,
    ASSET_COUNT
};

static void release_assets(loaded_asset *assets, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        free(assets[i].data);
        assets[i].data = NULL;
        assets[i].size = 0;
    }
}

static int load_asset(const vf3_asset_pack *pack, const char *name, loaded_asset *asset)
{
    size_t size;
    const int query = vf3_asset_pack_read(pack, name, NULL, 0, &size);
    if (query == -1)
        return -1;
    if (query != -2 || !size)
        return -2;
    uint8_t *bytes = malloc(size);
    if (!bytes || vf3_asset_pack_read(pack, name, bytes, size, NULL) != 0) {
        free(bytes);
        return -2;
    }
    *asset = (loaded_asset){bytes, size};
    return 0;
}

static int load_fight_assets(vf3_asset_pack *pack, loaded_asset *loaded, uint8_t stage)
{
    char stage_pol[16], stage_tex[16], stage_cli[16], env_pol[16], env_tex[16];
    snprintf(stage_pol, sizeof stage_pol, "ST%02X.POL", (unsigned)stage);
    snprintf(stage_tex, sizeof stage_tex, "ST%02X.TEX", (unsigned)stage);
    snprintf(stage_cli, sizeof stage_cli, "ST%02X.CLI", (unsigned)stage);
    snprintf(env_pol, sizeof env_pol, "ST%02X_E.POL", (unsigned)stage);
    snprintf(env_tex, sizeof env_tex, "ST%02X_E.TEX", (unsigned)stage);
    const char *const required[ASSET_COUNT] = {
        [ASSET_MKAO_AKI_POL] = "MKAO_AKI.POL", [ASSET_MKAO_AKI_TEX] = "MKAO_AKI.TEX",
        [ASSET_MKAO_WO2_POL] = "MKAO_WO2.POL", [ASSET_MKAO_WO2_TEX] = "MKAO_WO2.TEX",
        [ASSET_ROB_AKI_POL] = "ROB_AKI.POL", [ASSET_ROB_AKI_TEX] = "ROB_AKI.TEX",
        [ASSET_ROB_WO2_POL] = "ROB_WO2.POL", [ASSET_ROB_WO2_TEX] = "ROB_WO2.TEX",
        [ASSET_STAGE_POL] = stage_pol, [ASSET_STAGE_TEX] = stage_tex,
        [ASSET_STAGE_ENV_POL] = stage != 1 ? env_pol : NULL,
        [ASSET_STAGE_ENV_TEX] = stage != 1 ? env_tex : NULL,
        [ASSET_STAGE_SKY] = stage == 1 ? "CP_SKY1D.BIN" : stage == 0x0c ? "CP_SKY09.BIN" : NULL,
        [ASSET_FIGHT_MOTION] = "MTAKIWOL.BIN", [ASSET_STAGE_CLI] = stage_cli,
        [ASSET_HUD] = "CP_GM_J.BIN",
        [ASSET_HUD_FONT] = "CP_ASC.BIN",
    };
    for (size_t i = 0; i < sizeof required / sizeof required[0]; ++i) {
        if (!required[i])
            continue;
        if (load_asset(pack, required[i], &loaded[i]) != 0) {
            fprintf(stderr, "vf3port: cannot read %s from asset pack\n", required[i]);
            release_assets(loaded, i);
            return -1;
        }
    }
    static const size_t model_assets[] = {
        ASSET_MKAO_AKI_POL, ASSET_MKAO_WO2_POL, ASSET_ROB_AKI_POL,
        ASSET_ROB_WO2_POL, ASSET_STAGE_POL, ASSET_STAGE_ENV_POL
    };
    static const size_t texture_assets[] = {
        ASSET_MKAO_AKI_TEX, ASSET_MKAO_WO2_TEX, ASSET_ROB_AKI_TEX,
        ASSET_ROB_WO2_TEX, ASSET_STAGE_TEX, ASSET_STAGE_ENV_TEX
    };
    for (size_t i = 0; i < SDL_arraysize(model_assets); ++i) {
        const loaded_asset *asset = &loaded[model_assets[i]];
        const loaded_asset *tex = &loaded[texture_assets[i]];
        const char *name = required[model_assets[i]];
        if (!name)
            continue;
        PolHeader header;
        uint32_t slot_count = 0, texture_count = 0;
        if (asset->size > UINT32_MAX ||
            pol_header(asset->data, (uint32_t)asset->size, &header) != 0 ||
            pol_slots(asset->data, (uint32_t)asset->size, NULL, 0,
                      &slot_count) != -2 ||
            pol_textures(asset->data, (uint32_t)asset->size, NULL, 0,
                         &texture_count) != -2) {
            fprintf(stderr, "vf3port: invalid POL package %s\n", name);
            release_assets(loaded, ASSET_COUNT);
            return -1;
        }
        PolSlot *slots = (PolSlot *)calloc(slot_count, sizeof *slots);
        PolTextureDesc *textures = (PolTextureDesc *)calloc(texture_count,
                                                            sizeof *textures);
        if (!slots || !textures ||
            pol_slots(asset->data, (uint32_t)asset->size, slots, slot_count,
                      &slot_count) != 0 ||
            pol_textures(asset->data, (uint32_t)asset->size, textures,
                         texture_count, &texture_count) != 0) {
            fprintf(stderr, "vf3port: cannot read POL tables %s\n", name);
            free(slots);
            free(textures);
            release_assets(loaded, ASSET_COUNT);
            return -1;
        }
        for (uint32_t row = 0; row < texture_count; ++row) {
            const PolTextureDesc *desc = &textures[row];
            size_t bytes = 0;
            if (!desc->width || !desc->height ||
                vf3_pvr_texture_payload_size(desc, &bytes) != 0 ||
                (uint64_t)desc->data_offset + bytes > tex->size) {
                fprintf(stderr, "vf3port: invalid texture descriptor %u in %s\n",
                        row, name);
                free(slots);
                free(textures);
                release_assets(loaded, ASSET_COUNT);
                return -1;
            }
        }
        free(slots);
        free(textures);
    }
    return 0;
}

static vf3_stage_projection project_fighter(SDL_Renderer *renderer,
    const vf3_stage_heightmap *terrain, vf3_stage_camera camera, const vf3_native_fighter *fighter,
    float round_end_frames, float pose_height, const float pose_root[16])
{
    float root[3];
    vf3_stage_fighter_position(terrain, fighter, root);
    const int outside = fighter->x < VF3_NATIVE_RING_LEFT || fighter->x > VF3_NATIVE_RING_RIGHT ||
                        fighter->depth < VF3_NATIVE_RING_REAR || fighter->depth > VF3_NATIVE_RING_FRONT;
    if (outside && round_end_frames > 0.0f) {
        const float fall_frames = SDL_min(round_end_frames, 30.0f);
        root[1] -= 0.015f * fall_frames * fall_frames;
    }
    vf3_stage_projection point = vf3_stage_project(&camera, root[0], root[1], root[2]);
    if (!outside) {
        /* The actor shadow is a small, soft contact patch on the stage plane. */
        SDL_Vertex vertices[13] = {0};
        int triangles[36];
        vertices[0].position = (SDL_FPoint){ point.x, point.y };
        vertices[0].color = (SDL_FColor){ 0.02f, 0.03f, 0.04f, 0.38f };
        for (int i = 0; i < 12; ++i) {
            const float angle = (float)i * (6.283185307f / 12.0f);
            const vf3_stage_projection edge = vf3_stage_project(&camera,
                root[0] + 0.18f * SDL_cosf(angle), root[1],
                root[2] + 0.14f * SDL_sinf(angle));
            vertices[i + 1].position = (SDL_FPoint){ edge.x, edge.y };
            triangles[i * 3] = 0;
            triangles[i * 3 + 1] = i + 1;
            triangles[i * 3 + 2] = (i + 1) % 12 + 1;
        }
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_RenderGeometry(renderer, NULL, vertices, SDL_arraysize(vertices),
                           triangles, SDL_arraysize(triangles));
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }
    /* Retail submits terrain and fighter attachments in the same world
     * units under the scene matrix at 0x0C2A5F60. */
    return vf3_stage_project(&camera,
        root[0] + (float)fighter->facing * pose_root[12],
        root[1] + pose_height,
        root[2] + pose_root[14]);
}

static int parse_stage(const char *name, uint8_t *stage)
{
    /* Stages with a standalone floor and a supported CLI height query. */
    static const uint8_t stages[] = {1, 2, 4, 5, 6, 7, 8, 9, 12, 13, 14, 15};
    char candidate[5];
    for (size_t i = 0; i < SDL_arraysize(stages); ++i) {
        snprintf(candidate, sizeof candidate, "ST%02X", (unsigned)stages[i]);
        if (SDL_strcasecmp(candidate, name) == 0) {
            *stage = stages[i];
            return 1;
        }
    }
    return 0;
}

static int parse_options(int argc, char **argv, const char **assets,
                         const char **capture, const char **camera_trace,
                         const char **physics_trace, const char **physics_input,
                         uint64_t *frames, uint64_t *title_field, uint8_t *stage, bool *title)
{
    for (int i = 1; i < argc; ++i) {
        const bool seek = !strcmp(argv[i], "--title-field");
        if ((seek || !strcmp(argv[i], "--frames")) && i + 1 < argc) {
            const char *value = argv[++i];
            char *end;
            errno = 0;
            const uint64_t number = strtoull(value, &end, 10);
            if (*value < '0' || *value > '9' || *end || errno || number == UINT64_MAX ||
                (!seek && !number))
                return 0;
            if (seek)
                *title_field = number;
            else
                *frames = number;
        } else if (!strcmp(argv[i], "--capture") && i + 1 < argc) {
            *capture = argv[++i];
        } else if (!strcmp(argv[i], "--camera-trace") && i + 1 < argc) {
            *camera_trace = argv[++i];
        } else if (!strcmp(argv[i], "--physics-trace") && i + 1 < argc) {
            *physics_trace = argv[++i];
        } else if (!strcmp(argv[i], "--physics-input") && i + 1 < argc) {
            *physics_input = argv[++i];
        } else if (!strcmp(argv[i], "--stage") && i + 1 < argc) {
            if (!parse_stage(argv[++i], stage))
                return 0;
        } else if (!strcmp(argv[i], "--title")) {
            *title = true;
        } else if (!*assets && strncmp(argv[i], "--", 2) != 0) {
            *assets = argv[i];
        } else {
            return 0;
        }
    }
    if ((*physics_trace || *physics_input) && (!*frames || *title || *title_field != UINT64_MAX))
        return 0;
    if (*title_field != UINT64_MAX)
        return !*frames && *capture;
    return !*capture || *frames;
}

static SDL_Texture *load_stage_sky(SDL_Renderer *renderer, const uint8_t *data, size_t size)
{
    /* Both captured sky packages use 1024x1024 RGB565 VQ pages. */
    const PolTextureDesc desc = { .width = 1024, .height = 1024, .raw_flags = 0x301 };
    const size_t count = (size_t)desc.width * desc.height;
    uint32_t *pixels = malloc(count * sizeof(*pixels));
    if (!pixels)
        return NULL;
    SDL_Texture *texture = NULL;
    if (vf3_pvr_texture_decode(data, size, &desc, pixels, count) == 0) {
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                    SDL_TEXTUREACCESS_STATIC, desc.width, desc.height);
        if (texture &&
            (!SDL_UpdateTexture(texture, NULL, pixels, desc.width * sizeof(*pixels)) ||
             !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_NONE) ||
             !SDL_SetTextureScaleMode(texture, SDL_SCALEMODE_LINEAR))) {
            SDL_DestroyTexture(texture);
            texture = NULL;
        }
    } else {
        SDL_SetError("invalid stage sky texture");
    }
    free(pixels);
    return texture;
}

static bool load_title_stage(SDL_Renderer *renderer, const vf3_asset_pack *pack,
    vf3_fighter_raster *raster, vf3_fighter_view *arena, vf3_fighter_view *environment,
    SDL_Texture **sky)
{
    static const char *const names[] = {"ST0C.POL", "ST0C.TEX", "ST0C_E.POL", "ST0C_E.TEX", "CP_SKY09.BIN"};
    loaded_asset assets[SDL_arraysize(names)] = {{0}};
    bool loaded = false;
    for (size_t i = 0; i < SDL_arraysize(names); ++i) {
        if (load_asset(pack, names[i], &assets[i]) != 0)
            goto done;
    }
    if (assets[0].size > UINT32_MAX || assets[2].size > UINT32_MAX ||
        assets[4].size != 2048u + 1024u * 1024u / 4u ||
        vf3_fighter_view_init_raster(renderer, assets[0].data, (uint32_t)assets[0].size,
                                     assets[1].data, assets[1].size, raster, arena) != 0 ||
        vf3_fighter_view_init_raster(renderer, assets[2].data, (uint32_t)assets[2].size,
                                     assets[3].data, assets[3].size, raster, environment) != 0)
        goto done;
    *sky = load_stage_sky(renderer, assets[4].data, assets[4].size);
    loaded = *sky != NULL;
done:
    release_assets(assets, SDL_arraysize(assets));
    return loaded;
}

enum { TITLE_PAIR_COUNT = 6, TITLE_FIRST_TA = 149 };

/* The retail pair packs and costume numbers are independent of the playable
 * fight's character selection. The initial IDs are descriptor halfword 0. */
static const char *const title_motion_packs[TITLE_PAIR_COUNT] = {
    "MTAKIWOL.BIN", "MTLAUSAR.BIN", "MTAIKKAG.BIN",
    "MTJACSUI.BIN", "MTRIKPAI.BIN", "MTJEFTOU.BIN",
};

static const struct {
    const char *suffix;
    uint8_t kind, pair, body_start;
    uint16_t idle;
} title_costumes[] = {
    [0]  = {"AKI", 0,  0, 50, 0x41a},
    [20] = {"WO2", 7,  0, 50, 0x5c8},
    [4]  = {"LAU", 4,  1, 50, 0x956},
    [15] = {"SA2", 2,  1, 50, 0x3f5},
    [11] = {"AIK", 11, 2, 64, 0x2a9},
    [16] = {"KA2", 3,  2, 50, 0x953},
    [1]  = {"JAC", 1,  3, 50, 0x954},
    [21] = {"SU2", 8,  3, 50, 0x177},
    [12] = {"RIK", 12, 4, 50, 0x70c},
    [19] = {"PA2", 6,  4, 50, 0x952},
    [10] = {"TOU", 10, 5, 50, 0x40c},
    [18] = {"JE2", 5,  5, 50, 0x955},
};

typedef struct {
    vf3_fighter_view body, head;
    vf3_fighter_mesh_draw *draws;
    size_t capacity;
} title_costume_view;

enum { TITLE_CLOTH_NODES = 8, TITLE_CLOTH_HEADER_BYTES = 8, TITLE_CLOTH_RECORD_BYTES = 84,
       TITLE_CLOTH_ROW = 1 }; /* attachment row that carries a panel's matrix */

/* The simulated panels of one costume: ROB nodes whose vertex arrays retail
 * replaces every update. A chain is a node and its successor. */
typedef struct {
    vf3_fighter_view view;
    struct { uint32_t head, node, base, count; uint8_t chain; } nodes[TITLE_CLOTH_NODES];
    unsigned node_count;
} title_cloth_view;

typedef struct {
    uint16_t motion, frame, successor, loop_start;
    MtHeadCursor events, initial_events;
    MtMotionView view;
    vf3_native_motion_stream stream;
    vf3_native_motion_post_state post;
    float channels[VF3_NATIVE_MOTION_CHANNELS];
    float previous[VF3_NATIVE_MOTION_CHANNELS];
    float loop_end[VF3_NATIVE_MOTION_CHANNELS];
    bool reflected, request_flip, transition, posed, loop_prepared, reflect_seed;
} title_clip;

typedef struct {
    title_clip clip;
    vf3_title_placement placement;
    vf3_native_hand_blend hands[2];
    size_t placement_row;
    unsigned next_placement, next_cue;
    uint16_t reaction_request;
    uint32_t pose_flags;
    vf3_title_pose_adjustments aim;
    bool recorded_pose;
} title_actor_state;

typedef struct {
    title_costume_view costumes[SDL_arraysize(title_costumes)];
    loaded_asset motions[TITLE_PAIR_COUNT];
    MtFile mt[TITLE_PAIR_COUNT];
    loaded_asset collision, motion_events;
    vf3_stage_heightmap terrain;
    void *travel_data;
    vf3_title_travel travel;
    loaded_asset head_parts, cloth_parts, shadows;
    title_cloth_view cloth[SDL_arraysize(title_costumes)];
    title_actor_state actors[2];
    size_t pair;
    unsigned tick;
} title_cast;

enum { TITLE_HEAD_HEADER_BYTES = 8, TITLE_HEAD_RECORD_BYTES = 72,
       TITLE_BODY_SLOT = 0x8000 }; /* the slot is in ROB_*.POL, not MKAO_*.POL */

static uint32_t title_head_word(const unsigned char *record)
{
    uint32_t word;
    memcpy(&word, record, sizeof word);
    return SDL_Swap32LE(word);
}

static bool load_title_head_parts(const char *archive, loaded_asset *parts)
{
    char *path = NULL;
    if (SDL_asprintf(&path, "%s.title-head", archive) < 0)
        return SDL_SetError("cannot allocate opening head attachment track path");
    FILE *file = fopen(path, "rb");
    const int open_error = file ? 0 : errno;
    SDL_free(path);
    if (open_error == ENOENT) {
        fprintf(stderr, "vf3port: opening head attachments are in preview mode (track missing)\n");
        return true;
    }
    if (!file)
        return SDL_SetError("cannot open opening head attachment track: %s", strerror(open_error));
    const long size = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    bool valid = false;
    if (size > TITLE_HEAD_HEADER_BYTES && size <= 32 * 1024 * 1024 &&
        (size - TITLE_HEAD_HEADER_BYTES) % TITLE_HEAD_RECORD_BYTES == 0 &&
        fseek(file, 0, SEEK_SET) == 0) {
        parts->data = malloc((size_t)size);
        valid = parts->data && fread(parts->data, 1, (size_t)size, file) == (size_t)size &&
                memcmp(parts->data, "VF3HEAD1", TITLE_HEAD_HEADER_BYTES) == 0;
    }
    if (fclose(file) != 0 || !valid)
        return SDL_SetError("invalid opening head attachment track");

    const unsigned char *records = parts->data;
    uint32_t last = TITLE_FIRST_TA;
    for (size_t offset = TITLE_HEAD_HEADER_BYTES; offset < (size_t)size;
         offset += TITLE_HEAD_RECORD_BYTES) {
        const unsigned char *record = records + offset;
        const uint32_t ta = title_head_word(record);
        const uint32_t part = title_head_word(record + 4), costume = part >> 16;
        if (ta < last || costume >= SDL_arraysize(title_costumes) ||
            !title_costumes[costume].suffix || (part & 0xffffu) < 17)
            return SDL_SetError("invalid opening head attachment slot");
        for (unsigned word = 0; word < 16; ++word)
            if ((title_head_word(record + 8 + word * 4) & 0x7f800000u) == 0x7f800000u)
                return SDL_SetError("invalid opening head attachment matrix");
        last = ta;
    }
    parts->size = (size_t)size;
    return true;
}

/* Validates the record framing; node offsets and vertex counts are checked
 * against the POL packages when the panel views are built. */
static bool load_title_cloth_track(const char *archive, loaded_asset *parts)
{
    char *path = NULL;
    if (SDL_asprintf(&path, "%s.title-cloth", archive) < 0)
        return SDL_SetError("cannot allocate opening cloth track path");
    FILE *file = fopen(path, "rb");
    const int open_error = file ? 0 : errno;
    SDL_free(path);
    if (open_error == ENOENT) {
        fprintf(stderr, "vf3port: opening cloth panels are in preview mode (track missing)\n");
        return true;
    }
    if (!file)
        return SDL_SetError("cannot open opening cloth track: %s", strerror(open_error));
    const long length = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    bool valid = false;
    if (length > TITLE_CLOTH_HEADER_BYTES && length <= 64 * 1024 * 1024 &&
        fseek(file, 0, SEEK_SET) == 0) {
        parts->data = malloc((size_t)length);
        valid = parts->data && fread(parts->data, 1, (size_t)length, file) == (size_t)length &&
                memcmp(parts->data, "VF3CLTH1", TITLE_CLOTH_HEADER_BYTES) == 0;
    }
    if (fclose(file) != 0 || !valid)
        return SDL_SetError("invalid opening cloth track");
    const unsigned char *bytes = parts->data;
    uint32_t last = TITLE_FIRST_TA;
    size_t offset = TITLE_CLOTH_HEADER_BYTES;
    while (offset < (size_t)length) {
        if ((size_t)length - offset < TITLE_CLOTH_RECORD_BYTES)
            return SDL_SetError("truncated opening cloth track");
        const uint32_t ta = title_head_word(bytes + offset);
        const uint32_t costume = title_head_word(bytes + offset + 4);
        const uint32_t count = title_head_word(bytes + offset + 16);
        if (ta < last || costume >= SDL_arraysize(title_costumes) ||
            !title_costumes[costume].suffix || !count || count > 4096u ||
            (size_t)length - offset - TITLE_CLOTH_RECORD_BYTES < count * 24u)
            return SDL_SetError("invalid opening cloth record");
        const size_t next = offset + TITLE_CLOTH_RECORD_BYTES + count * 24u;
        for (size_t word = offset + 20; word < next; word += 4)
            if ((title_head_word(bytes + word) & 0x7f800000u) == 0x7f800000u)
                return SDL_SetError("invalid opening cloth value");
        last = ta;
        offset = next;
    }
    parts->size = (size_t)length;
    return true;
}

static uint32_t title_cloth_record_bytes(const unsigned char *record)
{
    return TITLE_CLOTH_RECORD_BYTES + title_head_word(record + 16) * 24u;
}

/* Register every node the track draws, chain heads before their successors. */
static bool collect_title_cloth_nodes(const loaded_asset *parts, unsigned costume,
                                      title_cloth_view *cloth)
{
    const unsigned char *bytes = parts->data;
    for (unsigned heads = 0; heads < 2; ++heads) {
        for (size_t offset = TITLE_CLOTH_HEADER_BYTES; offset < parts->size;
             offset += title_cloth_record_bytes(bytes + offset)) {
            const unsigned char *record = bytes + offset;
            const uint32_t head = title_head_word(record + 8), node = title_head_word(record + 12);
            if (title_head_word(record + 4) != costume || (head == node) != (heads == 0))
                continue;
            unsigned at = 0;
            while (at < cloth->node_count && cloth->nodes[at].node != node)
                ++at;
            if (at < cloth->node_count)
                continue;
            if (at == TITLE_CLOTH_NODES)
                return false;
            cloth->nodes[at].head = head;
            cloth->nodes[at].node = node;
            cloth->nodes[at].count = title_head_word(record + 16);
            ++cloth->node_count;
        }
    }
    return true;
}

static bool load_title_cloth_view(SDL_Renderer *renderer, const vf3_asset_pack *pack,
    vf3_fighter_raster *raster, const loaded_asset *parts, unsigned costume,
    title_cloth_view *cloth)
{
    if (!parts->size)
        return true;
    if (!collect_title_cloth_nodes(parts, costume, cloth))
        return SDL_SetError("too many opening cloth nodes");
    if (!cloth->node_count)
        return true;
    PolLinkNode links[TITLE_CLOTH_NODES];
    unsigned link_count = 0;
    uint8_t chain = 0;
    for (unsigned i = 0; i < cloth->node_count; ++i) {
        if (cloth->nodes[i].head != cloth->nodes[i].node)
            continue;
        links[link_count++] = (PolLinkNode){cloth->nodes[i].node, TITLE_CLOTH_ROW,
                                            POL_LINK_NEW_CHAIN};
        cloth->nodes[i].chain = chain;
        for (unsigned j = 0; j < cloth->node_count; ++j) {
            if (j == i || cloth->nodes[j].head != cloth->nodes[i].node)
                continue;
            links[link_count++] = (PolLinkNode){cloth->nodes[j].node, TITLE_CLOTH_ROW, 0};
            cloth->nodes[j].chain = chain;
            cloth->nodes[j].base = cloth->nodes[i].count;
        }
        ++chain;
    }
    if (link_count != cloth->node_count)
        return SDL_SetError("opening cloth node without its chain head");
    char pol[16], tex[16];
    snprintf(pol, sizeof pol, "ROB_%s.POL", title_costumes[costume].suffix);
    snprintf(tex, sizeof tex, "ROB_%s.TEX", title_costumes[costume].suffix);
    loaded_asset assets[2] = {{0}};
    const bool loaded = load_asset(pack, pol, &assets[0]) == 0 &&
        load_asset(pack, tex, &assets[1]) == 0 && assets[0].size <= UINT32_MAX &&
        vf3_fighter_view_init_linked(renderer, assets[0].data, (uint32_t)assets[0].size,
            assets[1].data, assets[1].size, raster, links, link_count, &cloth->view) == 0;
    release_assets(assets, SDL_arraysize(assets));
    return loaded || SDL_SetError("cannot load the cloth panels of %s", pol);
}

enum { TITLE_SHADOW_HEADER_BYTES = 8, TITLE_SHADOW_GROUP_BYTES = 8,
       TITLE_SHADOW_TRIANGLE_BYTES = 24 };

/* Groups of PVR modifier-volume faces in the retail 640x480 screen. */
static bool load_title_shadows(const char *archive, loaded_asset *shadows)
{
    char *path = NULL;
    if (SDL_asprintf(&path, "%s.title-shadow", archive) < 0)
        return SDL_SetError("cannot allocate opening shadow track path");
    FILE *file = fopen(path, "rb");
    const int open_error = file ? 0 : errno;
    SDL_free(path);
    if (open_error == ENOENT) {
        fprintf(stderr, "vf3port: opening fighter shadows are in preview mode (track missing)\n");
        return true;
    }
    if (!file)
        return SDL_SetError("cannot open opening shadow track: %s", strerror(open_error));
    const long length = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    bool valid = false;
    if (length > TITLE_SHADOW_HEADER_BYTES && length <= 128 * 1024 * 1024 &&
        fseek(file, 0, SEEK_SET) == 0) {
        shadows->data = malloc((size_t)length);
        valid = shadows->data && fread(shadows->data, 1, (size_t)length, file) == (size_t)length &&
                memcmp(shadows->data, "VF3SHDW1", TITLE_SHADOW_HEADER_BYTES) == 0;
    }
    if (fclose(file) != 0 || !valid)
        return SDL_SetError("invalid opening shadow track");
    const unsigned char *bytes = shadows->data;
    uint32_t last = TITLE_FIRST_TA;
    size_t offset = TITLE_SHADOW_HEADER_BYTES;
    while (offset < (size_t)length) {
        if ((size_t)length - offset < TITLE_SHADOW_GROUP_BYTES)
            return SDL_SetError("truncated opening shadow track");
        const uint32_t ta = title_head_word(bytes + offset);
        const uint32_t group = title_head_word(bytes + offset + 4);
        const uint32_t mode = group & 0xffu, count = group >> 8;
        if (ta < last || (mode != 1 && mode != 2) || !count || count >
            ((size_t)length - offset - TITLE_SHADOW_GROUP_BYTES) / TITLE_SHADOW_TRIANGLE_BYTES)
            return SDL_SetError("invalid opening shadow group");
        last = ta;
        offset += TITLE_SHADOW_GROUP_BYTES + (size_t)count * TITLE_SHADOW_TRIANGLE_BYTES;
    }
    shadows->size = (size_t)length;
    return true;
}

/* Darken the stage inside this update's volumes; the fighters draw later.
 * FPU_SHAD_SCALE is 0x180: intensity shadows at 128/256. */
static bool draw_title_shadows(vf3_fighter_raster *raster, const loaded_asset *shadows,
                               uint64_t ta)
{
    const unsigned char *bytes = shadows->data;
    const float scale = raster->height / 480.0f;
    const float left = (raster->width - 640.0f * scale) * 0.5f;
    bool begun = false;
    size_t offset = TITLE_SHADOW_HEADER_BYTES;
    while (offset < shadows->size) {
        const uint32_t frame = title_head_word(bytes + offset);
        const uint32_t group = title_head_word(bytes + offset + 4);
        const uint32_t count = group >> 8;
        const unsigned char *triangle = bytes + offset + TITLE_SHADOW_GROUP_BYTES;
        offset += TITLE_SHADOW_GROUP_BYTES + (size_t)count * TITLE_SHADOW_TRIANGLE_BYTES;
        if (frame > ta)
            break;
        if (frame != ta)
            continue;
        if (!begun && vf3_fighter_raster_shadow_begin(raster) != 0)
            return SDL_SetError("cannot allocate the shadow mask");
        begun = true;
        for (uint32_t i = 0; i < count; ++i, triangle += TITLE_SHADOW_TRIANGLE_BYTES) {
            float vertices[3][3];
            for (unsigned v = 0; v < 3; ++v) {
                const uint32_t position = title_head_word(triangle + v * 8);
                const uint32_t depth = title_head_word(triangle + v * 8 + 4);
                vertices[v][0] = left + (int16_t)(position & 0xffffu) / 16.0f * scale;
                vertices[v][1] = (int16_t)(position >> 16) / 16.0f * scale;
                memcpy(&vertices[v][2], &depth, sizeof depth);
            }
            vf3_fighter_raster_shadow_triangle(raster, vertices);
        }
        vf3_fighter_raster_shadow_close(raster, (group & 0xffu) == 2);
    }
    if (begun)
        vf3_fighter_raster_shadow_apply(raster, 128.0f / 256.0f);
    return true;
}

/* VF3_RASTER_DUMP=PREFIX writes the depth and shadow mask that
 * tools/raster_probe.py reads; the last frame drawn wins. */
static void dump_raster(const vf3_fighter_raster *raster)
{
    const char *prefix = getenv("VF3_RASTER_DUMP");
    if (!prefix)
        return;
    const size_t count = (size_t)raster->width * raster->height;
    const struct { const char *suffix; const void *data; size_t size; } parts[] = {
        {"depth", raster->depth, sizeof *raster->depth},
        {"shadow", raster->shadow, 1},
    };
    for (size_t i = 0; i < SDL_arraysize(parts); ++i) {
        char path[1024];
        if (!parts[i].data ||
            snprintf(path, sizeof path, "%s.%s", prefix, parts[i].suffix) >= (int)sizeof path)
            continue;
        FILE *file = fopen(path, "wb");
        const bool written = file && fwrite(parts[i].data, parts[i].size, count, file) == count;
        if (!written || fclose(file) != 0)
            fprintf(stderr, "vf3port: cannot write %s\n", path);
    }
}

static bool load_title_travel(const char *archive, const vf3_title_data *data, title_cast *cast)
{
    char *path = NULL;
    if (SDL_asprintf(&path, "%s.title-travel", archive) < 0)
        return SDL_SetError("cannot allocate opening travel path");
    FILE *file = fopen(path, "rb");
    const int open_error = file ? 0 : errno;
    SDL_free(path);
    if (open_error == ENOENT) {
        fprintf(stderr, "vf3port: opening positions are in preview mode (%s.title-travel is missing)\n",
                archive);
        return true;
    }
    if (!file)
        return SDL_SetError("cannot open the opening travel track: %s", strerror(open_error));
    const long length = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    bool valid = false;
    if (length > 0 && (size_t)length <= 16u + data->pair_count * (4u + 48u * UINT16_MAX) &&
        fseek(file, 0, SEEK_SET) == 0) {
        const size_t size = (size_t)length;
        cast->travel_data = malloc(size);
        valid = cast->travel_data && fread(cast->travel_data, 1, size, file) == size &&
                vf3_title_travel_open(cast->travel_data, size, data, &cast->travel);
    }
    if (fclose(file) != 0 || !valid)
        return SDL_SetError("invalid opening travel track for %s", archive);
    if (!vf3_title_travel_has_pair_poses(&cast->travel, data->pair_count - 1u))
        fprintf(stderr, "vf3port: opening pairs without recorded poses use the preview motion player\n");
    return true;
}

static bool load_title_model(SDL_Renderer *renderer, const vf3_asset_pack *pack,
    vf3_fighter_raster *raster, const char *prefix, const char *suffix,
    bool body, vf3_fighter_view *view)
{
    char pol[16], tex[16];
    snprintf(pol, sizeof pol, "%s_%s.POL", prefix, suffix);
    snprintf(tex, sizeof tex, "%s_%s.TEX", prefix, suffix);
    loaded_asset assets[2] = {{0}};
    bool loaded = false;
    if (load_asset(pack, pol, &assets[0]) == 0 &&
        load_asset(pack, tex, &assets[1]) == 0 && assets[0].size <= UINT32_MAX) {
        const uint32_t size = (uint32_t)assets[0].size;
        PolLinkNode links[POL_FIGHTER_LINK_COUNT];
        if (body && pol_fighter_links(assets[0].data, size, links) == 0)
            loaded = vf3_fighter_view_init_linked(renderer, assets[0].data, size,
                assets[1].data, assets[1].size, raster, links, SDL_arraysize(links), view) == 0;
        else if (!body)
            loaded = vf3_fighter_view_init_raster(renderer, assets[0].data, size,
                assets[1].data, assets[1].size, raster, view) == 0;
    }
    release_assets(assets, SDL_arraysize(assets));
    if (!loaded)
        SDL_SetError("cannot load %s and %s", pol, tex);
    return loaded;
}

static bool load_title_cast(SDL_Renderer *renderer, const vf3_asset_pack *pack,
    vf3_fighter_raster *raster, const vf3_title_data *data, title_cast *cast)
{
    if (data->pair_count != TITLE_PAIR_COUNT || !data->placement_size)
        return SDL_SetError("rebuild vf3_assets.vfa with the opening placement records");
    if (load_asset(pack, "ST0C.CLI", &cast->collision) != 0 ||
        !vf3_stage_heightmap_open(&cast->terrain, 0x0c, cast->collision.data, cast->collision.size))
        return SDL_SetError("cannot load ST0C.CLI");
    if (load_asset(pack, "MOTHEAD.BIN", &cast->motion_events) == -2)
        return SDL_SetError("cannot load MOTHEAD.BIN");
    for (size_t pair = 0; pair < TITLE_PAIR_COUNT; ++pair) {
        loaded_asset *motion = &cast->motions[pair];
        if (load_asset(pack, title_motion_packs[pair], motion) != 0 ||
            motion->size > UINT32_MAX ||
            mt_parse(motion->data, (uint32_t)motion->size, &cast->mt[pair]) != 0)
            return SDL_SetError("cannot load %s", title_motion_packs[pair]);
    }
    for (size_t i = 0; i < SDL_arraysize(title_costumes); ++i) {
        const char *suffix = title_costumes[i].suffix;
        if (!suffix)
            continue;
        title_costume_view *view = &cast->costumes[i];
        if (!load_title_model(renderer, pack, raster, "ROB", suffix, true, &view->body) ||
            !load_title_model(renderer, pack, raster, "MKAO", suffix, false, &view->head))
            return false;
        view->capacity = (size_t)view->body.scene.mesh_count + view->head.scene.mesh_count;
        view->draws = calloc(view->capacity, sizeof *view->draws);
        if (!view->draws)
            return SDL_SetError("cannot allocate opening mesh queue");
        if (!load_title_cloth_view(renderer, pack, raster, &cast->cloth_parts, (unsigned)i,
                                   &cast->cloth[i]))
            return false;
    }
    return true;
}

static void free_title_cast(title_cast *cast)
{
    for (size_t i = 0; i < SDL_arraysize(cast->costumes); ++i) {
        free(cast->costumes[i].draws);
        vf3_fighter_view_free(&cast->costumes[i].head);
        vf3_fighter_view_free(&cast->costumes[i].body);
        vf3_fighter_view_free(&cast->cloth[i].view);
    }
    release_assets(cast->motions, SDL_arraysize(cast->motions));
    release_assets(&cast->collision, 1);
    release_assets(&cast->motion_events, 1);
    release_assets(&cast->head_parts, 1);
    release_assets(&cast->cloth_parts, 1);
    release_assets(&cast->shadows, 1);
    free(cast->travel_data);
}

static bool title_pair_time(const vf3_title_data *data, const vf3_title_travel *travel,
                            uint64_t fields,
                            size_t *pair, uint16_t *local_time)
{
    /* The first authored key is active at entry. Each title update in the
     * captured 3D passage spans three NTSC fields. */
    uint64_t time = 1u + fields / 3u;
    for (size_t i = 0; i < data->pair_count; ++i) {
        vf3_title_pair_offsets offsets;
        if (!vf3_title_data_pair_offsets(data, i, &offsets))
            return false;
        const uint16_t ticks = vf3_title_travel_ticks(travel, i);
        if (ticks) {
            if (time <= ticks || i + 1 == data->pair_count) {
                *pair = i;
                *local_time = (uint16_t)SDL_min(time, ticks);
                return true;
            }
            time -= ticks;
            continue;
        }
        if (time < offsets.duration || i + 1 == data->pair_count) {
            *pair = i;
            *local_time = (uint16_t)SDL_min(time, offsets.duration - 1u);
            return true;
        }
        time -= offsets.duration;
    }
    return false;
}

static bool sample_title_camera(const vf3_title_data *data, size_t pair, uint16_t time,
                                vf3_stage_camera *camera)
{
    vf3_title_camera_record record;
    vf3_title_pair_offsets offsets;
    if (!vf3_title_data_pair_offsets(data, pair, &offsets))
        return false;
    if (!vf3_title_data_camera_at(data, pair, SDL_min(time, offsets.duration - 1u), &record)) {
        vf3_title_pair_offsets previous;
        if (!pair || !vf3_title_data_pair_offsets(data, pair - 1, &previous) ||
            !vf3_title_data_camera_at(data, pair - 1, previous.duration - 1, &record))
            return false;
    }
    *camera = vf3_stage_camera_look_at(record.eye, record.target, 0x2000u);
    return true;
}

static bool draw_title_slot(SDL_Renderer *renderer, vf3_fighter_view *view, uint32_t slot,
    const vf3_native_fighter *fighter, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    unsigned attachment, vf3_stage_projection root, bool required)
{
    for (uint32_t i = 0; i < view->scene.model_count; ++i) {
        const PolModel *model = &view->scene.models[i];
        if (model->slot_index != slot)
            continue;
        for (uint32_t mesh = 0; mesh < model->mesh_count; ++mesh) {
            if (vf3_fighter_view_draw_attachment_mesh(renderer, view, fighter, model->first_mesh + mesh,
                    matrices, NULL, attachment, NULL, root.x, root.y, root.scale) != 0)
                return false;
        }
        return model->mesh_count > 0 || !required;
    }
    return !required;
}

static bool draw_title_head_parts(SDL_Renderer *renderer, vf3_fighter_view *view,
    vf3_fighter_view *body, const loaded_asset *parts, uint64_t ta, unsigned costume, const vf3_native_fighter *fighter,
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], vf3_stage_projection root, bool trace)
{
    if (!parts->size)
        return true;
    const unsigned char *records = (const unsigned char *)parts->data + TITLE_HEAD_HEADER_BYTES;
    const size_t count = (parts->size - TITLE_HEAD_HEADER_BYTES) / TITLE_HEAD_RECORD_BYTES;
    size_t lo = 0, hi = count;
    while (lo < hi) {
        const size_t mid = lo + (hi - lo) / 2;
        if (title_head_word(records + mid * TITLE_HEAD_RECORD_BYTES) < ta)
            lo = mid + 1;
        else
            hi = mid;
    }
    float head[16];
    memcpy(head, matrices[1], sizeof head);
    bool drawn = true;
    for (size_t i = lo; i < count && drawn; ++i) {
        const unsigned char *record = records + i * TITLE_HEAD_RECORD_BYTES;
        if (title_head_word(record) != ta)
            break;
        const uint32_t part = title_head_word(record + 4);
        if ((part >> 16) != costume)
            continue;
        const unsigned slot = part & 0xffffu;
        for (unsigned word = 0; word < 16; ++word) {
            const uint32_t bits = title_head_word(record + 8 + word * 4);
            memcpy(&matrices[1][word], &bits, sizeof bits);
        }
        drawn = slot & TITLE_BODY_SLOT
            ? draw_title_slot(renderer, body, slot & ~TITLE_BODY_SLOT, fighter, matrices, 1, root, true)
            : draw_title_slot(renderer, view, slot, fighter, matrices, 1, root, true);
        if (trace) {
            fprintf(stderr, "title head costume=%u slot=%u", costume, slot);
            for (unsigned word = 0; word < 16; ++word)
                fprintf(stderr, " %.9g", matrices[1][word]);
            fputc('\n', stderr);
        }
    }
    memcpy(matrices[1], head, sizeof head);
    return drawn;
}

/* Retail 0x8c08dee6 indexes 0x0c0fa8c8 by costume byte, including alternates. */
static const float title_eye_socket[SDL_arraysize(title_costumes)][3] = {
    [0]  = {0.0690599903f, -0.0313899964f, 0.136989981f},
    [1]  = {0.0704699904f, -0.0297899973f, 0.136329979f},
    [4]  = {0.0965399891f, -0.0284499954f, 0.14827998f},
    [10] = {0.0685499907f, -0.0277899951f, 0.127139986f},
    [11] = {0.085999988f, -0.0269999951f, 0.105509989f},
    [12] = {0.112060033f, -0.0301395953f, 0.146599069f},
    [15] = {0.0745199919f, -0.0291399956f, 0.152779981f},
    [16] = {0.0933999866f, -0.0312499981f, 0.15229997f},
    [18] = {0.0961199924f, -0.0318599977f, 0.170319974f},
    [19] = {0.0714799836f, -0.028459996f, 0.126379982f},
    [20] = {0.0990299881f, -0.0320599936f, 0.175719976f},
    [21] = {0.0931199864f, -0.0309099946f, 0.165449977f},
};

/* Replace each panel's vertices with this update's simulated ones and draw its
 * chain under the captured matrix. */
static bool draw_title_cloth(SDL_Renderer *renderer, title_cloth_view *cloth,
    const loaded_asset *parts, uint64_t ta, unsigned costume, const vf3_native_fighter *fighter,
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], vf3_stage_projection root)
{
    if (!cloth->node_count)
        return true;
    const unsigned char *bytes = parts->data;
    const unsigned char *found[TITLE_CLOTH_NODES] = {0};
    for (size_t offset = TITLE_CLOTH_HEADER_BYTES; offset < parts->size;
         offset += title_cloth_record_bytes(bytes + offset)) {
        const unsigned char *record = bytes + offset;
        if (title_head_word(record) > ta)
            break;
        if (title_head_word(record) != ta || title_head_word(record + 4) != costume)
            continue;
        for (unsigned i = 0; i < cloth->node_count; ++i)
            if (cloth->nodes[i].node == title_head_word(record + 12) &&
                cloth->nodes[i].count == title_head_word(record + 16))
                found[i] = record;
    }
    float row[16];
    memcpy(row, matrices[TITLE_CLOTH_ROW], sizeof row);
    bool drawn = true;
    for (unsigned i = 0; i < cloth->node_count && drawn; ++i) {
        const unsigned chain = cloth->nodes[i].chain;
        if (cloth->nodes[i].head != cloth->nodes[i].node || !found[i])
            continue;
        /* A successor's strips also index its head's vertices: update both. */
        for (uint32_t v = 0; v < cloth->view.scene.mesh_count; ++v) {
            const PolMesh *mesh = &cloth->view.scene.meshes[v];
            if (!mesh->linked || mesh->chain != chain)
                continue;
            for (uint32_t at = mesh->first_index; at < mesh->first_index + mesh->index_count; ++at) {
                PolMeshVertex *vertex = &cloth->view.scene.vertices[cloth->view.scene.indices[at]];
                for (unsigned n = 0; n < cloth->node_count; ++n) {
                    const uint32_t local = vertex->source - cloth->nodes[n].base;
                    if (cloth->nodes[n].chain != chain || !found[n] ||
                        vertex->source < cloth->nodes[n].base || local >= cloth->nodes[n].count)
                        continue;
                    float value[6];
                    for (unsigned word = 0; word < 6; ++word) {
                        const uint32_t bits = title_head_word(found[n] + TITLE_CLOTH_RECORD_BYTES +
                                                              local * 24u + word * 4u);
                        memcpy(&value[word], &bits, sizeof bits);
                    }
                    vertex->x = value[0]; vertex->y = value[1]; vertex->z = value[2];
                    vertex->nx = value[3]; vertex->ny = value[4]; vertex->nz = value[5];
                }
            }
        }
        for (unsigned word = 0; word < 16; ++word) {
            const uint32_t bits = title_head_word(found[i] + 20 + word * 4);
            memcpy(&matrices[TITLE_CLOTH_ROW][word], &bits, sizeof bits);
        }
        for (uint32_t m = 0; m < cloth->view.scene.mesh_count && drawn; ++m) {
            const PolMesh *mesh = &cloth->view.scene.meshes[m];
            if (mesh->linked && mesh->chain == chain)
                drawn = vf3_fighter_view_draw_attachment_mesh(renderer, &cloth->view, fighter, m,
                    matrices, NULL, TITLE_CLOTH_ROW, NULL, root.x, root.y, root.scale) == 0;
        }
    }
    memcpy(matrices[TITLE_CLOTH_ROW], row, sizeof row);
    return drawn;
}

static bool draw_title_eyes(SDL_Renderer *renderer, vf3_fighter_view *head,
    const vf3_native_fighter *fighter, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    vf3_stage_projection root, unsigned costume, const uint16_t turns[2][2])
{
    enum { HEAD_ATTACHMENT = 1, EYE_SLOT = 16 };
    float socket[3], head_matrix[16];
    memcpy(socket, title_eye_socket[costume], sizeof socket);
    memcpy(head_matrix, matrices[HEAD_ATTACHMENT], sizeof head_matrix);
    bool drawn = true;
    for (unsigned side = 0; side < 2 && drawn; ++side) {
        float translated[16], yaw[16], pitch[16], eye[16];
        /* 0x8c08df84 and 0x8c08df8e apply Y, then negate and apply Z. */
        vf3_native_matrix_translate_local(head_matrix, socket, translated);
        vf3_native_matrix_euler_z_y_x(0, turns[side][0], 0, yaw);
        vf3_native_matrix_euler_z_y_x((uint16_t)-turns[side][1], 0, 0, pitch);
        vf3_native_matrix_multiply(translated, yaw, eye);
        vf3_native_matrix_multiply(eye, pitch, matrices[HEAD_ATTACHMENT]);
        drawn = draw_title_slot(renderer, head, EYE_SLOT, fighter, matrices,
                                HEAD_ATTACHMENT, root, true);
        socket[1] = -socket[1];
    }
    memcpy(matrices[HEAD_ATTACHMENT], head_matrix, sizeof head_matrix);
    return drawn;
}

static bool draw_title_hands(SDL_Renderer *renderer, vf3_fighter_view *body,
    const vf3_native_fighter *fighter, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    vf3_stage_projection root, const vf3_native_hand_blend hands[2])
{
    const vf3_native_hand_geometry *geometry = vf3_native_title_hand_geometry(fighter->fighter_kind);
    for (unsigned side = 0; side < 2; ++side) {
        vf3_native_finger_turns turns[VF3_NATIVE_HAND_FINGERS];
        for (unsigned finger = 0; finger < VF3_NATIVE_HAND_FINGERS; ++finger) {
            const int16_t *row = hands[side].current + finger * 5;
            turns[finger] = (vf3_native_finger_turns){row[0], row[1], row[2], row[3], row[4]};
        }
        const unsigned wrist = 5 + 4 * side;
        float parts[VF3_NATIVE_HAND_PARTS][16];
        vf3_native_hand_matrices(matrices[wrist], geometry, turns, side != 0, parts);
        for (unsigned part = 0; part < VF3_NATIVE_HAND_PARTS; ++part) {
            memcpy(matrices[wrist], parts[part], sizeof matrices[wrist]);
            if (!draw_title_slot(renderer, body, 1 + side * VF3_NATIVE_HAND_PARTS + part,
                                 fighter, matrices, wrist, root, true))
                return false;
        }
    }
    return true;
}

static bool select_title_clip(const title_cast *cast, const MtFile *mt,
                              uint16_t request, bool placement, title_clip *clip)
{
    const uint16_t motion = request & 0x1fffu;
    title_clip next = { .motion = motion };
    if (vf3_native_motion_load(mt, motion, 0, &next.view, &next.stream) != 0 ||
        !next.view.initial_cycle)
        return false;

    next.stream.cycle = next.view.initial_cycle;
    next.post.cycle = next.stream.cycle;
    next.post.stage_flags = 0x10000000u;
    memcpy(next.post.quantized, clip->post.quantized, sizeof next.post.quantized);
    /* 0x0c0ad2a2 toggles for the outgoing motion and the mirrored request. */
    next.request_flip = (request & 0x8000u) != 0;
    next.reflected = !placement && (clip->reflected != clip->request_flip);
    next.reflected = next.reflected != next.request_flip;
    const loaded_asset *head = &cast->motion_events;
    mt_head_open(head->data, head->size, motion, &next.initial_events);
    mt_head_initial_link(head->data, head->size, motion, &next.successor);
    next.events = next.initial_events;
    MtHeadMotionInfo info;
    if (mt_head_motion_info(head->data, head->size, motion, &info)) {
        /* Frame-one installation in 0x0c09f276. */
        uint16_t end = placement || (info.flags & 0x3000u) ? 15 : 8;
        if (!placement && (info.flags & 0x08020000u) == 0x08020000u)
            end = 2;
        if (next.stream.cycle <= 9)
            end = next.stream.cycle;
        next.post.band_middle = end;
        const bool permits_transition = (info.flags & 0x40000u) ?
            !(info.flags & 0x80000000u) : !(info.flags & 0xc000u);
        next.transition = !placement && clip->posed && permits_transition && !(request & 0x6000u) &&
                          !(info.flags & 4u) && (info.flags & 0x20100u) != 0x20100u;
        if (next.transition)
            memcpy(next.previous, clip->channels, sizeof next.previous);
        /* Seed kind zero uses the costume's initial motion at frame one.
         * Other kinds use different descriptor rows. */
        if (!info.loop_seed && !(info.flags & 0x02000004u) &&
            !(request & 0x6000u) && next.stream.cycle > 9) {
            next.loop_start = next.stream.cycle < 16 ? end + 1u : next.stream.cycle - 7u;
            next.reflect_seed = next.reflected != ((info.flags & 0x400u) != 0);
        }
    }
    *clip = next;
    clip->stream.ops = clip->view.ops;
    return true;
}

static void advance_title_clip(const title_cast *cast, const MtFile *mt,
                               title_clip *clip, bool fallback_loop,
                               unsigned actor, uint16_t opponent_motion)
{
    if (clip->frame < clip->stream.cycle) {
        ++clip->frame;
        return;
    }
    /* 0x0c0ae0ec resets the timed cursor for 0x7fff. */
    if (clip->successor == 0x7fffu || fallback_loop) {
        clip->frame = 1;
        clip->events = clip->initial_events;
        clip->loop_prepared = false;
        return;
    }
    uint16_t successor = clip->successor;
    if (successor == 0x7ffeu) {
        /* 0x0c0aa610, table 0x0c102d6c. The opening checkpoints have
         * zero in the scene word at 0x0c29bcd8. */
        static const uint16_t choices[] = {
            0x17f, 0x17d, 0x177, 0x178, 0x17a, 0x17b, 0x17c, 0x177,
        };
        successor = choices[(actor + opponent_motion) & 7u];
    }
    if (successor && select_title_clip(cast, mt, successor, false, clip))
        clip->frame = 1;
}

static bool evaluate_title_clip(vf3_native_pose_workspace *workspace, const MtFile *mt,
                                title_clip *clip, uint8_t kind, uint16_t idle)
{
    clip->post.frame = clip->frame;
    clip->post.fighter_kind = kind;
    if (vf3_native_motion_eval(&clip->stream, (int32_t)clip->frame << 8, clip->channels) != 0 ||
        vf3_native_motion_postprocess(workspace, &clip->post, clip->channels) != 0 ||
        (clip->reflected && vf3_native_motion_reflect(clip->channels) != 0))
        return false;
    if (clip->transition) {
        if (!clip->posed && vf3_native_motion_align_reference(clip->channels,
                clip->channels, clip->previous) != 0)
            return false;
        if (vf3_native_motion_blend_transition(workspace, clip->frame, 0, 0,
                clip->post.band_middle, clip->previous, clip->channels) < 0)
            return false;
        if (clip->frame >= clip->post.band_middle)
            clip->transition = false;
    }
    if (clip->loop_start && clip->frame >= clip->loop_start &&
        clip->loop_start < clip->stream.cycle) {
        if (!clip->loop_prepared) {
            MtMotionView idle_view;
            vf3_native_motion_stream idle_stream;
            float seed[VF3_NATIVE_MOTION_CHANNELS];
            if (vf3_native_motion_load(mt, idle, clip->stream.cycle, &idle_view, &idle_stream) != 0 ||
                vf3_native_motion_eval(&idle_stream, 0x100, seed) != 0 ||
                (clip->reflect_seed && vf3_native_motion_reflect(seed) != 0) ||
                vf3_native_motion_prepare_loop(&clip->stream, clip->reflected, clip->channels,
                                              seed, clip->loop_end) != 0)
                return false;
            clip->loop_prepared = true;
        }
        if (vf3_native_motion_blend_loop(workspace, (uint32_t)clip->frame << 8,
                clip->loop_start, clip->stream.cycle, clip->loop_end, clip->channels) < 0)
            return false;
    }
    clip->posed = true;
    return true;
}

static bool advance_title_actor(const vf3_title_data *data, title_cast *cast,
    vf3_native_pose_workspace *workspace, unsigned actor)
{
    title_actor_state *state = &cast->actors[actor];
    const size_t pair = cast->pair;
    const unsigned tick = cast->tick;
    vf3_title_placement *placement = &state->placement;
    title_clip *clip = &state->clip;
    vf3_title_pose_sample sample;
    state->recorded_pose = vf3_title_travel_pose(&cast->travel, pair, (uint16_t)(tick + 1u),
                                                 actor, &sample);
    if (tick == state->next_placement) {
        const unsigned previous = clip->posed ? placement->costume : UINT_MAX;
        if (!vf3_title_data_placement(data, pair, actor, state->placement_row++, placement))
            return SDL_SetError("invalid placement for opening pair %zu actor %u", pair + 1, actor);
        const unsigned costume = placement->costume;
        if (costume >= SDL_arraysize(title_costumes) || !title_costumes[costume].suffix)
            return SDL_SetError("unmapped opening costume %u", costume);
        if (costume != previous) {
            *clip = (title_clip){0};
            vf3_native_title_hands_init(title_costumes[costume].kind, state->hands);
        }
        /* 0x0c0670d8 retains hands and sets the blend override to 0xff. */
        const MtFile *mt = &cast->mt[title_costumes[costume].pair];
        if (!select_title_clip(cast, mt, title_costumes[costume].idle, true, clip))
            return SDL_SetError("missing opening idle motion for %s", title_costumes[costume].suffix);
        state->next_placement = state->placement_row <
            vf3_title_data_placement_count(data, pair, actor) ?
            tick + (placement->delay_word & 0xffffu) : UINT_MAX;
    }
    const unsigned costume = placement->costume;
    const MtFile *mt = &cast->mt[title_costumes[costume].pair];
    if (state->recorded_pose) {
        clip->motion = sample.motion;
        clip->frame = sample.frame;
        clip->posed = true;
        memcpy(clip->channels, sample.channels, sizeof clip->channels);
        state->pose_flags = sample.flags;
        state->aim = sample.aim;
        for (unsigned hand = 0; hand < 2; ++hand)
            memcpy(state->hands[hand].current, sample.hand_turns[hand], sizeof sample.hand_turns[hand]);
        return true;
    }
    if (tick == state->next_cue) {
        vf3_title_actor_record command;
        uint16_t start;
        if (!vf3_title_data_actor_at(data, pair, actor, (uint16_t)tick, &command, &start))
            return SDL_SetError("invalid command for opening pair %zu actor %u", pair + 1, actor);
        /* This authored pair command installs both clips on the same update.
         * The cold actor traces at TA 285 show Akira 0x0d and Wolf 0x0e. */
        if (pair == 0 && actor == 0 && command.command == 0x0c00000du)
            cast->actors[1].reaction_request = 0x000eu;
        if ((uint16_t)command.command && title_costumes[costume].pair == pair)
            select_title_clip(cast, mt, (uint16_t)command.command, false, clip);
        state->next_cue = start + (command.delay_word & 0xffffu);
    }
    if (!pair && actor == 1) {
        /* These first-pair reactions come from actor updates rather than the
         * authored cue stream. Their ticks are measured relative to TA 149. */
        static const struct { unsigned tick; uint16_t motion; } wolf_reactions[] = {
            {135, 0x09c}, {222, 0x60f}, {268, 0x1a3},
            {289, 0x60f}, {300, 0x60f}, {362, 0x06d},
        };
        for (size_t i = 0; i < SDL_arraysize(wolf_reactions); ++i) {
            if (tick == wolf_reactions[i].tick)
                state->reaction_request = wolf_reactions[i].motion;
        }
    }
    if (state->reaction_request) {
        const uint16_t request = state->reaction_request;
        state->reaction_request = 0;
        if (!select_title_clip(cast, mt, request, false, clip))
            return SDL_SetError("missing opening reaction 0x%x", (unsigned)request);
    }
    advance_title_clip(cast, mt, clip,
        !cast->motion_events.data && clip->motion == title_costumes[costume].idle,
        actor, cast->actors[1u - actor].clip.motion);
    if (!evaluate_title_clip(workspace, mt, clip, title_costumes[costume].kind,
                             title_costumes[costume].idle))
        return SDL_SetError("cannot evaluate %s opening motion 0x%x",
                            title_costumes[costume].suffix, (unsigned)clip->motion);
    vf3_native_title_hands_step(title_costumes[costume].kind, state->hands, &clip->events,
                                clip->frame, clip->reflected);
    return true;
}

static bool advance_title_cast(const vf3_title_data *data, title_cast *cast,
    vf3_native_pose_workspace *workspace, uint16_t time)
{
    /* The opening motion dispatcher visits actor 0, then actor 1. */
    for (; cast->tick <= time; ++cast->tick)
        for (unsigned actor = 0; actor < SDL_arraysize(cast->actors); ++actor)
            if (!advance_title_actor(data, cast, workspace, actor))
                return false;
    return true;
}

static bool sample_title_cast(const vf3_title_data *data, title_cast *cast,
    vf3_native_pose_workspace *workspace, size_t pair, uint16_t time)
{
    if (cast->pair > pair || (cast->pair == pair && cast->tick > (unsigned)time + 1u)) {
        memset(cast->actors, 0, sizeof cast->actors);
        cast->pair = cast->tick = 0;
    }
    while (cast->pair < pair) {
        vf3_title_pair_offsets offsets;
        if (!vf3_title_data_pair_offsets(data, cast->pair, &offsets) || offsets.duration < 2)
            return SDL_SetError("invalid opening pair duration");
        /* Camera time is one step ahead of the actor, including at the cut. */
        const uint16_t last_tick = vf3_title_travel_has_pair_poses(&cast->travel, cast->pair) ?
                                   vf3_title_travel_ticks(&cast->travel, cast->pair) - 1u :
                                   offsets.duration - 2u;
        if (!advance_title_cast(data, cast, workspace, last_tick))
            return false;
        ++cast->pair;
        cast->tick = 0;
        for (unsigned actor = 0; actor < SDL_arraysize(cast->actors); ++actor) {
            title_actor_state *next = &cast->actors[actor];
            next->placement_row = next->next_placement = next->next_cue = 0;
        }
    }
    return advance_title_cast(data, cast, workspace, time);
}

static bool draw_title_actor(SDL_Renderer *renderer, vf3_fighter_raster *raster,
    title_cast *cast, vf3_native_pose_workspace *workspace,
    const vf3_stage_camera *camera, uint16_t time, uint64_t ta, unsigned actor, bool trace)
{
    const title_actor_state *state = &cast->actors[actor];
    const unsigned costume = state->placement.costume;
    title_costume_view *view = &cast->costumes[costume];
    const uint8_t kind = title_costumes[costume].kind;
    float position[3], matrices[VF3_NATIVE_ATTACHMENT_COUNT][16];
    const bool positioned = cast->travel.pair_count ?
        vf3_title_travel_position(&cast->travel, cast->pair, time, actor, position) :
        vf3_stage_title_position(&cast->terrain, &state->placement, position);
    /* Wolf's 0x1a3 and 0x60f reactions have actor bit 0x20000000 set
     * at TA 427 and 445. Seven-pass uses the recorded origin as the pelvis. */
    const bool pelvis_origin = cast->travel.pair_count && !cast->pair && actor == 1 &&
        (state->clip.motion == 0x1a3u || state->clip.motion == 0x60fu);
    const uint32_t actor_flags = state->recorded_pose ? (state->pose_flags & 0x20000000u) :
                                 (pelvis_origin ? 0x20000000u : 0u);
    uint16_t yaw = state->placement.yaw;
    vf3_title_travel_yaw(&cast->travel, cast->pair, time, actor, &yaw);
    if (!positioned || vf3_native_title_motion_pose(workspace, state->clip.channels, kind, position,
                                     yaw, actor_flags, state->recorded_pose ? &state->aim : NULL,
                                     matrices) != 0)
        return SDL_SetError("cannot pose %s using opening motion 0x%x",
                            title_costumes[costume].suffix, (unsigned)state->clip.motion);
    if (trace) {
        fprintf(stderr, "title pose pair=%zu time=%u actor=%u motion=%04x frame=%u yaw=%04x "
                        "origin=(%.9g,%.9g,%.9g) pelvis=(%.9g,%.9g,%.9g) "
                        "wrist_left=(%.9g,%.9g,%.9g) wrist_right=(%.9g,%.9g,%.9g)\n",
                cast->pair + 1u, (unsigned)time, actor, (unsigned)state->clip.motion,
                (unsigned)state->clip.frame, (unsigned)yaw,
                position[0], position[1], position[2],
                matrices[0][12], matrices[0][13], matrices[0][14],
                matrices[5][12], matrices[5][13], matrices[5][14],
                matrices[9][12], matrices[9][13], matrices[9][14]);
        fprintf(stderr, "title matrices actor=%u", actor);
        for (unsigned joint = 0; joint < VF3_NATIVE_ATTACHMENT_COUNT; ++joint)
            for (unsigned word = 0; word < 16; ++word)
                fprintf(stderr, " %.9g", matrices[joint][word]);
        fputc('\n', stderr);
    }
    const vf3_stage_projection root = vf3_stage_project(camera, matrices[0][12],
                                                         matrices[0][13], matrices[0][14]);
    size_t count = 0;
    if (vf3_fighter_view_queue_links(view->draws, &count, view->capacity,
            &view->body, matrices, NULL) != 0 ||
        vf3_fighter_view_queue_title_parts(view->draws, &count, view->capacity,
            &view->body, &view->head, title_costumes[costume].body_start, matrices, NULL) != 0)
        return SDL_SetError("cannot assemble %s opening meshes", title_costumes[costume].suffix);
    const vf3_native_fighter fighter = { .fighter_kind = kind, .facing = 1, .action = VF3_NATIVE_IDLE };
    uint16_t eye_turns[2][2] = {{0}};
    bool eyes_submitted = true;
    if (!vf3_title_travel_eye_turns(&cast->travel, cast->pair, time, actor, eye_turns,
                                   &eyes_submitted) && costume == 0) {
        /* Without the captured gaze track, preview Akira's TA 218 close-up turn. */
        eye_turns[0][1] = eye_turns[1][1] = 0x0645;
    }
    raster->camera = camera;
    raster->actor_scale = 1.0f;
    raster->actor_depth = root.depth;
    if (vf3_fighter_view_draw_queued(renderer, view->draws, count, &fighter,
            matrices, NULL, NULL, root.x, root.y, root.scale) != 0 ||
        !draw_title_slot(renderer, &view->head, 1, &fighter, matrices, 1, root, false) ||
        (eyes_submitted && !draw_title_eyes(renderer, &view->head, &fighter, matrices, root,
                                           costume, eye_turns)) ||
        !draw_title_head_parts(renderer, &view->head, &view->body, &cast->head_parts, ta, costume,
                               &fighter, matrices, root, trace) ||
        !draw_title_cloth(renderer, &cast->cloth[costume], &cast->cloth_parts, ta, costume,
                          &fighter, matrices, root) ||
        !draw_title_hands(renderer, &view->body, &fighter, matrices, root, state->hands))
        return SDL_SetError("cannot draw %s opening meshes", title_costumes[costume].suffix);
    return true;
}

static SDL_Texture *load_opening_logo(SDL_Renderer *renderer, const vf3_asset_pack *pack)
{
    enum { SIDE = 512, PIXELS = SIDE * SIDE };
    const PolTextureDesc desc = { .width = SIDE, .height = SIDE, .raw_flags = 0x100 };
    uint8_t *asset = malloc(PIXELS * 2u);
    uint32_t *pixels = malloc(PIXELS * sizeof *pixels);
    SDL_Texture *logo = NULL;
    size_t size = 0;
    if (asset && pixels &&
        vf3_asset_pack_read(pack, "CP_LOGO.BIN", asset, PIXELS * 2u, &size) == 0 &&
        size == PIXELS * 2u &&
        vf3_pvr_texture_decode(asset, size, &desc, pixels, PIXELS) == 0) {
        logo = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888, SDL_TEXTUREACCESS_STATIC, SIDE, SIDE);
        if (logo && (!SDL_UpdateTexture(logo, NULL, pixels, SIDE * (int)sizeof *pixels) ||
                     !SDL_SetTextureBlendMode(logo, SDL_BLENDMODE_BLEND) ||
                     !SDL_SetTextureScaleMode(logo, SDL_SCALEMODE_LINEAR))) {
            SDL_DestroyTexture(logo);
            logo = NULL;
        }
    }
    free(pixels);
    free(asset);
    return logo;
}

/* The retail title submits the CP_LOGO sprite for 128 NTSC fields. The
 * texture coordinates and vertex positions come from TA frame 24. */
static int play_opening_logo(SDL_Renderer *renderer, const vf3_asset_pack *pack)
{
    SDL_Texture *logo = load_opening_logo(renderer, pack);
    if (!logo) return -1;
    if (!SDL_SetRenderLogicalPresentation(renderer, 640, 476, SDL_LOGICAL_PRESENTATION_LETTERBOX)) {
        SDL_DestroyTexture(logo);
        return -1;
    }
    const float left = 0.0000019669532776f;
    const float right = 0.96875f;
    const float top = 0.99609375f, bottom = 0.25f;
    SDL_Vertex vertices[] = {
        {{0, 8},           {1, 1, 1, 1}, {left, top}},
        {{639.84375f, 8},  {1, 1, 1, 1}, {right, top}},
        {{0, 486.75f},     {1, 1, 1, 1}, {left, bottom}},
        {{639.84375f, 486.75f}, {1, 1, 1, 1}, {right, bottom}},
    };
    const int indices[] = {0, 1, 2, 1, 3, 2};
    const uint64_t start = SDL_GetTicksNS();
    const uint64_t field_ns = 16683350u;
    unsigned shown = 128u;
    int result = 0;
    for (;;) {
        SDL_Event ev;
        while (SDL_PollEvent(&ev)) {
            if (ev.type == SDL_EVENT_QUIT ||
                (ev.type == SDL_EVENT_KEY_DOWN && ev.key.scancode == SDL_SCANCODE_ESCAPE)) {
                result = 1;
                goto done;
            }
        }
        const unsigned field = (unsigned)((SDL_GetTicksNS() - start) / field_ns);
        if (field >= 128u) break;
        if (field != shown) {
            const float alpha = (float)SDL_min(255u, 5u + 8u * (field / 2u)) / 255.0f;
            for (unsigned i = 0; i < SDL_arraysize(vertices); ++i)
                vertices[i].color.a = alpha;
            if (!SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255) ||
                !SDL_RenderClear(renderer) ||
                !SDL_SetRenderDrawColor(renderer, 255, 255, 255, 255) ||
                !SDL_RenderFillRect(renderer, NULL) ||
                !SDL_RenderGeometry(renderer, logo, vertices, SDL_arraysize(vertices),
                                    indices, SDL_arraysize(indices)) ||
                !SDL_RenderPresent(renderer)) {
                result = -1;
                break;
            }
            shown = field;
        }
        SDL_Delay(1);
    }
done:
    SDL_DestroyTexture(logo);
    return result;
}

static void draw_sky_sprite(SDL_Renderer *renderer, SDL_Texture *texture,
                            vf3_stage_sky_sprite sprite, float fog)
{
    const float scale = HEIGHT / 480.0f;
    const float x = (WIDTH - 640.0f * scale) * 0.5f + sprite.x * scale;
    const float y = sprite.y * scale;
    const float width = sprite.width * scale;
    const float height = sprite.height * scale;
    const float left = SDL_max(0.0f, x), right = SDL_min((float)WIDTH, x + width);
    const float top = SDL_max(0.0f, y), bottom = SDL_min((float)HEIGHT, y + height);
    if (left >= right || top >= bottom)
        return;
    const float u_origin = 9.83476639e-7f;
    const float u_per_pixel = (sprite.u_end - u_origin) / width;
    const float v_per_pixel = (sprite.v_end - sprite.v_start) / height;
    const float u_start = u_origin + (left - x) * u_per_pixel;
    const float u_end = u_origin + (right - x) * u_per_pixel;
    const float v_start = sprite.v_start + (top - y) * v_per_pixel;
    const float v_end = sprite.v_start + (bottom - y) * v_per_pixel;
    const SDL_Vertex vertices[] = {
        {{left, top},     {1, 1, 1, 1}, {u_start, v_start}},
        {{right, top},    {1, 1, 1, 1}, {u_end,   v_start}},
        {{right, bottom}, {1, 1, 1, 1}, {u_end,   v_end}},
        {{left, bottom},  {1, 1, 1, 1}, {u_start, v_end}},
    };
    const int indices[] = {0, 1, 2, 0, 2, 3};
    SDL_SetTextureScaleMode(texture, sprite.nearest ? SDL_SCALEMODE_NEAREST : SDL_SCALEMODE_LINEAR);
    SDL_RenderGeometry(renderer, texture, vertices, SDL_arraysize(vertices),
                       indices, SDL_arraysize(indices));
    if (fog > 0.0f) {
        /* A constant-depth sprite blends toward the fog colour by one factor. */
        SDL_Vertex veil[SDL_arraysize(vertices)];
        memcpy(veil, vertices, sizeof veil);
        for (size_t i = 0; i < SDL_arraysize(veil); ++i)
            veil[i].color = (SDL_FColor){VF3_FIGHTER_FOG_RED / 255.0f,
                VF3_FIGHTER_FOG_GREEN / 255.0f, VF3_FIGHTER_FOG_BLUE / 255.0f, fog};
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
        SDL_RenderGeometry(renderer, NULL, veil, SDL_arraysize(veil),
                           indices, SDL_arraysize(indices));
        SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
    }
}

static void draw_stage_sky(SDL_Renderer *renderer, SDL_Texture *const textures[2],
                           const vf3_camera_filter *camera, uint8_t stage, float fog)
{
    vf3_stage_sky_sprite sprites[VF3_STAGE_SKY_MAX_SPRITES];
    const float left_edge = (640.0f - WIDTH * 480.0f / HEIGHT) * 0.5f;
    const size_t count = stage == 1 ? vf3_stage_st01_sky(camera, left_edge, 640.0f - left_edge, sprites) :
                                     vf3_stage_st0c_sky(camera, sprites);
    /* Continue the first tile into the SDL view's extra left margin. */
    for (size_t i = 0; i < count; ++i) {
        SDL_Texture *texture = textures[sprites[i].texture_page];
        if ((!sprites[i].nearest && stage == 1) || (stage == 0x0c && i + 1 != count &&
            sprites[i].x > left_edge)) {
            vf3_stage_sky_sprite extra = sprites[i];
            extra.x -= extra.width;
            draw_sky_sprite(renderer, texture, extra, fog);
        }
        draw_sky_sprite(renderer, texture, sprites[i], fog);
    }
}

typedef struct {
    const vf3_stage_heightmap *terrain;
    vf3_native_pose_workspace *workspace;
    const vf3_native_motion_bank *banks;
    const vf3_native_motion_player *players;
    const vf3_native_fighter *first;
    bool failed;
} fight_contact_pose;

static float fight_ground_height(const void *context, const vf3_native_fighter *fighter)
{
    float origin[3];
    vf3_stage_fighter_position(context, fighter, origin);
    return origin[1];
}

static int sample_contact_capsules(fight_contact_pose *contact,
    const vf3_native_fighter *fighter, vf3_native_action strike,
    vf3_native_capsule capsules[VF3_NATIVE_CAPSULE_LIMIT])
{
    const size_t index = fighter != contact->first;
    float origin[3];
    vf3_stage_fighter_position(contact->terrain, fighter, origin);
    return vf3_native_fight_motion_capsules(contact->workspace, fighter,
        &contact->banks[index], &contact->players[index], origin, strike, capsules);
}

static int fight_pose_contact(void *context, const vf3_native_fighter *attacker,
                              const vf3_native_fighter *defender)
{
    fight_contact_pose *contact = context;
    vf3_native_capsule strike[VF3_NATIVE_CAPSULE_LIMIT], body[VF3_NATIVE_CAPSULE_LIMIT];
    vf3_native_collision_result result;
    const size_t targets = attacker->action == VF3_NATIVE_ACTION_THROW ? 1 : VF3_NATIVE_CAPSULE_LIMIT;
    if (sample_contact_capsules(contact, attacker, attacker->action, strike) != 0 ||
        sample_contact_capsules(contact, defender, VF3_NATIVE_IDLE, body) != 0 ||
        vf3_native_capsule_collide(strike, VF3_NATIVE_CAPSULE_LIMIT, body, targets, &result) != 0) {
        contact->failed = true;
        return 0;
    }
    return result.overlap_pairs != 0;
}

static int update_fight_camera(vf3_stage_camera *camera, const vf3_stage_heightmap *terrain,
    vf3_native_pose_workspace *workspace, const vf3_native_motion_player players[2],
    const vf3_native_fight *fight, bool reset)
{
    const vf3_native_fighter *fighters[] = {&fight->player, &fight->cpu};
    const uint8_t kinds[] = {fighters[0]->fighter_kind, fighters[1]->fighter_kind};
    vf3_camera_actor actors[2];
    for (unsigned i = 0; i < 2; ++i) {
        float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], height;
        const vf3_native_fighter *fighter = fighters[i];
        if (vf3_native_fight_motion_pose(workspace, fighter, &players[i], 1.0f,
                                         &height, matrices, &actors[i]) != 0)
            return -1;
        vf3_stage_fighter_position(terrain, fighter, actors[i].position);
        actors[i].attachment_1[0] *= (float)fighter->facing;
        actors[i].attachment_10[0] *= (float)fighter->facing;
        for (unsigned axis = 0; axis < 3; ++axis) {
            actors[i].attachment_1[axis] += actors[i].position[axis];
            actors[i].attachment_10[axis] += actors[i].position[axis];
        }
    }
    float anchors[2][3];
    vf3_native_camera_anchors(actors, 0, anchors);
    *camera = vf3_stage_camera_track(*camera, terrain, anchors, kinds, reset);
    return 0;
}

static bool write_physics_tick(FILE *trace, uint64_t tick, uint8_t stage, uint32_t input,
    const vf3_native_fight *fight, const vf3_stage_heightmap *terrain,
    vf3_native_pose_workspace *workspace,
    const vf3_native_motion_player motion[2])
{
    const vf3_native_fighter *fighters[] = { &fight->player, &fight->cpu };
    const vf3_native_contact_event contacts[] = { fight->player_contact, fight->cpu_contact };
    for (unsigned actor = 0; actor < 2; ++actor) {
        const vf3_native_fighter *fighter = fighters[actor];
        float position[3], effective[3], height, matrices[VF3_NATIVE_ATTACHMENT_COUNT][16];
        vf3_native_fighter origin = *fighter;
        origin.x -= fighter->stride_x;
        origin.depth -= fighter->stride_depth;
        vf3_stage_fighter_position(terrain, &origin, position);
        vf3_stage_fighter_position(terrain, fighter, effective);
        if (vf3_native_fight_motion_pose(workspace, fighter, &motion[actor], 1.0f,
                                          &height, matrices, NULL) != 0)
            return false;
        if (fprintf(trace, "%llu,%u,%u,%u,%u,%u,%.9g,%.9g,%.9g,%.9g,%u,%u,%d,%d,%d,%d,%d,%d,%d,%d,%d,%d,"
                           "%.9g,%.9g,%.9g\n",
                    (unsigned long long)tick, actor, (unsigned)stage, (unsigned)input,
                    (unsigned)fighter->fighter_kind, actor == 0 ? 0u : 20u,
                    position[0], position[1], position[2], height,
                    (unsigned)motion[actor].motion_id,
                    (unsigned)motion[actor].pose_frame, fighter->health, fighter->facing,
                    fighter->guarding, (int)fighter->action, fighter->action_frame,
                    (int)contacts[actor].attack, (int)contacts[actor].blocked,
                    (int)fight->phase, (int)fight->round_result,
                    fight->round_result == VF3_NATIVE_RESULT_RING_OUT,
                    effective[0], effective[1], effective[2]) < 0)
            return false;
    }
    return true;
}

static bool read_physics_input(FILE *file, uint32_t *mask)
{
    char line[64], *end;
    if (!fgets(line, sizeof line, file) || (!strchr(line, '\n') && !feof(file)))
        return false;
    errno = 0;
    const unsigned long value = strtoul(line, &end, 16);
    if (end == line || errno || value > 0x3ffu)
        return false;
    while (isspace((unsigned char)*end))
        ++end;
    if (*end)
        return false;
    *mask = (uint32_t)value;
    return true;
}

int main(int argc, char **argv)
{
    vf3_asset_pack pack;
    loaded_asset fight_assets[ASSET_COUNT] = {{0}};
    vf3_fighter_view fighter_views[3] = {{0}};
    vf3_fighter_view stage_environment = {0};
    vf3_fighter_view title_arena = {0}, title_environment = {0};
    loaded_asset title_records = {0};
    vf3_title_data opening = {0};
    title_cast cast = {0};
    vf3_stage_camera title_camera = {0};
    vf3_fighter_view body_views[2] = {{0}};
    vf3_fighter_raster fighter_raster = {0};
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SDL_Texture *stage_sky[2] = {NULL};
    SDL_Texture *title_sky[2] = {NULL};
    SDL_Texture *hud = NULL;
    SDL_Texture *hud_font = NULL;
    SDL_Texture *title_credits = NULL;
    vf3_port_sprites title_sprites = {0};
    vf3_port_audio audio = {0};
    vf3_native_fight fight;
    vf3_native_pose_workspace *pose_workspace = NULL;
    FILE *trace = NULL, *physics_trace = NULL, *physics_input = NULL;
    int result = 1;

    const char *assets = NULL, *capture = NULL, *trace_path = NULL;
    const char *physics_path = NULL, *physics_input_path = NULL;
    uint64_t frame_limit = 0, title_field = UINT64_MAX;
    uint8_t stage = 1;
    bool title = false;
    if (!parse_options(argc, argv, &assets, &capture, &trace_path, &physics_path, &physics_input_path,
                       &frame_limit, &title_field,
                       &stage, &title)) {
        fprintf(stderr, "Usage: vf3port [archive.vfa] [--stage ST01|ST02|ST04-ST09|ST0C-ST0F] "
                        "[--title] [--frames N [--capture image.png]] [--camera-trace output.csv]\n"
                        "       vf3port [archive.vfa] --frames N [--physics-trace output.csv] [--physics-input masks.txt]\n"
                        "       vf3port [archive.vfa] --title-field N --capture image.png\n");
        return 1;
    }
    const bool title_capture = title_field != UINT64_MAX;
    const bool title_pose_trace = title_capture && SDL_getenv("VF3_TITLE_POSE_TRACE") != NULL;
    if (title_capture)
        frame_limit = title_field;
    title = title || !frame_limit || title_capture;
    if (!assets) assets = asset_path();
    if (vf3_asset_pack_open(&pack, assets) != 0) {
        fprintf(stderr, "vf3port: cannot open asset pack %s\n"
                        "Build it with: cmake --build build --target vf3_asset_bundle\n", assets);
        return 1;
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        fprintf(stderr, "vf3port: SDL init failed: %s\n", SDL_GetError());
        goto done;
    }
    window = SDL_CreateWindow("VF3tb Native C Port", WIDTH, HEIGHT,
                              SDL_WINDOW_RESIZABLE);
    if (!window) {
        fprintf(stderr, "vf3port: window creation failed: %s\n", SDL_GetError());
        goto done_sdl;
    }
    renderer = SDL_CreateRenderer(window, NULL);
    if (!renderer) {
        fprintf(stderr, "vf3port: renderer creation failed: %s\n", SDL_GetError());
        goto done_sdl;
    }
    if (!frame_limit && !title_capture) {
        const int opening = play_opening_logo(renderer, &pack);
        if (opening) {
            if (opening < 0)
                fprintf(stderr, "vf3port: cannot present CP_LOGO.BIN: %s\n", SDL_GetError());
            else
                result = 0;
            goto done_sdl;
        }
    }
    vf3_port_audio_init(&audio, &pack);
    if (load_fight_assets(&pack, fight_assets, stage) != 0) goto done_sdl;
    vf3_stage_heightmap terrain;
    const loaded_asset *collision_asset = &fight_assets[ASSET_STAGE_CLI];
    if (!vf3_stage_heightmap_open(&terrain, stage, collision_asset->data, collision_asset->size)) {
        fprintf(stderr, "vf3port: invalid ST%02X.CLI height map\n", (unsigned)stage);
        goto done_sdl;
    }
    pose_workspace = vf3_native_pose_workspace_create();
    if (!pose_workspace) {
        fprintf(stderr, "vf3port: cannot allocate pose workspace\n");
        goto done_sdl;
    }
    const loaded_asset *motion_asset = &fight_assets[ASSET_FIGHT_MOTION];
    MtFile motions;
    vf3_native_motion_bank motion_banks[2];
    vf3_native_motion_player motion_players[2] = {{0}};
    if (motion_asset->size > UINT32_MAX ||
        mt_parse(motion_asset->data, (uint32_t)motion_asset->size, &motions) != 0 ||
        vf3_native_motion_bank_load(&motion_banks[0], &motions, 0) != 0 ||
        vf3_native_motion_bank_load(&motion_banks[1], &motions, 7) != 0) {
        fprintf(stderr, "vf3port: cannot load fighter motion clips from MTAKIWOL.BIN\n");
        goto done_sdl;
    }
    SDL_SetRenderTextureAddressMode(renderer, SDL_TEXTURE_ADDRESS_WRAP,
                                    SDL_TEXTURE_ADDRESS_WRAP);
    if (vf3_fighter_raster_init(renderer, WIDTH, HEIGHT, &fighter_raster) != 0) {
        fprintf(stderr, "vf3port: cannot initialize the scene rasterizer: %s\n", SDL_GetError());
        goto done_sdl;
    }
    hud = vf3_port_hud_load(renderer, fight_assets[ASSET_HUD].data, fight_assets[ASSET_HUD].size, false);
    hud_font = vf3_port_hud_load(renderer, fight_assets[ASSET_HUD_FONT].data,
                                 fight_assets[ASSET_HUD_FONT].size, true);
    if (!hud || !hud_font) {
        fprintf(stderr, "vf3port: cannot load the fight HUD atlas: %s\n", SDL_GetError());
        goto done_sdl;
    }
    if (title) {
        if (!vf3_port_sprites_load(&title_sprites, renderer, &pack, assets)) {
            fprintf(stderr, "vf3port: %s\n", SDL_GetError());
            goto done_sdl;
        }
        title_credits = vf3_port_title_credits_load(renderer, fight_assets[ASSET_HUD_FONT].data,
                                                  fight_assets[ASSET_HUD_FONT].size);
        if (!title_credits) {
            fprintf(stderr, "vf3port: cannot load the title credits atlas: %s\n", SDL_GetError());
            goto done_sdl;
        }
        const int loaded = load_asset(&pack, VF3_TITLE_ASSET_NAME, &title_records);
        if (loaded != -1 && (loaded != 0 ||
            !vf3_title_data_open(title_records.data, title_records.size, &opening) ||
            !sample_title_camera(&opening, 0, 1, &title_camera))) {
            fprintf(stderr, "vf3port: cannot read opening camera records\n");
            goto done_sdl;
        }
        if (opening.pair_count &&
            (!load_title_travel(assets, &opening, &cast) ||
             !load_title_head_parts(assets, &cast.head_parts) ||
             !load_title_cloth_track(assets, &cast.cloth_parts) ||
             !load_title_shadows(assets, &cast.shadows) ||
             !load_title_cast(renderer, &pack, &fighter_raster, &opening, &cast))) {
            fprintf(stderr, "vf3port: cannot load the opening cast: %s\n", SDL_GetError());
            goto done_sdl;
        }
        if (opening.pair_count && stage != 0x0c &&
            !load_title_stage(renderer, &pack, &fighter_raster,
                              &title_arena, &title_environment, &title_sky[0])) {
            fprintf(stderr, "vf3port: cannot load the opening arena ST0C: %s\n", SDL_GetError());
            goto done_sdl;
        }
    }
    if (fight_assets[ASSET_STAGE_SKY].data) {
        const loaded_asset *sky = &fight_assets[ASSET_STAGE_SKY];
        const unsigned pages = stage == 1 ? 2 : 1;
        const size_t page_bytes = 2048 + 1024 * 1024 / 4;
        if (sky->size != pages * page_bytes) {
            fprintf(stderr, "vf3port: invalid ST%02X sky package size\n", (unsigned)stage);
            goto done_sdl;
        }
        for (unsigned page = 0; page < pages; ++page) {
            stage_sky[page] = load_stage_sky(renderer, sky->data + page * page_bytes, page_bytes);
            if (!stage_sky[page]) {
                fprintf(stderr, "vf3port: cannot load ST%02X sky: %s\n",
                        (unsigned)stage, SDL_GetError());
                goto done_sdl;
            }
        }
    }
    /* ST0C scenery and arena geometry overlap across the two POL packages. */
    vf3_fighter_raster *stage_raster = stage == 0x0c ? &fighter_raster : NULL;
    if (vf3_fighter_view_init_raster(renderer, fight_assets[ASSET_STAGE_POL].data,
                              (uint32_t)fight_assets[ASSET_STAGE_POL].size,
                              fight_assets[ASSET_STAGE_TEX].data,
                              fight_assets[ASSET_STAGE_TEX].size,
                              stage_raster, &fighter_views[2]) != 0 ||
        (fight_assets[ASSET_STAGE_ENV_POL].data &&
         vf3_fighter_view_init_raster(renderer, fight_assets[ASSET_STAGE_ENV_POL].data,
                              (uint32_t)fight_assets[ASSET_STAGE_ENV_POL].size,
                              fight_assets[ASSET_STAGE_ENV_TEX].data,
                              fight_assets[ASSET_STAGE_ENV_TEX].size,
                              stage_raster, &stage_environment) != 0) ||
        vf3_fighter_view_init_raster(renderer, fight_assets[ASSET_MKAO_AKI_POL].data,
                              (uint32_t)fight_assets[ASSET_MKAO_AKI_POL].size,
                              fight_assets[ASSET_MKAO_AKI_TEX].data,
                              fight_assets[ASSET_MKAO_AKI_TEX].size,
                              &fighter_raster, &fighter_views[0]) != 0 ||
        vf3_fighter_view_init_raster(renderer, fight_assets[ASSET_MKAO_WO2_POL].data,
                              (uint32_t)fight_assets[ASSET_MKAO_WO2_POL].size,
                              fight_assets[ASSET_MKAO_WO2_TEX].data,
                              fight_assets[ASSET_MKAO_WO2_TEX].size,
                              &fighter_raster, &fighter_views[1]) != 0 ||
        vf3_native_akira_body_init(renderer, fight_assets[ASSET_ROB_AKI_POL].data,
                              (uint32_t)fight_assets[ASSET_ROB_AKI_POL].size,
                              fight_assets[ASSET_ROB_AKI_TEX].data,
                              fight_assets[ASSET_ROB_AKI_TEX].size,
                              &fighter_raster, &body_views[0]) != 0 ||
        vf3_native_wolf_body_init(renderer, fight_assets[ASSET_ROB_WO2_POL].data,
                              (uint32_t)fight_assets[ASSET_ROB_WO2_POL].size,
                              fight_assets[ASSET_ROB_WO2_TEX].data,
                              fight_assets[ASSET_ROB_WO2_TEX].size,
                              &fighter_raster, &body_views[1]) != 0) {
        fprintf(stderr, "vf3port: cannot build textured fighter scenes: %s\n",
                SDL_GetError());
        goto done_sdl;
    }
    /* Motion and terrain borrow bytes from their source assets. */
    release_assets(fight_assets, ASSET_FIGHT_MOTION);
    if (!SDL_SetRenderLogicalPresentation(renderer, WIDTH, HEIGHT,
                                          SDL_LOGICAL_PRESENTATION_LETTERBOX))
        fprintf(stderr, "vf3port: logical presentation unavailable: %s\n", SDL_GetError());
    open_gamepad();
    vf3_native_fight_init(&fight);
    fight.step_distance = vf3_native_motion_step_distance;
    fight.step_distance_context = motion_banks;
    fight.ground_height = fight_ground_height;
    fight.ground_height_context = &terrain;
    if (title) {
        fight.phase = VF3_NATIVE_TITLE;
        fight.round_started = 0;
        if (opening.pair_count)
            SDL_SetWindowTitle(window, "VF3tb Native C Port | Opening Preview");
    }
    /* The CPU still uses the preview ranges to decide when to attack or guard. */
    fight.preview_units_per_ring_unit = 3.6f;
    vf3_stage_camera camera = {0};
    if (!opening.pair_count) {
        if (vf3_native_motion_player_step(&motion_players[0], &motion_banks[0], &fight.player) != 0 ||
            vf3_native_motion_player_step(&motion_players[1], &motion_banks[1], &fight.cpu) != 0 ||
            update_fight_camera(&camera, &terrain, pose_workspace, motion_players, &fight, true) != 0) {
            fprintf(stderr, "vf3port: cannot initialize fighter animation and camera anchors\n");
            goto done_sdl;
        }
    }
    vf3_port_audio_tick(&audio, &fight);
    vf3_stage_camera previous_camera = camera;
    if (physics_input_path && !(physics_input = fopen(physics_input_path, "r"))) {
        fprintf(stderr, "vf3port: cannot open physics input %s\n", physics_input_path);
        goto done_sdl;
    }
    if (physics_path) {
        physics_trace = fopen(physics_path, "w");
        if (!physics_trace || fputs("tick,actor,stage,input,pose_kind,identity,x,y,z,pose_y,motion,pose_frame,"
                                    "health,facing,guarding,action,action_frame,contact,blocked,phase,result,ring_out,"
                                    "effective_x,effective_y,effective_z\n",
                                    physics_trace) == EOF ||
            !write_physics_tick(physics_trace, 0, stage, 0, &fight, &terrain, pose_workspace,
                                motion_players)) {
            fprintf(stderr, "vf3port: cannot initialize physics trace %s\n", physics_path);
            goto done_sdl;
        }
    }
    if (trace_path) {
        trace = fopen(trace_path, "w");
        if (!trace || fputs("tick,present_ms,eye_x,eye_y,eye_z,yaw,pitch,lens\n", trace) == EOF) {
            fprintf(stderr, "vf3port: cannot write camera trace %s\n", trace_path);
            goto done_sdl;
        }
    }
    const uint64_t clock_frequency = SDL_GetPerformanceFrequency();
    if (!clock_frequency) {
        fprintf(stderr, "vf3port: SDL performance clock is unavailable\n");
        goto done_sdl;
    }
    uint64_t previous_counter = SDL_GetPerformanceCounter();
    const uint64_t first_counter = previous_counter;
    uint64_t tick_accumulator = 0;
    uint64_t fight_ticks = title_capture ? title_field : 0;
    vf3_native_fighter previous_player = fight.player;
    vf3_native_fighter previous_cpu = fight.cpu;
    uint32_t pending_edges = 0;
    const uint32_t edge_mask = VF3_NATIVE_PUNCH | VF3_NATIVE_KICK |
                               VF3_NATIVE_THROW | VF3_NATIVE_START |
                               VF3_NATIVE_REMATCH;
    int running = 1;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT ||
                (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_ESCAPE))
                running = 0;
            else if ((event.type == SDL_EVENT_KEY_DOWN || event.type == SDL_EVENT_KEY_UP) &&
                     event.key.scancode < SDL_SCANCODE_COUNT)
                g_keys[event.key.scancode] = event.type == SDL_EVENT_KEY_DOWN;
            else if (event.type == SDL_EVENT_GAMEPAD_ADDED) open_gamepad();
            else if (event.type == SDL_EVENT_GAMEPAD_REMOVED && g_gamepad &&
                     event.gdevice.which == g_gamepad_id) {
                SDL_CloseGamepad(g_gamepad);
                g_gamepad = NULL;
            }
        }
        if (!running) break;
        const uint32_t input = read_input();
        pending_edges |= input & edge_mask;
        const uint64_t now = SDL_GetPerformanceCounter();
        uint64_t elapsed = now - previous_counter;
        previous_counter = now;
        /* A debugger pause or window switch should not force the fight to
         * simulate minutes of unseen frames when the window resumes. */
        const uint64_t max_elapsed = clock_frequency / MAX_FRAME_LAG_DIVISOR;
        if (elapsed > max_elapsed)
            elapsed = max_elapsed;
        tick_accumulator += elapsed * FPS;
        while (!title_capture && tick_accumulator >= clock_frequency &&
               (!frame_limit || fight_ticks < frame_limit)) {
            uint32_t tick_input = input | pending_edges;
            if (physics_input) {
                if (!read_physics_input(physics_input, &tick_input)) {
                    fprintf(stderr, "vf3port: invalid physics input at tick %llu\n",
                            (unsigned long long)fight_ticks + 1);
                    goto done_sdl;
                }
            }
            pending_edges = 0;
            previous_player = fight.player;
            previous_cpu = fight.cpu;
            previous_camera = camera;
            const bool was_title = fight.phase == VF3_NATIVE_TITLE;
            fight_contact_pose contact = {&terrain, pose_workspace, motion_banks,
                                          motion_players, &fight.player, false};
            vf3_native_fight_step_with_contact(&fight, tick_input, fight_pose_contact, &contact);
            if (contact.failed) {
                fprintf(stderr, "vf3port: cannot build contact geometry for the active pose\n");
                goto done_sdl;
            }
            if (was_title && fight.phase != VF3_NATIVE_TITLE)
                SDL_SetWindowTitle(window, "VF3tb Native C Port");
            if (fight.round_started) {
                previous_player = fight.player;
                previous_cpu = fight.cpu;
                SDL_zeroa(motion_players);
            }
            if (fight.phase != VF3_NATIVE_TITLE || !opening.pair_count) {
                if (vf3_native_motion_player_step(&motion_players[0], &motion_banks[0], &fight.player) != 0 ||
                    vf3_native_motion_player_step(&motion_players[1], &motion_banks[1], &fight.cpu) != 0 ||
                    update_fight_camera(&camera, &terrain, pose_workspace, motion_players,
                                         &fight, fight.round_started != 0) != 0) {
                    fprintf(stderr, "vf3port: cannot advance fighter animation and camera anchors\n");
                    goto done_sdl;
                }
            }
            if (fight.round_started)
                previous_camera = camera;
            ++fight_ticks;
            if (physics_trace && !write_physics_tick(physics_trace, fight_ticks, stage, tick_input,
                    &fight, &terrain, pose_workspace, motion_players)) {
                fprintf(stderr, "vf3port: cannot write physics trace %s\n", physics_path);
                goto done_sdl;
            }
            vf3_port_audio_tick(&audio, &fight);
            tick_accumulator -= clock_frequency;
            /* Preserve each strip update even when rendering falls behind. */
            if (fight.phase == VF3_NATIVE_TITLE && fight_ticks % 3u == 0 &&
                vf3_port_sprites_has_frame(&title_sprites, fight_ticks / 3u)) {
                tick_accumulator %= clock_frequency;
                break;
            }
        }
        vf3_port_audio_pump(&audio);
        vf3_native_fighter render_player = fight.player;
        vf3_native_fighter render_cpu = fight.cpu;
        const bool final_frame = title_capture || (frame_limit && fight_ticks == frame_limit);
        const float render_alpha = final_frame ? 1.0f :
                                   (float)tick_accumulator / (float)clock_frequency;
        render_player.x = previous_player.x +
                          (fight.player.x - previous_player.x) * render_alpha;
        render_player.depth = previous_player.depth +
                              (fight.player.depth - previous_player.depth) * render_alpha;
        render_cpu.x = previous_cpu.x +
                       (fight.cpu.x - previous_cpu.x) * render_alpha;
        render_cpu.depth = previous_cpu.depth +
                           (fight.cpu.depth - previous_cpu.depth) * render_alpha;
        vf3_fighter_view *player_view = fighter_view_for_kind(fighter_views,
                                                               &render_player);
        vf3_fighter_view *cpu_view = fighter_view_for_kind(fighter_views,
                                                            &render_cpu);
        color(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        const bool opening_view = fight.phase == VF3_NATIVE_TITLE && opening.pair_count;
        size_t opening_pair = 0;
        uint16_t opening_time = 0;
        if (opening_view) {
            if (!title_pair_time(&opening, &cast.travel, fight_ticks, &opening_pair, &opening_time)) {
                fprintf(stderr, "vf3port: cannot advance the opening tracks\n");
                goto done_sdl;
            }
            sample_title_camera(&opening, opening_pair, opening_time, &title_camera);
        }
        const vf3_stage_camera render_camera = opening_view ? title_camera :
            vf3_stage_camera_blend(previous_camera, camera, render_alpha);
        const bool separate_stage = opening_view && title_sky[0];
        vf3_fighter_view *arena = separate_stage ? &title_arena : &fighter_views[2];
        vf3_fighter_view *environment = separate_stage ? &title_environment : &stage_environment;
        const bool draw_fighters = fight.phase != VF3_NATIVE_TITLE && player_view && cpu_view;
        if (arena->raster || draw_fighters)
            vf3_fighter_raster_clear(&fighter_raster);
        SDL_Texture **sky = separate_stage ? title_sky : stage_sky;
        fighter_raster.fog = opening_view;
        /* The retail sky sprites sit at 1/w 0.003322 (TA 277). */
        if (sky[0])
            draw_stage_sky(renderer, sky, &render_camera.filter, separate_stage ? 0x0c : stage,
                           opening_view ? vf3_fighter_fog(0.003322259f) : 0.0f);
        vf3_stage_view_draw(renderer, environment, render_camera);
        vf3_stage_view_draw(renderer, arena, render_camera);
        if (opening_view && !draw_title_shadows(&fighter_raster, &cast.shadows,
                                                TITLE_FIRST_TA + fight_ticks / 3u)) {
            fprintf(stderr, "vf3port: cannot draw opening shadows: %s\n", SDL_GetError());
            goto done_sdl;
        }
        if (opening_view) {
            /* TA 149 uses camera time 1 and starts actor time 0. */
            vf3_title_pair_offsets offsets;
            if (!vf3_title_data_pair_offsets(&opening, opening_pair, &offsets) || offsets.duration < 2)
                goto done_sdl;
            const uint16_t pose_time = vf3_title_travel_has_pair_poses(&cast.travel, opening_pair) ?
                                       opening_time : SDL_min(opening_time, offsets.duration - 1u);
            const uint16_t actor_time = pose_time ? pose_time - 1u : 0u;
            if (!sample_title_cast(&opening, &cast, pose_workspace, opening_pair, actor_time)) {
                fprintf(stderr, "vf3port: cannot advance opening pair %zu: %s\n",
                        opening_pair + 1, SDL_GetError());
                goto done_sdl;
            }
            for (unsigned actor = 0; actor < 2; ++actor) {
                if (!draw_title_actor(renderer, &fighter_raster, &cast, pose_workspace,
                                      &render_camera, opening_time, TITLE_FIRST_TA + fight_ticks / 3u,
                                      actor, title_pose_trace)) {
                    fprintf(stderr, "vf3port: cannot draw opening pair %zu actor %u: %s\n",
                            opening_pair + 1, actor, SDL_GetError());
                    goto done_sdl;
                }
            }
        }
        if (draw_fighters) {
            const float fall = fight.phase == VF3_NATIVE_FIGHT ? 0.0f :
                (fight.phase == VF3_NATIVE_MATCH_END ? 30.0f : fight.phase_frames + render_alpha);
            float player_matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                                  [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS];
            float cpu_matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                              [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS];
            vf3_fighter_view *player_body =
                render_player.fighter_kind == 0 ? &body_views[0] : &body_views[1];
            vf3_fighter_view *cpu_body =
                render_cpu.fighter_kind == 0 ? &body_views[0] : &body_views[1];
            float player_height, cpu_height;
            if (vf3_native_fight_motion_pose(pose_workspace, &render_player, &motion_players[0],
                    render_alpha, &player_height, player_matrices, NULL) != 0 ||
                vf3_native_fight_motion_pose(pose_workspace, &render_cpu, &motion_players[1],
                    render_alpha, &cpu_height, cpu_matrices, NULL) != 0) {
                fprintf(stderr, "vf3port: cannot build fighter attachment matrices\n");
                goto done_sdl;
            }
            const vf3_stage_projection player = project_fighter(renderer, &terrain, render_camera,
                &render_player, fall, player_height, player_matrices[0]);
            const vf3_stage_projection cpu = project_fighter(renderer, &terrain, render_camera,
                &render_cpu, fall, cpu_height, cpu_matrices[0]);
            fighter_raster.camera = &render_camera;
            fighter_raster.actor_scale = 1.0f;
            fighter_raster.actor_depth = player.depth;
            const int player_draw = vf3_native_akira_draw(renderer, &fighter_views[0],
                player_body, &render_player, player_matrices, NULL,
                player.x, player.y, player.scale);
            fighter_raster.actor_depth = cpu.depth;
            const int cpu_draw = vf3_native_wolf_draw(renderer, &fighter_views[1],
                cpu_body, &render_cpu, cpu_matrices, NULL,
                cpu.x, cpu.y, cpu.scale);
            if (player_draw != 0 || cpu_draw != 0) {
                fprintf(stderr, "vf3port: cannot assemble fighter meshes (%d, %d)\n",
                        player_draw, cpu_draw);
                goto done_sdl;
            }
        }
        dump_raster(&fighter_raster);
        if ((arena->raster || draw_fighters) && !vf3_fighter_raster_present(renderer, &fighter_raster)) {
            fprintf(stderr, "vf3port: cannot draw the scene: %s\n", SDL_GetError());
            goto done_sdl;
        }
        if (fight.phase == VF3_NATIVE_TITLE) {
            /* Match the 640x480 aperture used by the title sprites and camera. */
            const float margin = (WIDTH - HEIGHT * (640.0f / 480.0f)) * 0.5f;
            color(renderer, 0, 0, 0, 255);
            fill(renderer, 0, 0, margin, HEIGHT);
            fill(renderer, WIDTH - margin, 0, margin, HEIGHT);
            if (!vf3_port_sprites_draw(&title_sprites, renderer, fight_ticks / 3u, WIDTH, HEIGHT)) {
                fprintf(stderr, "vf3port: cannot draw opening portrait sprites: %s\n", SDL_GetError());
                goto done_sdl;
            }
            if (!vf3_port_title_overlay(renderer, hud, hud_font, title_credits, fight_ticks, WIDTH, HEIGHT)) {
                fprintf(stderr, "vf3port: cannot draw title sprites: %s\n", SDL_GetError());
                goto done_sdl;
            }
        } else {
            draw_ui(renderer, hud, hud_font, &fight);
        }
        if (final_frame) {
            if (capture) {
                SDL_Surface *surface = SDL_RenderReadPixels(renderer, NULL);
                const bool saved = surface && vf3_save_preview_png(surface, capture);
                SDL_DestroySurface(surface);
                if (!saved) {
                    fprintf(stderr, "vf3port: cannot capture %s: %s\n", capture, SDL_GetError());
                    goto done_sdl;
                }
            }
            running = 0;
        }
        if (!SDL_RenderPresent(renderer)) {
            fprintf(stderr, "vf3port: cannot present frame: %s\n", SDL_GetError());
            goto done_sdl;
        }
        if (trace) {
            const vf3_camera_filter *filter = &render_camera.filter;
            const double present_ms =
                1000.0 * (SDL_GetPerformanceCounter() - first_counter) / clock_frequency;
            if (fprintf(trace, "%llu,%.6f,%.9g,%.9g,%.9g,%d,%d,%u\n",
                (unsigned long long)fight_ticks, present_ms, filter->eye[0], filter->eye[1],
                filter->eye[2], filter->yaw, filter->pitch, (unsigned)filter->lens) < 0) {
                fprintf(stderr, "vf3port: cannot write camera trace %s\n", trace_path);
                goto done_sdl;
            }
        }
        if (running)
            wait_for_next_tick(now, tick_accumulator, clock_frequency);
    }
    result = 0;
done_sdl:
    if (physics_input)
        fclose(physics_input);
    if (physics_trace && fclose(physics_trace) == EOF) {
        fprintf(stderr, "vf3port: cannot finish physics trace %s\n", physics_path);
        result = 1;
    }
    if (trace && fclose(trace) == EOF) {
        fprintf(stderr, "vf3port: cannot finish camera trace %s\n", trace_path);
        result = 1;
    }
    vf3_port_audio_close(&audio);
    if (g_gamepad) SDL_CloseGamepad(g_gamepad);
    for (unsigned page = 0; page < SDL_arraysize(stage_sky); ++page)
        SDL_DestroyTexture(stage_sky[page]);
    SDL_DestroyTexture(title_sky[0]);
    free_title_cast(&cast);
    vf3_fighter_view_free(&title_environment);
    vf3_fighter_view_free(&title_arena);
    if (hud) SDL_DestroyTexture(hud);
    if (hud_font) SDL_DestroyTexture(hud_font);
    if (title_credits) SDL_DestroyTexture(title_credits);
    vf3_port_sprites_free(&title_sprites);
    vf3_fighter_view_free(&stage_environment);
    vf3_fighter_view_free(&fighter_views[2]);
    vf3_fighter_view_free(&fighter_views[1]);
    vf3_fighter_view_free(&fighter_views[0]);
    vf3_fighter_view_free(&body_views[1]);
    vf3_fighter_view_free(&body_views[0]);
    vf3_fighter_raster_free(&fighter_raster);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
done:
    vf3_native_pose_workspace_destroy(pose_workspace);
    release_assets(&title_records, 1);
    release_assets(fight_assets, sizeof fight_assets / sizeof fight_assets[0]);
    vf3_asset_pack_close(&pack);
    return result;
}
