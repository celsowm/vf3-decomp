#include "native_port_select.h"
#include "fight.h"
#include "pvr_texture.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

enum { COLUMNS = 6, SIDE = 512, PAGE_SIZE = SIDE * SIDE * 2 };

/* Row-major order from the Normal Mode character grid: the top row is Akira,
 * Pai, Lau, Wolf, Jeffry, Kage; the bottom one Sarah, Jacky, Shun, Lion, Aoi,
 * Taka-Arashi.  The recorded capture routes walk the bottom row from right to
 * left (tools/vf3_select_roster_polls.txt); do not copy their order here. */
static const struct {
    uint8_t kind;
    uint16_t name_x, name_y, name_width;
} roster[VF3_PORT_ROSTER_SIZE] = {
    { 0,   0, 112,  80},
    { 6, 160, 136,  48},
    { 4, 392, 112,  48},
    { 7, 320, 112,  72},
    { 5, 416, 136,  96},
    { 3,  80, 112,  64},
    { 2, 208, 136,  80},
    { 1,   0, 136,  80},
    { 8, 288, 136,  64},
    {10, 352, 136,  64},
    {11, 440, 112,  48},
    {12, 144, 112, 176}
};

static SDL_Texture *texture_page(SDL_Renderer *renderer, const loaded_asset *asset, uint32_t offset)
{
    const PolTextureDesc desc = { .width = SIDE, .height = SIDE, .raw_flags = 0x100,
                                  .data_offset = offset };
    uint32_t *pixels = malloc(SIDE * SIDE * sizeof *pixels);
    SDL_Texture *texture = NULL;
    if (pixels && vf3_pvr_texture_decode(asset->data, asset->size, &desc, pixels, SIDE * SIDE) == 0) {
        texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                    SDL_TEXTUREACCESS_STATIC, SIDE, SIDE);
        if (texture && (!SDL_UpdateTexture(texture, NULL, pixels, SIDE * (int)sizeof *pixels) ||
                        !SDL_SetTextureBlendMode(texture, SDL_BLENDMODE_BLEND))) {
            SDL_DestroyTexture(texture);
            texture = NULL;
        }
    }
    free(pixels);
    return texture;
}

bool vf3_port_select_load(vf3_port_select *select, SDL_Renderer *renderer,
                          const vf3_asset_pack *pack)
{
    static const char *const files[] = {"CP_SELVF.BIN", "CP_SELTB.BIN"};
    for (unsigned i = 0; i < SDL_arraysize(files); ++i) {
        loaded_asset atlas = {0};
        if (vf3_port_asset_load(pack, files[i], &atlas) != 0)
            return SDL_SetError("cannot read %s", files[i]);
        for (unsigned page = 0; page < 2; ++page)
            select->pages[i][page] = texture_page(renderer, &atlas, page * PAGE_SIZE);
        vf3_port_assets_release(&atlas, 1);
        if (!select->pages[i][0] || !select->pages[i][1]) return false;
    }
    return true;
}

void vf3_port_select_free(vf3_port_select *select)
{
    for (unsigned i = 0; i < SDL_arraysize(select->pages); ++i)
        for (unsigned page = 0; page < 2; ++page)
            if (select->pages[i][page]) SDL_DestroyTexture(select->pages[i][page]);
    for (unsigned i = 0; i < SDL_arraysize(select->heads); ++i)
        vf3_fighter_view_free(&select->heads[i]);
    for (unsigned i = 0; i < SDL_arraysize(select->scenes); ++i)
        vf3_fighter_view_free(&select->scenes[i]);
}

void vf3_port_select_open(vf3_port_select *select, unsigned players, vf3_team_choice *teams)
{
    for (unsigned i = 0; i < 2; ++i)
        select->sides[i] = (vf3_port_select_side){
            .cursor = i ? COLUMNS - 1u : 0, .first_head = true, .team = teams ? &teams[i] : NULL
        };
    select->players = players;
    select->elapsed = 0;
    select->active = true;
    select->rejected = false;
}

static void move_cursor(vf3_port_select_side *side, uint32_t pressed)
{
    const int horizontal = !!(pressed & VF3_NATIVE_MOVE_RIGHT) - !!(pressed & VF3_NATIVE_MOVE_LEFT);
    const int vertical = !!(pressed & VF3_NATIVE_MOVE_FWD) - !!(pressed & VF3_NATIVE_MOVE_BACK);
    const unsigned row = side->cursor / COLUMNS ^ (vertical != 0);
    const int column = (int)(side->cursor % COLUMNS);
    const unsigned cursor = row * COLUMNS + (unsigned)((column + COLUMNS + horizontal) % COLUMNS);
    if (cursor == side->cursor) return;
    side->head_age = 0;
    side->first_head = false;
    side->cursor = cursor;
}

bool vf3_port_select_step(vf3_port_select *select, const uint32_t pressed[2],
                          uint32_t available_kinds, uint8_t kinds[2])
{
    bool all = true;
    if (select->elapsed < 100 + 19 * 64)
        ++select->elapsed;
    for (unsigned i = 0; i < select->players; ++i) {
        vf3_port_select_side *side = &select->sides[i];
        vf3_team_choice *team = side->team;
        const bool full = team && team->count == team->size;
        ++side->head_age;
        if ((pressed[i] & VF3_NATIVE_KICK) && !full) {
            if (side->done) {
                side->done = false;
            } else {
                select->active = false;
                return false;
            }
        } else if (full) {
            side->done = side->done || vf3_team_order(team, (pressed[i] & VF3_NATIVE_PUNCH) != 0);
        } else if (!side->done) {
            if (pressed[i] & (VF3_NATIVE_MOVE_LEFT | VF3_NATIVE_MOVE_RIGHT |
                              VF3_NATIVE_MOVE_FWD | VF3_NATIVE_MOVE_BACK)) {
                move_cursor(side, pressed[i]);
                select->rejected = false;
            }
            if (pressed[i] & (VF3_NATIVE_START | VF3_NATIVE_PUNCH)) {
                const uint8_t kind = roster[side->cursor].kind;
                if (!(available_kinds & (UINT32_C(1) << kind))) {
                    select->rejected = true;
                } else if (team) {
                    vf3_team_pick(team, kind, (pressed[i] & VF3_NATIVE_START) != 0);
                } else {
                    side->kind = kind;
                    side->done = true;
                }
            }
        }
        kinds[i] = side->kind;
        all = all && side->done;
    }
    select->active = !all;
    return all;
}

typedef struct {
    float x0, y0, x1, y1;
    float u0, v0, u1, v1;
} select_sprite;

typedef struct {
    uint16_t column, row, u0, v0, u1, v1;
} profile_strip;

typedef struct {
    unsigned slot;
    float matrix[3][4]; /* part-local to head space */
} select_part;

typedef struct {
    const char *model;
    unsigned costume;
    float projection[3][4];
    float light[4];
} select_head;

#include "native_port_select_data.inc"

/* Head motion, measured from the Normal Mode roster capture
 * (tools/select_head_motion.py, docs/re/select_head_motion.md).
 *
 * Recovered: once a head is drawn it turns about the model's Z axis by
 * exactly -6/65536 of a turn per TA list, with no easing, on all twelve
 * fighters.  The light is a world light that orbits at 256/65536 of a turn
 * per list, so in the head's own frame it turns the other way round by
 * +262/65536.  A blink hides the face's eye patch for nine lists.
 *
 * Preview, not recovered: the lists between a cursor move and the head
 * appearing (21 on entry, 22..30 after a move; 24 here) and the blink
 * schedule (retail timing is irregular across fighters; only Akira shows two
 * blinks, 42 lists apart, the first one list after the head appears). */
enum {
    HEAD_SPIN_UNITS = 6,
    HEAD_LIGHT_UNITS = 262, /* 256 orbit + 6 spin, in the head's own frame */
    HEAD_ENTRY_GAP = 21,
    HEAD_MOVE_GAP = 24,
    BLINK_PERIOD = 42,
    BLINK_LISTS = 9
};

/* Opening director's eyelid sequence (docs/re/native_facial_animation.md),
 * held on its last slot for the ninth list. */
static const uint8_t blink_slots[BLINK_LISTS] = {4, 5, 6, 7, 6, 5, 4, 4, 4};

/* Normal Mode TA 313. CP_SELVF page 0 has the frame and backdrop; page 1
 * has the grid and lettering. UVs address the unflipped PVR pages. */
static const select_sprite backdrop[] = {
    {0, 8, 639.84f, 46.75f, 0, .99609375f, .96875f, .9375f},
    {0, 48, 319.92f, 346.75f, .484375f, .46875f, .96875f, .0008202f},
    {319.92f, 48, 639.84f, 346.75f, 0, .46875f, .484375f, .0008202f},
    {0, 48, 319.92f, 346.75f, 0, .9375f, .484375f, .46875f}
};

/* The second player's frame, cell 0x417A, and "VS." between both, 0x417B. */
static const select_sprite versus[] = {
    {319.92f, 48, 639.84f, 346.75f, .484375f, .9375f, .96875f, .46875f},
    {288.96f, 248, 361.20f, 286.75f, .421875f, .6875f, .53125f, .625f}
};
#define RIGHT_PANEL 319.92f

static const select_sprite grid[] = {
    {0, 348, 639.84f, 486.75f, 0, .99609375f, .96875f, .78125f},
    {41.28f, 348, 598.56f, 466.75f, .0625f, .99609375f, .90625f, .8125f}
};

static const select_sprite caption[] = {
    {20.64f, 18, 196.08f, 46.75f, .53125f, .6875f, .796875f, .640625f},
    {206.4f, 18, 237.36f, 46.75f, .796875f, .6875f, .84375f, .640625f},
    {258, 18, 526.32f, 46.75f, 0, .59375f, .40625f, .546875f}
};

static bool draw_sprite(SDL_Renderer *renderer, SDL_Texture *texture, select_sprite s,
                        float left, float scale)
{
    const float x0 = left + s.x0 * scale, x1 = left + s.x1 * scale;
    const float y0 = s.y0 * scale, y1 = s.y1 * scale;
    const SDL_FColor white = {1, 1, 1, 1};
    const SDL_Vertex vertices[] = {
        {{x0, y0}, white, {s.u0, s.v0}}, {{x1, y0}, white, {s.u1, s.v0}},
        {{x0, y1}, white, {s.u0, s.v1}}, {{x1, y1}, white, {s.u1, s.v1}}
    };
    const int indices[] = {0, 1, 2, 1, 3, 2};
    return SDL_RenderGeometry(renderer, texture, vertices, 4, indices, 6);
}

static bool draw_portrait(vf3_port_select *select, unsigned place, SDL_Renderer *renderer,
    const vf3_asset_pack *pack, vf3_fighter_raster *raster, float left, float scale,
    const SDL_Rect *aperture)
{
    const vf3_port_select_side *side = &select->sides[place];
    const select_head *head = &head_views[side->cursor];
    vf3_fighter_view *view = &select->heads[side->cursor];
    vf3_fighter_view *scene = &select->scenes[side->cursor];
    const unsigned part_count = head_part_counts[side->cursor];
    left += RIGHT_PANEL * scale * (float)place;
    if (!view->scene.meshes) {
        char model[16], texture[16];
        snprintf(model, sizeof model, "MKAO_%s.POL", head->model);
        snprintf(texture, sizeof texture, "MKAO_%s.TEX", head->model);
        loaded_asset assets[2] = {{0}};
        const bool loaded = vf3_port_asset_load(pack, model, &assets[0]) == 0 &&
                            vf3_port_asset_load(pack, texture, &assets[1]) == 0 &&
                            assets[0].size <= UINT32_MAX &&
                            vf3_fighter_view_init_faces(renderer, assets[0].data,
                                (uint32_t)assets[0].size, assets[1].data, assets[1].size,
                                raster, 0xFAu, view) == 0 && /* slots 1, 3 and the eyelids 4-7 */
                            (!part_count || (vf3_fighter_view_init_raster(renderer,
                                assets[0].data, (uint32_t)assets[0].size, assets[1].data,
                                assets[1].size, raster, scene) == 0));
        vf3_port_assets_release(assets, 2);
        if (!loaded)
            return SDL_SetError("cannot load selection head %s", head->model);
    }
    const SDL_Rect panel = {(int)(left + 21 * scale), (int)(59 * scale),
                            (int)(288 * scale), (int)(280 * scale)};
    const unsigned gap = side->first_head ? HEAD_ENTRY_GAP : HEAD_MOVE_GAP;
    if (side->head_age < gap)
        return true;
    const unsigned lists = side->head_age - gap;
    /* M * Rz(theta) turns the model before it is projected. */
    const float theta = -(float)(lists * HEAD_SPIN_UNITS) * 6.28318531f / 65536.0f;
    const float c = cosf(theta), s = sinf(theta);
    const float psi = (float)(lists * HEAD_LIGHT_UNITS) * 6.28318531f / 65536.0f;
    const float lc = cosf(psi), ls = sinf(psi);
    float projection[3][4], light[4] = {head->light[0],
        lc * head->light[1] - ls * head->light[2], ls * head->light[1] + lc * head->light[2],
        head->light[3]};
    for (unsigned row = 0; row < 3; ++row) {
        const float *m = head->projection[row];
        projection[row][0] = m[0] * c + m[1] * s;
        projection[row][1] = -m[0] * s + m[1] * c;
        projection[row][2] = m[2];
        projection[row][3] = m[3];
    }
    const unsigned phase = lists % BLINK_PERIOD;
    const unsigned face = phase >= 1 && phase <= BLINK_LISTS ? blink_slots[phase - 1] : 1;
    raster->fog = false;
    raster->receiving = false;
    vf3_fighter_raster_clear(raster);
    bool drawn = SDL_SetRenderClipRect(renderer, &panel) &&
        vf3_fighter_view_draw_projected_head(view, projection, light, head->costume, face,
                                            left, scale) == 0;
    /* Rigid parts the capture shows (Kage's mask, buns, ...): the head's
     * projection after the part's own part-local to head-space map. */
    for (unsigned i = 0; drawn && i < part_count; ++i) {
        const select_part *part = &head_parts[side->cursor][i];
        float composed[3][4], local_light[4] = {light[0]};
        for (unsigned row = 0; row < 3; ++row) {
            for (unsigned col = 0; col < 4; ++col) {
                composed[row][col] = projection[row][3] * (col == 3);
                for (unsigned k = 0; k < 3; ++k)
                    composed[row][col] += projection[row][k] * part->matrix[k][col];
            }
        }
        for (unsigned col = 0; col < 3; ++col) {
            local_light[1 + col] = 0;
            for (unsigned k = 0; k < 3; ++k)
                local_light[1 + col] += part->matrix[k][col] * light[1 + k];
        }
        drawn = vf3_fighter_view_draw_projected_slot(scene, composed, local_light,
                                                    part->slot, left, scale) == 0;
    }
    drawn = drawn && vf3_fighter_raster_present(renderer, raster);
    return SDL_SetRenderClipRect(renderer, aperture) && drawn;
}

static bool draw_profile(SDL_Renderer *renderer, SDL_Texture *atlas,
    const profile_strip *strips, unsigned count, float left, float scale)
{
    for (unsigned i = 0; i < count; ++i) {
        const profile_strip s = strips[i];
        const float x = s.column * 10.32f, y = 58.0f + s.row * 30.0f;
        const select_sprite sprite = {x, y, x + (s.u1 - s.u0) * 1.29f,
            y + (s.v0 - s.v1 - 1) * 1.25f, s.u0 / 512.0f, s.v0 / 512.0f,
            s.u1 / 512.0f, s.v1 / 512.0f};
        if (!draw_sprite(renderer, atlas, sprite, left, scale))
            return false;
    }
    return true;
}

static bool draw_timer(SDL_Renderer *renderer, SDL_Texture *atlas, unsigned elapsed,
                       float left, float scale)
{
    /* The first change from 20 to 19 is 100 lists after scene entry; later
     * changes are 64 lists apart in the Normal Mode capture. */
    const unsigned remaining = elapsed < 100 ? 20 : 19 - (elapsed - 100) / 64;
    const unsigned digits[] = {remaining / 10, remaining % 10};
    for (unsigned i = 0; i < SDL_arraysize(digits); ++i) {
        const float x = 546.96f + i * 30.96f;
        const unsigned u = 192 + digits[i] * 24;
        const select_sprite glyph = {x, 18, x + 30.96f, 48,
            u / 512.0f, .140625f, (u + 24) / 512.0f, .0942383f};
        if (!draw_sprite(renderer, atlas, glyph, left, scale))
            return false;
    }
    return true;
}

static bool draw_start_prompt(SDL_Renderer *renderer, SDL_Texture *font, float left, float scale)
{
    /* CP_ASC page 0x48000, the 8-texel cells in TA 394's PRESS START BUTTON. */
    static const uint8_t glyphs[][3] = {
        {39, 0, 152}, {40, 16, 152}, {41, 40, 160}, {42, 24, 152}, {43, 24, 152},
        {45, 24, 152}, {46, 32, 152}, {47, 8, 160}, {48, 16, 152}, {49, 32, 152},
        {51, 16, 160}, {52, 40, 152}, {53, 32, 152}, {54, 32, 152}, {55, 120, 160}, {56, 112, 160}
    };
    for (unsigned i = 0; i < SDL_arraysize(glyphs); ++i) {
        const float x = glyphs[i][0] * 10.32f;
        const unsigned u = glyphs[i][1], v = glyphs[i][2];
        const select_sprite glyph = {x, 468, x + 10.32f, 478,
            u / 256.0f, v / 256.0f, (u + 8) / 256.0f, (v - 8) / 256.0f};
        if (!draw_sprite(renderer, font, glyph, left, scale))
            return false;
    }
    return true;
}

static select_sprite name_cell(uint8_t kind, float x, float y)
{
    unsigned i = 0;
    while (roster[i].kind != kind) ++i;
    const unsigned u = roster[i].name_x, v = roster[i].name_y, width = roster[i].name_width;
    return (select_sprite){x, y, x + 1.29f * (float)width, y + 28.75f, (float)u / 512.0f,
        1 - (float)v / 512.0f, (float)(u + width) / 512.0f, 1 - (float)(v + 24) / 512.0f};
}

/* 0x8C07D214: the places of the team, and who has them so far. */
static bool draw_team(const vf3_port_select *select, unsigned place, SDL_Renderer *renderer,
                      SDL_Texture *atlas, float left, float scale)
{
    const vf3_port_select_side *side = &select->sides[place];
    const vf3_team_choice *team = side->team;
    const float column = place ? 33.0f : 3.0f;
    for (unsigned i = 0; i < team->size; ++i) {
        const float y = 60.0f + 30.0f * (float)i;
        const float u = (place ? 0.0f : 96.0f) + 16.0f * (float)(i + 1u);
        const select_sprite digit = {column * 10.32f, y, (column + 2) * 10.32f, y + 28.75f, u / 512.0f,
                                     1 - 440 / 512.0f, (u + 16) / 512.0f, 1 - 463 / 512.0f};
        if (!draw_sprite(renderer, atlas, digit, left, scale)) return false;
        if (i > team->count) continue;
        const uint8_t kind = i < team->count ? team->costume[i] % VF3_TEAM_OTHER_SUIT
                                             : roster[side->cursor].kind;
        /* Who is under the cursor blinks in the next place. */
        if (i == team->count && select->elapsed % 16u >= 8u) continue;
        if (!draw_sprite(renderer, atlas, name_cell(kind, (column + 3) * 10.32f, y), left, scale))
            return false;
    }
    return true;
}

/* 0x8C07D214 too: the name over the portrait, on the right at the column of
 * 0x0C0F42A8. */
static bool draw_name(const vf3_port_select *select, unsigned place, SDL_Renderer *renderer,
                      SDL_Texture *atlas, float left, float scale)
{
    static const uint8_t columns[] = {49, 49, 49, 51, 53, 47, 53, 51, 51, 49, 51, 53, 37};
    const vf3_port_select_side *side = &select->sides[place];
    if (side->team) return draw_team(select, place, renderer, atlas, left, scale);
    const uint8_t kind = roster[side->cursor].kind;
    return draw_sprite(renderer, atlas, name_cell(kind, 10.32f * (float)(place ? columns[kind] : 3u), 68),
                       left, scale);
}

/* The frame in the roster with the player's number; cells 0x417D to 0x417F,
 * the last for both on the same fighter. */
static bool draw_cursor(const vf3_port_select *select, unsigned place, SDL_Renderer *renderer,
                        SDL_Texture *atlas, float left, float scale)
{
    const unsigned at = select->sides[place].cursor;
    const bool both = select->players == 2 && at == select->sides[place ^ 1u].cursor;
    const float u = .140625f * (float)(both ? 2u : place);
    const float x = 41.28f + 92.88f * (float)(at % COLUMNS), y = 348 + 60.0f * (float)(at / COLUMNS);
    return draw_sprite(renderer, atlas, (select_sprite){x, y, x + 92.88f, y + 58.75f,
                       u, .6875f, u + .140625f, .59375f}, left, scale);
}

bool vf3_port_select_draw(vf3_port_select *select, SDL_Renderer *renderer,
                          const vf3_asset_pack *pack, vf3_fighter_raster *raster,
                          SDL_Texture *font, int width, int height)
{
    const float scale = height / 480.0f, left = (width - 640.0f * scale) * .5f;
    const SDL_Rect aperture = {(int)left, 0, (int)(640.0f * scale), height};
    SDL_Texture *const *pages = select->pages[select->sides[0].team != NULL];
    SDL_Texture *atlas = pages[1];
    const bool two = select->players == 2;
    bool ok = SDL_SetRenderClipRect(renderer, &aperture) &&
              SDL_SetTextureScaleMode(pages[0], SDL_SCALEMODE_NEAREST);
    for (unsigned i = 0; ok && i < SDL_arraysize(backdrop); ++i)
        ok = draw_sprite(renderer, pages[0], backdrop[i], left, scale);
    if (two) ok = ok && draw_sprite(renderer, pages[0], versus[0], left, scale);

    for (unsigned i = 0; ok && i < select->players; ++i)
        ok = draw_portrait(select, i, renderer, pack, raster, left, scale, &aperture);
    ok = ok && SDL_SetTextureScaleMode(atlas, SDL_SCALEMODE_NEAREST) &&
         draw_sprite(renderer, atlas, grid[0], left, scale) &&
         SDL_SetTextureScaleMode(atlas, SDL_SCALEMODE_LINEAR) &&
         draw_sprite(renderer, atlas, grid[1], left, scale) &&
         SDL_SetTextureScaleMode(atlas, SDL_SCALEMODE_NEAREST);
    for (unsigned i = 0; ok && i < SDL_arraysize(caption); ++i)
        ok = draw_sprite(renderer, atlas, caption[i], left, scale);
    ok = ok && draw_timer(renderer, atlas, select->elapsed, left, scale);
    if (two) {
        ok = ok && draw_sprite(renderer, atlas, versus[1], left, scale);
    } else {
        ok = ok && draw_profile(renderer, atlas, profile_labels, SDL_arraysize(profile_labels), left, scale) &&
             draw_profile(renderer, atlas, profile_values[select->sides[0].cursor],
                          SDL_arraysize(profile_values[0]), left, scale);
        if (select->elapsed % 32 < 24)
            ok = ok && draw_start_prompt(renderer, font, left, scale);
    }
    for (unsigned i = 0; ok && i < select->players; ++i) {
        /* A frame blinks until its fighter is taken. */
        if (!two || select->sides[i].done || (select->elapsed + 8u * i) % 16u < 12u)
            ok = draw_cursor(select, i, renderer, atlas, left, scale);
        ok = ok && draw_name(select, i, renderer, atlas, left, scale);
    }
    if (select->rejected)
        ok = ok && SDL_SetRenderDrawColor(renderer, 18, 13, 10, 255) &&
             SDL_RenderDebugText(renderer, left + 350.88f * scale, 318 * scale, "Choose Akira or Wolf");
    return SDL_SetRenderClipRect(renderer, NULL) && ok;
}
