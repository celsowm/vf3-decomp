/* Standalone native fight shell.  It loads extracted data from VFA and owns
 * input, presentation, and the frame clock directly through SDL3. */
#include <SDL3/SDL.h>

#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "asset_pack.h"
#include "akira_parts.h"
#include "fighter_view.h"
#include "fight.h"
#include "wolf_parts.h"
#include "motion_pose.h"
#include "pol.h"
#include "pose_data.h"
#include "pvr_texture.h"
#include "native_port_audio.h"
#include "native_port_hud.h"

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
    if (fight->phase != VF3_NATIVE_TITLE)
        vf3_port_hud_status(r, hud, hud_font, fight,
                           (fight->timer_frames + FPS - 1u) / FPS, WIDTH, HEIGHT);
    if (fight->phase == VF3_NATIVE_FIGHT || fight->phase == VF3_NATIVE_ROUND_END) {
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_BLEND);
        color(r, 12, 24, 34, 215);
        fill(r, 0, 502, WIDTH, 38);
        SDL_SetRenderDrawBlendMode(r, SDL_BLENDMODE_NONE);
    }
    if (fight->phase == VF3_NATIVE_TITLE) {
        color(r, 245, 217, 148, 255);
        text(r, 275, 180, 5, "VIRTUA FIGHTER 3TB");
        color(r, 241, 238, 222, 255);
        text(r, 408, 230, 2, "AKIRA VS WOLF");
        text(r, 230, 455, 2, "ARROWS MOVE   Z PUNCH   X KICK   C GUARD");
        text(r, 300, 475, 2, "THROW: Z+C OR A+X OR V OR RB");
        text(r, 330, 495, 2, "LOW: Z+X+C OR A+B+X");
        text(r, 399, 515, 2, "ENTER TO START");
    } else if (fight->phase == VF3_NATIVE_ROUND_END) {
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
        size_t size = 0;
        if (vf3_asset_pack_read(pack, required[i], NULL, 0, &size) != -2 || !size) {
            fprintf(stderr, "vf3port: asset pack is missing %s\n", required[i]);
            release_assets(loaded, i);
            return -1;
        }
        loaded[i].data = (uint8_t *)malloc(size);
        loaded[i].size = size;
        if (!loaded[i].data || vf3_asset_pack_read(pack, required[i], loaded[i].data,
                                                    loaded[i].size, NULL) != 0) {
            fprintf(stderr, "vf3port: cannot read %s from asset pack\n", required[i]);
            release_assets(loaded, i + 1);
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
        size_t tagged = 0, candidates = 0;
        for (uint32_t row = 0; row < slot_count; ++row) {
            tagged += slots[row].tagged != 0;
            candidates += slots[row].in_file != 0;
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
        fprintf(stderr,
                "vf3port: %s header valid; %u model slots, %u texture descriptors, %zu tagged slots, %zu in-file candidates\n",
                name, slot_count, texture_count, tagged, candidates);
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
                         uint64_t *frames, uint8_t *stage)
{
    for (int i = 1; i < argc; ++i) {
        if (!strcmp(argv[i], "--frames") && i + 1 < argc) {
            const char *value = argv[++i];
            char *end;
            errno = 0;
            *frames = strtoull(value, &end, 10);
            if (*value < '0' || *value > '9' || *end || errno || !*frames)
                return 0;
        } else if (!strcmp(argv[i], "--capture") && i + 1 < argc) {
            *capture = argv[++i];
        } else if (!strcmp(argv[i], "--camera-trace") && i + 1 < argc) {
            *camera_trace = argv[++i];
        } else if (!strcmp(argv[i], "--stage") && i + 1 < argc) {
            if (!parse_stage(argv[++i], stage))
                return 0;
        } else if (!*assets && strncmp(argv[i], "--", 2) != 0) {
            *assets = argv[i];
        } else {
            return 0;
        }
    }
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

static void draw_sky_sprite(SDL_Renderer *renderer, SDL_Texture *texture,
                            vf3_stage_sky_sprite sprite)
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
}

static void draw_stage_sky(SDL_Renderer *renderer, SDL_Texture *const textures[2],
                           const vf3_camera_filter *camera, uint8_t stage)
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
            draw_sky_sprite(renderer, texture, extra);
        }
        draw_sky_sprite(renderer, texture, sprites[i]);
    }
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

int main(int argc, char **argv)
{
    vf3_asset_pack pack;
    loaded_asset fight_assets[ASSET_COUNT] = {{0}};
    vf3_fighter_view fighter_views[3] = {{0}};
    vf3_fighter_view stage_environment = {0};
    vf3_fighter_view body_views[2] = {{0}};
    vf3_fighter_raster fighter_raster = {0};
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SDL_Texture *stage_sky[2] = {NULL};
    SDL_Texture *hud = NULL;
    SDL_Texture *hud_font = NULL;
    vf3_port_audio audio = {0};
    vf3_native_fight fight;
    vf3_native_pose_workspace *pose_workspace = NULL;
    FILE *trace = NULL;
    int result = 1;

    const char *assets = NULL, *capture = NULL, *trace_path = NULL;
    uint64_t frame_limit = 0;
    uint8_t stage = 1;
    if (!parse_options(argc, argv, &assets, &capture, &trace_path, &frame_limit, &stage)) {
        fprintf(stderr, "Usage: vf3port [archive.vfa] [--stage ST01|ST02|ST04-ST09|ST0C-ST0F] "
                        "[--frames N [--capture image.png]] [--camera-trace output.csv]\n");
        return 1;
    }
    if (!assets) assets = asset_path();
    if (vf3_asset_pack_open(&pack, assets) != 0) {
        fprintf(stderr, "vf3port: cannot open asset pack %s\n"
                        "Build it with: cmake --build build --target vf3_asset_bundle\n", assets);
        return 1;
    }
    if (load_fight_assets(&pack, fight_assets, stage) != 0) goto done;
    vf3_stage_heightmap terrain;
    const loaded_asset *collision_asset = &fight_assets[ASSET_STAGE_CLI];
    if (!vf3_stage_heightmap_open(&terrain, stage, collision_asset->data, collision_asset->size)) {
        fprintf(stderr, "vf3port: invalid ST%02X.CLI height map\n", (unsigned)stage);
        goto done;
    }
    pose_workspace = vf3_native_pose_workspace_create();
    if (!pose_workspace) {
        fprintf(stderr, "vf3port: cannot allocate pose workspace\n");
        goto done;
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
        goto done;
    }
    if (!SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMEPAD)) {
        fprintf(stderr, "vf3port: SDL init failed: %s\n", SDL_GetError());
        goto done;
    }
    vf3_port_audio_init(&audio, &pack);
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
    SDL_SetRenderTextureAddressMode(renderer, SDL_TEXTURE_ADDRESS_WRAP,
                                    SDL_TEXTURE_ADDRESS_WRAP);
    hud = vf3_port_hud_load(renderer, fight_assets[ASSET_HUD].data, fight_assets[ASSET_HUD].size, false);
    hud_font = vf3_port_hud_load(renderer, fight_assets[ASSET_HUD_FONT].data,
                                 fight_assets[ASSET_HUD_FONT].size, true);
    if (!hud || !hud_font) {
        fprintf(stderr, "vf3port: cannot load the fight HUD atlas: %s\n", SDL_GetError());
        goto done_sdl;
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
    if (vf3_fighter_raster_init(renderer, WIDTH, HEIGHT, &fighter_raster) != 0 ||
        vf3_fighter_view_init(renderer, fight_assets[ASSET_STAGE_POL].data,
                              (uint32_t)fight_assets[ASSET_STAGE_POL].size,
                              fight_assets[ASSET_STAGE_TEX].data,
                              fight_assets[ASSET_STAGE_TEX].size,
                              &fighter_views[2]) != 0 ||
        (fight_assets[ASSET_STAGE_ENV_POL].data &&
         vf3_fighter_view_init(renderer, fight_assets[ASSET_STAGE_ENV_POL].data,
                              (uint32_t)fight_assets[ASSET_STAGE_ENV_POL].size,
                              fight_assets[ASSET_STAGE_ENV_TEX].data,
                              fight_assets[ASSET_STAGE_ENV_TEX].size,
                              &stage_environment) != 0) ||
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
    /* The preview capsules were tuned with the old 3.6x drawing multiplier.
     * Convert their distance units while the retail contact path is offline. */
    fight.preview_units_per_ring_unit = 3.6f;
    if (vf3_native_motion_player_step(&motion_players[0], &motion_banks[0], &fight.player) != 0 ||
        vf3_native_motion_player_step(&motion_players[1], &motion_banks[1], &fight.cpu) != 0) {
        fprintf(stderr, "vf3port: cannot initialize fighter animation\n");
        goto done_sdl;
    }
    vf3_port_audio_tick(&audio, &fight);
    vf3_stage_camera camera = {0};
    if (update_fight_camera(&camera, &terrain, pose_workspace, motion_players, &fight, true) != 0) {
        fprintf(stderr, "vf3port: cannot initialize fight camera anchors\n");
        goto done_sdl;
    }
    vf3_stage_camera previous_camera = camera;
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
    uint64_t fight_ticks = 0;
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
            if (event.type == SDL_EVENT_QUIT) running = 0;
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
        while (tick_accumulator >= clock_frequency && (!frame_limit || fight_ticks < frame_limit)) {
            const uint32_t tick_input = input | pending_edges;
            pending_edges = 0;
            previous_player = fight.player;
            previous_cpu = fight.cpu;
            previous_camera = camera;
            vf3_native_fight_step(&fight, tick_input);
            if (fight.round_started) {
                previous_player = fight.player;
                previous_cpu = fight.cpu;
                SDL_zeroa(motion_players);
            }
            if (vf3_native_motion_player_step(&motion_players[0], &motion_banks[0], &fight.player) != 0 ||
                vf3_native_motion_player_step(&motion_players[1], &motion_banks[1], &fight.cpu) != 0) {
                fprintf(stderr, "vf3port: cannot advance fighter animation\n");
                goto done_sdl;
            }
            if (update_fight_camera(&camera, &terrain, pose_workspace, motion_players,
                                     &fight, fight.round_started != 0) != 0) {
                fprintf(stderr, "vf3port: cannot advance fight camera anchors\n");
                goto done_sdl;
            }
            if (fight.round_started)
                previous_camera = camera;
            ++fight_ticks;
            vf3_port_audio_tick(&audio, &fight);
            tick_accumulator -= clock_frequency;
        }
        vf3_port_audio_pump(&audio);
        vf3_native_fighter render_player = fight.player;
        vf3_native_fighter render_cpu = fight.cpu;
        const bool final_frame = frame_limit && fight_ticks == frame_limit;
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
        const vf3_stage_camera render_camera =
            vf3_stage_camera_blend(previous_camera, camera, render_alpha);
        if (stage_sky[0])
            draw_stage_sky(renderer, stage_sky, &render_camera.filter, stage);
        vf3_stage_view_draw(renderer, &stage_environment, render_camera);
        vf3_stage_view_draw(renderer, &fighter_views[2], render_camera);
        if (fight.phase != VF3_NATIVE_TITLE && player_view && cpu_view) {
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
            vf3_fighter_raster_clear(&fighter_raster);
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
            if (!vf3_fighter_raster_present(renderer, &fighter_raster)) {
                fprintf(stderr, "vf3port: cannot draw fighters: %s\n", SDL_GetError());
                goto done_sdl;
            }
        }
        draw_ui(renderer, hud, hud_font, &fight);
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
    if (trace && fclose(trace) == EOF) {
        fprintf(stderr, "vf3port: cannot finish camera trace %s\n", trace_path);
        result = 1;
    }
    vf3_port_audio_close(&audio);
    if (g_gamepad) SDL_CloseGamepad(g_gamepad);
    for (unsigned page = 0; page < SDL_arraysize(stage_sky); ++page)
        SDL_DestroyTexture(stage_sky[page]);
    if (hud) SDL_DestroyTexture(hud);
    if (hud_font) SDL_DestroyTexture(hud_font);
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
    release_assets(fight_assets, sizeof fight_assets / sizeof fight_assets[0]);
    vf3_asset_pack_close(&pack);
    return result;
}
