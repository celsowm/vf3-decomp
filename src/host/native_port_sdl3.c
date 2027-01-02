/* Standalone native fight shell.  It loads extracted data from VFA and owns
 * input, presentation, and the frame clock directly through SDL3. */
#include <SDL3/SDL.h>

#include <ctype.h>
#include <errno.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "arcade.h"
#include "team.h"
#include "asset_pack.h"
#include "collision.h"
#include "native_port_moves.h"
#include "fighter_view.h"
#include "fight.h"
#include "motion_pose.h"
#include "fight_push.h"
#include "retail_cpu.h"
#include "retail_motion.h"
#include "matrix.h"
#include "pol.h"
#include "pose_data.h"
#include "pvr_texture.h"
#include "native_port_audio.h"
#include "native_port_movelist.h"
#include "native_port_sound.h"
#include "native_port_title.h"
#include "native_port_input.h"
#include "native_port_retail.h"
#include "native_port_options.h"
#include "native_port_presentation.h"
#include "native_port_title_card.h"
#include "native_port_menu.h"
#include "native_port_select.h"
#include "retail/fighter_pieces.h"
#include "native_port_movie.h"
#include "native_port_records.h"
#include "native_port_stage_select.h"
#include "native_port_settings.h"
#include "native_port_training.h"
#include "native_port_hud.h"
#include "native_port_sprites.h"
#include "title_records.h"

#define WIDTH 960
#define HEIGHT 540
#define FPS 60
#define MAX_FRAME_LAG_DIVISOR 4u

enum { RETAIL_ROUND_HEALTH = 201 };

/* The stage of a fight outside Normal Mode. */
enum { VERSUS_STAGE = 0x09 };

typedef struct {
    uint8_t kind;
    uint8_t costume;
    const char *motion_code;
    const char *label;
    uint16_t idle, punch;
} fight_fighter_desc;

enum { PREVIEW_AKIRA, PREVIEW_WOLF, PREVIEW_PAI, PREVIEW_LAU };

static const fight_fighter_desc preview_fighters[] = {
    {0, 0, "AKI", "AKIRA", 0x41a, 0x62f},
    {7, 20, "WOL", "WOLF", 0x5c8, 0x611},
    {6, 19, "PAI", "PAI", 0x952, 0x966},
    {4, 4, "LAU", "LAU", 0x956, 0x5d2},
    {5, 18, "JEF", "JEFFRY", 0x955, 0x615},
    {3, 16, "KAG", "KAGE-MARU", 0x953, 0x604},
    {12, 12, "RIK", "TAKA-ARASHI", 0x70c, 0x337},
    {11, 11, "AIK", "AOI", 0x2a9, 0x61a},
    {10, 10, "TOU", "LION", 0x40c, 0x609},
    {8, 21, "SUI", "SHUN DI", 0x177, 0x645},
    {1, 1, "JAC", "JACKY", 0x954, 0x5ef},
    {2, 15, "SAR", "SARAH", 0x3f5, 0x5f9}
};

/* Dural is only met, never chosen. */
static const fight_fighter_desc dural_fighter =
    {9, 9, "DUR", "DURAL", 0x41a, 0x62f};

static const fight_fighter_desc *fighter_of_kind(uint8_t kind)
{
    for (unsigned slot = 0; slot < SDL_arraysize(preview_fighters); ++slot)
        if (preview_fighters[slot].kind == kind)
            return &preview_fighters[slot];
    return &dural_fighter;
}

static unsigned normal_opponent(unsigned slot)
{
    const unsigned kind = preview_fighters[slot].kind;
    return kind == 1 || kind == 2 ? PREVIEW_LAU : PREVIEW_PAI;
}

typedef struct {
    const fight_fighter_desc *desc;
    const vf3_native_motion_bank *bank;
    title_costume_view *view;
} fight_actor_assets;

static void bind_fight_actor(fight_actor_assets *actor, vf3_native_fighter *fighter,
    const fight_fighter_desc *desc, const vf3_native_motion_bank *bank,
    title_costume_view *view)
{
    *actor = (fight_actor_assets){desc, bank, view};
    fighter->fighter_kind = actor->desc->kind;
    fighter->strikes = actor->bank->strikes;
}

/* Expanded roster preview shares action rules and several animation clips.
 * The idle and punch entries come from the retained per-fighter captures. */
static bool load_preview_bank(vf3_native_motion_bank *bank, const MtFile *motions,
    const fight_fighter_desc *desc, bool lau_opponent, const loaded_asset *events)
{
    const vf3_native_fight_clip clips[VF3_NATIVE_POSE_COUNT] = {
        [VF3_NATIVE_POSE_IDLE] = {desc->idle, 0, 0},
        [VF3_NATIVE_POSE_ADVANCE] = {0x6f1, 28, 0},
        [VF3_NATIVE_POSE_STEP_FORWARD] = {0x921, 32, 0},
        [VF3_NATIVE_POSE_STEP_BACK] = {0x922, 32, 0},
        [VF3_NATIVE_POSE_GUARD] = {0x93, 0, 10},
        [VF3_NATIVE_POSE_GUARD_ENTRY] = {0x93, 0, 10},
        [VF3_NATIVE_POSE_GUARD_HOLD] = {0x93, 0, 10},
        [VF3_NATIVE_POSE_PUNCH] = {desc->punch, 0, 9},
        [VF3_NATIVE_POSE_KICK] = {desc->kind == 0 ? 0x1b3 : desc->kind == 7 ? 0x220 :
                                  lau_opponent ? 0x225 : 0x21e, 0, 14},
        [VF3_NATIVE_POSE_THROW] = {0x52b, 35, 9},
        [VF3_NATIVE_POSE_HIT] = {0x0a3, VF3_NATIVE_COUNTER_STAGGER_CYCLE, 0},
        [VF3_NATIVE_POSE_KNOCKOUT] = {0x7c6, 62, 0},
        [VF3_NATIVE_POSE_LAUNCHED] = {0x60f, VF3_NATIVE_COUNTER_FALL_CYCLE, 0},
        [VF3_NATIVE_POSE_COUNTER_STAGGER] = {0x0a3, VF3_NATIVE_COUNTER_STAGGER_CYCLE, 0},
        [VF3_NATIVE_POSE_COUNTER_FALL] = {0x60f, VF3_NATIVE_COUNTER_FALL_CYCLE, 0},
        [VF3_NATIVE_POSE_COUNTER_LOW_FALL] = {0x1a3, VF3_NATIVE_COUNTER_LOW_FALL_CYCLE, 0},
        [VF3_NATIVE_POSE_WIN] = {desc->kind == 0 ? 0x8e2 : desc->kind == 7 ? 0x9fb : 0, 0, 0}
    };
    /* Not every pair package holds every clip: a missing one is replaced by
     * another kick, or by the idle stance. */
    vf3_native_fight_clip present[VF3_NATIVE_POSE_COUNT];
    memcpy(present, clips, sizeof present);
    for (unsigned pose = 0; pose < VF3_NATIVE_POSE_COUNT; ++pose) {
        const uint16_t other[] = {0x21e, 0x225, 0x220, 0x1b3, desc->idle};
        MtMotionView view;
        vf3_native_motion_stream stream;
        for (unsigned i = pose == VF3_NATIVE_POSE_KICK ? 0 : SDL_arraysize(other) - 1u;
             present[pose].id && i < SDL_arraysize(other) &&
             vf3_native_motion_load(motions, present[pose].id, present[pose].cycle,
                                    &view, &stream) != 0; ++i)
            present[pose] = (vf3_native_fight_clip){other[i], 0, 0};
    }
    if (vf3_native_motion_bank_load_clips(bank, motions, present) != 0)
        return false;
    if (events->data && vf3_native_motion_bank_load_punch_events(bank, events->data, events->size) != 0) {
        fprintf(stderr, "vf3port: %s punch %u uses preview timing (MOTHEAD record unavailable)\n",
                desc->label, (unsigned)desc->punch);
    }
    return true;
}

/* The clip the port shows for a fighter, as the motion player picks it. */
static uint16_t shown_clip(const vf3_native_motion_bank *bank, const vf3_native_fighter *fighter)
{
    vf3_native_pose_state pose = fighter->pose;
    if (fighter->active_preview_motion)
        return (uint16_t)fighter->active_preview_motion->view.motion_id;
    if (pose == VF3_NATIVE_POSE_RETREAT)
        pose = VF3_NATIVE_POSE_ADVANCE;
    else if (pose == VF3_NATIVE_POSE_RECOVERY)
        pose = VF3_NATIVE_POSE_IDLE;
    return (uint16_t)bank->views[pose].motion_id;
}

/* The retail motion, frame and flag words behind each fighter.  The CPU AI
 * will read these; nothing does yet.  VF3_RETAIL_MOTION=1 prints changes. */
/* Standing catches as retail records them (docs/re/cpu_ai_recon.md). Each side
 * plays its clips in turn and stands where they take it, carrying on from the
 * end of the one before. Other characters are not recorded. */
enum { CATCH_THROWER, CATCH_VICTIM, CATCH_SIDES, CATCH_CLIPS = 1 + VF3_NATIVE_THROW_STAGES,
       CATCH_TICKS = 230 };

typedef struct {
    uint8_t kind;
    struct {
        uint16_t motion, start;
        int8_t sign; /* -1: the clip is played facing back */
    } clips[CATCH_SIDES][CATCH_CLIPS];
    uint16_t ticks[CATCH_SIDES];
    /* The thrower's measured steps back, not part of its clips. */
    struct { uint16_t tick; float back; } steps[2];
    vf3_native_throw_damage damage[3];
    uint8_t damage_count;
} catch_record;

static const catch_record catch_records[] = {
    {.kind = 0, /* Akira, Training */
     .clips = {{{0x9c1, 0, 1}}, {{0x00a, 0, 1}, {0x06d, 73, 1}, {0x6a8, 143, 1}}},
     .ticks = {125, 193}, .steps = {{73, 0.10f}, {89, 0.15f}},
     .damage = {{39, 20}, {46, 10}, {61, 10}}, .damage_count = 3},
    {.kind = 7, /* Wolf, Normal Mode */
     .clips = {{{0x450, 0, 1}, {0x06d, 140, 1}, {0x6a8, 180, 1}},
               {{0x451, 0, 1}, {0x06d, 140, 1}, {0x705, 161, -1}}},
     .ticks = {230, 221}, .damage = {{115, 60}}, .damage_count = 1},
};

typedef struct {
    vf3_native_preview_command command;
    vf3_native_strike strike;
    vf3_native_move_motion clips[CATCH_SIDES][CATCH_CLIPS];
    vf3_native_throw_path paths[CATCH_SIDES];
    float points[CATCH_SIDES][CATCH_TICKS][2];
} recorded_catch;

/* Pai's three punches into back+kick. Each move starts on the tick of the
 * one before it that retail used (docs/re/cpu_ai_recon.md). */
enum { PAI_COMBO_KIND = 6, PAI_COMBO_MOVES = 4 };

typedef struct {
    vf3_native_preview_command commands[PAI_COMBO_MOVES];
    vf3_native_strike strikes[PAI_COMBO_MOVES];
    vf3_native_move_motion motions[PAI_COMBO_MOVES];
    vf3_native_move_motion reactions[PAI_COMBO_MOVES];
} recorded_combo;

static void bind_recorded_combo(recorded_combo *slot, vf3_native_fighter *fighter,
                                const MtFile *motions, const loaded_asset *events)
{
    /* Inputs are relative to the facing: LEFT is back (docs/re/moves.md). */
    static const uint32_t back[] = {VF3_NATIVE_MOVE_LEFT};
    /* Later moves first: the first matching row wins. */
    /* The reaction, its length and first slide step are what the retail
     * defender showed (docs/re/cpu_ai_recon.md). */
    static const struct {
        uint16_t clip;
        unsigned id, from, at;
        vf3_native_action action;
        uint16_t reaction;
        unsigned reaction_ticks;
        float push;
    } rows[PAI_COMBO_MOVES] = {
        {0x676, 4, 3, 17, VF3_NATIVE_ACTION_KICK, 0x60f, 56, 0.0f},
        {0x969, 3, 2, 8, VF3_NATIVE_ACTION_PUNCH, 0xa2, 33, 0.150f},
        {0x968, 2, 1, 9, VF3_NATIVE_ACTION_PUNCH, 0xa0, 33, 0.123f},
        {0x966, 1, 0, 0, VF3_NATIVE_ACTION_PUNCH, 0xa0, 33, 0.150f},
    };
    fighter->preview_commands = NULL;
    fighter->preview_command_count = 0;
    fighter->combo_count = 0;
    if (fighter->fighter_kind != PAI_COMBO_KIND)
        return;
    for (unsigned i = 0; i < PAI_COMBO_MOVES; ++i) {
        if (vf3_native_move_motion_load_authored(&slot->motions[i], &slot->strikes[i], motions,
                rows[i].clip, events->data, events->size) != 0 ||
            vf3_native_move_motion_load(&slot->reactions[i], motions, rows[i].reaction, 1) != 0) {
            fprintf(stderr, "vf3port: Pai's combo needs clip %x; not bound\n", rows[i].clip);
            return;
        }
        slot->reactions[i].impact_frame = 0;
        slot->commands[i] = (vf3_native_preview_command){
            .hit_reaction = &slot->reactions[i], .hit_reaction_ticks = rows[i].reaction_ticks,
            .hit_push = rows[i].push,
            .trigger = rows[i].action, .action = rows[i].action,
            .strike = &slot->strikes[i], .motion = &slot->motions[i],
            .id = rows[i].id, .chain_from = rows[i].from,
            .chain_end = rows[i].at, .chain_at = rows[i].at
        };
    }
    slot->commands[0].directions = back;
    slot->commands[0].direction_count = 1;
    slot->commands[0].window = 1;
    fighter->preview_commands = slot->commands;
    fighter->preview_command_count = PAI_COMBO_MOVES;
}

/* Root of a clip on a tick, as {forward, side}; the clips face -Z. */
static bool clip_root(const vf3_native_move_motion *clip, unsigned tick, float point[2])
{
    float channels[VF3_NATIVE_MOTION_CHANNELS];
    const unsigned frame = tick + 1u < clip->stream.cycle ? tick + 1u : clip->stream.cycle;
    if (vf3_native_motion_eval(&clip->stream, (int32_t)(frame * 256u), channels) != 0)
        return false;
    point[0] = -channels[2];
    point[1] = channels[0];
    return true;
}

static bool build_catch_path(recorded_catch *slot, const catch_record *record, unsigned side)
{
    float carry[2] = {0.0f, 0.0f}, root[2];
    unsigned clip = 0;
    for (unsigned tick = 0; tick < record->ticks[side]; ++tick) {
        if (clip + 1u < CATCH_CLIPS && record->clips[side][clip + 1u].motion &&
            tick == record->clips[side][clip + 1u].start) {
            if (!clip_root(&slot->clips[side][clip], tick - 1u - record->clips[side][clip].start, root))
                return false;
            for (unsigned axis = 0; axis < 2; ++axis)
                carry[axis] += (float)record->clips[side][clip].sign * root[axis];
            ++clip;
        }
        if (!clip_root(&slot->clips[side][clip], tick - record->clips[side][clip].start, root))
            return false;
        float *point = slot->points[side][tick];
        for (unsigned axis = 0; axis < 2; ++axis)
            point[axis] = carry[axis] + (float)record->clips[side][clip].sign * root[axis];
        if (side == CATCH_THROWER)
            for (unsigned i = SDL_arraysize(record->steps); i-- > 0;)
                if (record->steps[i].tick && tick >= record->steps[i].tick) {
                    point[0] -= record->steps[i].back;
                    break;
                }
    }
    slot->paths[side] = (vf3_native_throw_path){slot->points[side], record->ticks[side],
        side == CATCH_VICTIM ? slot->points[side][0][0] : 0.0f};
    return true;
}

static void bind_recorded_catch(recorded_catch *slot, vf3_native_fighter *fighter,
                                const MtFile *motions)
{
    const catch_record *record = NULL;
    for (unsigned i = 0; i < SDL_arraysize(catch_records); ++i)
        if (catch_records[i].kind == fighter->fighter_kind)
            record = &catch_records[i];
    fighter->standing_catch = NULL;
    if (!record)
        return;
    for (unsigned side = 0; side < CATCH_SIDES; ++side) {
        for (unsigned clip = 0; clip < CATCH_CLIPS && record->clips[side][clip].motion; ++clip) {
            if (vf3_native_move_motion_load(&slot->clips[side][clip], motions,
                                            record->clips[side][clip].motion, 1) != 0)
                return;
            slot->clips[side][clip].impact_frame = 0;
        }
        if (!build_catch_path(slot, record, side))
            return;
    }
    slot->strike = (vf3_native_strike){.first = 0, .end = 2, .duration = record->ticks[CATCH_THROWER]};
    slot->command = (vf3_native_preview_command){
        .trigger = VF3_NATIVE_ACTION_THROW, .action = VF3_NATIVE_ACTION_THROW,
        .strike = &slot->strike, .motion = &slot->clips[CATCH_THROWER][0],
        .throw_reaction = &slot->clips[CATCH_VICTIM][0],
        .throw_reaction_ticks = record->ticks[CATCH_VICTIM],
        .throw_damage = record->damage, .throw_damage_count = record->damage_count,
        .throw_path = &slot->paths[CATCH_THROWER], .throw_victim_path = &slot->paths[CATCH_VICTIM]};
    for (unsigned i = 0; i < VF3_NATIVE_THROW_STAGES; ++i) {
        if (record->clips[CATCH_THROWER][i + 1u].motion) {
            slot->command.thrower_follow[i] = &slot->clips[CATCH_THROWER][i + 1u];
            slot->command.thrower_follow_start[i] = record->clips[CATCH_THROWER][i + 1u].start;
        }
        if (record->clips[CATCH_VICTIM][i + 1u].motion) {
            slot->command.throw_follow[i] = &slot->clips[CATCH_VICTIM][i + 1u];
            slot->command.throw_follow_start[i] = record->clips[CATCH_VICTIM][i + 1u].start;
            if (record->clips[CATCH_VICTIM][i + 1u].sign < 0)
                slot->command.throw_turn_tick = record->clips[CATCH_VICTIM][i + 1u].start;
        }
    }
    if (vf3_native_preview_command_valid(&slot->command))
        fighter->standing_catch = &slot->command;
}

/* The dashes recorded in retail: clip and length per character, forward
 * then back.  Other characters have not been recorded. */
enum { DASH_TICKS = 39 };

typedef struct {
    vf3_native_dash dash[VF3_NATIVE_DASHES];
    vf3_native_move_motion clips[VF3_NATIVE_DASHES];
    float travel[VF3_NATIVE_DASHES][DASH_TICKS];
} recorded_dashes;

static void bind_recorded_dashes(recorded_dashes *slot, vf3_native_fighter *fighter,
                                 const MtFile *motions)
{
    static const struct { uint8_t kind; uint16_t motion[2], ticks[2]; } records[] = {
        {0, {0x002d, 0x07aa}, {36, 30}}, /* Akira */
        {7, {0x01a4, 0x07b5}, {39, 30}}, /* Wolf */
    };
    fighter->dashes = NULL;
    for (unsigned i = 0; i < SDL_arraysize(records); ++i) {
        if (records[i].kind != fighter->fighter_kind)
            continue;
        for (unsigned side = 0; side < VF3_NATIVE_DASHES; ++side) {
            float root[2];
            if (vf3_native_move_motion_load(&slot->clips[side], motions,
                                            records[i].motion[side], 1) != 0)
                return;
            slot->clips[side].impact_frame = 0;
            for (unsigned tick = 0; tick < records[i].ticks[side]; ++tick) {
                if (!clip_root(&slot->clips[side], tick, root))
                    return;
                slot->travel[side][tick] = root[0];
            }
            slot->dash[side] = (vf3_native_dash){&slot->clips[side], slot->travel[side],
                                                 records[i].ticks[side]};
            if (SDL_getenv("VF3_RETAIL_MOTION"))
                SDL_Log("dash %03x travels %.3f", (unsigned)records[i].motion[side],
                        slot->travel[side][records[i].ticks[side] - 1u]);
        }
        fighter->dashes = slot->dash;
    }
}

static void follow_retail_motions(vf3_retail_motion retail[2], const vf3_native_fight *fight,
    const fight_actor_assets actors[2])
{
    const vf3_native_fighter *fighters[2] = {&fight->player, &fight->cpu};
    for (unsigned i = 0; i < 2; ++i) {
        const uint16_t before = retail[i].state.motion;
        vf3_retail_motion_follow(&retail[i], (int)fighters[i]->pose, fighters[i]->pose_frame,
            shown_clip(actors[i].bank, fighters[i]), retail[i ^ 1u].state.motion);
        if (before != retail[i].state.motion && SDL_getenv("VF3_RETAIL_MOTION"))
            SDL_Log("fighter %u motion %03x flags72 %08x attack %u", i,
                    (unsigned)retail[i].state.motion, (unsigned)retail[i].state.flags72,
                    (unsigned)retail[i].state.attack_class);
    }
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

static void color(SDL_Renderer *r, uint8_t red, uint8_t green, uint8_t blue, uint8_t alpha)
{
    SDL_SetRenderDrawColor(r, red, green, blue, alpha);
}

static void fill(SDL_Renderer *r, float x, float y, float w, float h)
{
    SDL_FRect rect = { x, y, w, h };
    SDL_RenderFillRect(r, &rect);
}

enum {
    ASSET_STAGE_POL = 0,
    ASSET_STAGE_TEX,
    ASSET_STAGE_ENV_POL,
    ASSET_STAGE_ENV_TEX,
    ASSET_STAGE_SKY,
    ASSET_STAGE_CLI,
    ASSET_HUD,
    ASSET_HUD_FONT,
    ASSET_FIGHT_MOTHEAD,
    ASSET_COUNT
};

static int load_fight_assets(vf3_asset_pack *pack, loaded_asset *loaded, uint8_t stage)
{
    char stage_pol[16], stage_tex[16], stage_cli[16], env_pol[16], env_tex[16];
    snprintf(stage_pol, sizeof stage_pol, "ST%02X.POL", (unsigned)stage);
    snprintf(stage_tex, sizeof stage_tex, "ST%02X.TEX", (unsigned)stage);
    snprintf(stage_cli, sizeof stage_cli, "ST%02X.CLI", (unsigned)stage);
    snprintf(env_pol, sizeof env_pol, "ST%02X_E.POL", (unsigned)stage);
    snprintf(env_tex, sizeof env_tex, "ST%02X_E.TEX", (unsigned)stage);
    /* ST0B's floor entries are empty in the retail file table. */
    const bool has_floor_package = stage != 0x0b;
    const char *const required[ASSET_COUNT] = {
        [ASSET_STAGE_POL] = has_floor_package ? stage_pol : NULL,
        [ASSET_STAGE_TEX] = has_floor_package ? stage_tex : NULL,
        [ASSET_STAGE_ENV_POL] = env_pol,
        [ASSET_STAGE_ENV_TEX] = env_tex,
        [ASSET_STAGE_SKY] = vf3_stage_sky_file(stage),
        [ASSET_STAGE_CLI] = stage_cli,
        [ASSET_HUD] = "CP_GM_J.BIN",
        [ASSET_HUD_FONT] = "CP_ASC.BIN",
    };
    for (size_t i = 0; i < sizeof required / sizeof required[0]; ++i) {
        if (!required[i])
            continue;
        if (vf3_port_asset_load(pack, required[i], &loaded[i]) != 0) {
            fprintf(stderr, "vf3port: cannot read %s from asset pack\n", required[i]);
            vf3_port_assets_release(loaded, i);
            return -1;
        }
    }
    static const size_t model_assets[] = {
        ASSET_STAGE_POL, ASSET_STAGE_ENV_POL
    };
    static const size_t texture_assets[] = {
        ASSET_STAGE_TEX, ASSET_STAGE_ENV_TEX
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
            vf3_port_assets_release(loaded, ASSET_COUNT);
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
            vf3_port_assets_release(loaded, ASSET_COUNT);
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
                vf3_port_assets_release(loaded, ASSET_COUNT);
                return -1;
            }
        }
        free(slots);
        free(textures);
    }
    return 0;
}

/* The actor shadow is a small, soft contact patch on the stage plane. */
static void draw_contact_shadow(SDL_Renderer *renderer, const vf3_stage_camera *camera,
    const float root[3], float size)
{
    const vf3_stage_projection point = vf3_stage_project(camera, root[0], root[1], root[2]);
    SDL_Vertex vertices[13] = {0};
    int triangles[36];
    vertices[0].position = (SDL_FPoint){ point.x, point.y };
    vertices[0].color = (SDL_FColor){ 0.02f, 0.03f, 0.04f, 0.38f };
    for (int i = 0; i < 12; ++i) {
        const float angle = (float)i * (6.283185307f / 12.0f);
        const vf3_stage_projection edge = vf3_stage_project(camera,
            root[0] + 0.18f * size * SDL_cosf(angle), root[1],
            root[2] + 0.14f * size * SDL_sinf(angle));
        vertices[i + 1].position = (SDL_FPoint){ edge.x, edge.y };
        triangles[i * 3] = 0;
        triangles[i * 3 + 1] = i + 1;
        triangles[i * 3 + 2] = (i + 1) % 12 + 1;
    }
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_BLEND);
    SDL_RenderGeometry(renderer, NULL, vertices, SDL_arraysize(vertices), triangles,
                       SDL_arraysize(triangles));
    SDL_SetRenderDrawBlendMode(renderer, SDL_BLENDMODE_NONE);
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
    if (!outside)
        draw_contact_shadow(renderer, &camera, root, 1.0f);
    /* Retail submits terrain and fighter attachments in the same world
     * units under the scene matrix at 0x0C2A5F60. */
    return vf3_stage_project(&camera,
        root[0] + (float)fighter->facing * pose_root[12],
        root[1] + pose_height,
        root[2] + pose_root[14]);
}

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

typedef struct {
    const vf3_stage_heightmap *terrain;
    vf3_native_pose_workspace *workspace;
    const fight_actor_assets *actors;
    const vf3_native_motion_player *players;
    const vf3_native_fighter *first;
    bool failed;
} fight_contact_pose;

static float fight_step_distance(const void *context, const vf3_native_fighter *fighter,
    vf3_native_pose_state pose, uint32_t frame, unsigned *period)
{
    const fight_contact_pose *binding = context;
    const unsigned actor = fighter != binding->first;
    return vf3_native_motion_step_distance(binding->actors[actor].bank, pose, frame, period);
}

static float fight_attack_travel(const void *context, const vf3_native_fighter *fighter)
{
    const fight_contact_pose *binding = context;
    return vf3_native_motion_attack_travel(
        binding->actors[fighter != binding->first].bank, fighter);
}

static float fight_ground_height(const void *context, const vf3_native_fighter *fighter)
{
    float origin[3];
    vf3_stage_fighter_position(context, fighter, origin);
    return origin[1];
}

static int sample_contact_capsules(fight_contact_pose *contact,
    const vf3_native_fighter *fighter, vf3_native_action strike,
    vf3_native_capsule capsules[VF3_NATIVE_CAPSULE_LIMIT], float attachment_10[3])
{
    const size_t index = fighter != contact->first;
    float origin[3];
    vf3_stage_fighter_position(contact->terrain, fighter, origin);
    return vf3_native_fight_motion_capsules(contact->workspace, fighter,
        contact->actors[index].bank, &contact->players[index],
        origin, strike, capsules, attachment_10);
}

static int fight_pose_contact(void *context, const vf3_native_fighter *attacker,
                              const vf3_native_fighter *defender, vf3_native_contact_geometry *geometry)
{
    fight_contact_pose *contact = context;
    vf3_native_capsule strike[VF3_NATIVE_CAPSULE_LIMIT], body[VF3_NATIVE_CAPSULE_LIMIT];
    vf3_native_collision_result result;
    float attack_attachment[3], defend_attachment[3];
    const size_t targets = attacker->action == VF3_NATIVE_ACTION_THROW ? 1 : VF3_NATIVE_CAPSULE_LIMIT;
    if (sample_contact_capsules(contact, attacker, attacker->action, strike, attack_attachment) != 0 ||
        sample_contact_capsules(contact, defender, VF3_NATIVE_IDLE, body, defend_attachment) != 0 ||
        vf3_native_capsule_collide(strike, VF3_NATIVE_CAPSULE_LIMIT, body, targets, &result) != 0) {
        contact->failed = true;
        return 0;
    }
    if (!result.overlap_pairs)
        return 0;
    geometry->defender_attachment_x = defend_attachment[0];
    geometry->defender_attachment_z = defend_attachment[2];
    geometry->has_defender_attachment = true;
    if (attacker->action == VF3_NATIVE_ACTION_KICK) {
        /* Retail samples the terrain at the attacker's attachment 10 X/Z. */
        geometry->defender_clearance = defend_attachment[1] -
            vf3_stage_height(contact->terrain, attack_attachment[0], -attack_attachment[2]);
    }
    return 1;
}

static size_t st0b_support_preview(vf3_st0b_load loads[2], const vf3_native_fighter *fighter,
    const float position[3], const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16])
{
    /* 0x8C0A985E loads mass from the records at 0x0C11D8E8. The retail
     * support-point pairs 4/5 and 11/12 track pose rows 4 and 9 in the ST0B
     * capture. Keep the discrete 28-point mask as an explicit preview gap. */
    static const float weight[] = {79, 75, 55, 66, 65, 111, 48, 101, 63, 200, 61, 47, 230};
    static const unsigned shoes[] = {4, 9};
    if (fighter->action == VF3_NATIVE_LAUNCHED || fighter->fighter_kind >= SDL_arraysize(weight))
        return 0;
    const float mass = fminf(weight[fighter->fighter_kind], 100.0f);
    for (unsigned i = 0; i < SDL_arraysize(shoes); ++i) {
        const float *foot = matrices[shoes[i]] + 12;
        loads[i].position[0] = position[0] + (foot[0] - matrices[0][12]) * fighter->facing;
        loads[i].position[1] = position[1] + foot[1];
        loads[i].position[2] = position[2] + foot[2] - matrices[0][14];
        loads[i].force = (mass * 0.5f) * -0x1.61e4f6p-9f;
    }
    if (fighter->action == VF3_NATIVE_ACTION_KICK) {
        if (loads[1].position[1] < loads[0].position[1])
            loads[0] = loads[1];
        loads[0].force *= 2.0f;
        return 1;
    }
    return SDL_arraysize(shoes);
}

static void step_st07_glass_preview(vf3_st07_glass *glass, const vf3_native_fight *fight,
    const vf3_stage_heightmap *terrain)
{
    /* Translate the standalone fight's heavy reactions into eligible roots.
     * The panel distance and animation come from the original stage object. */
    const vf3_native_fighter *fighters[] = {&fight->player, &fight->cpu};
    float impacts[SDL_arraysize(fighters)][2];
    size_t count = 0;
    for (size_t i = 0; i < SDL_arraysize(fighters); ++i) {
        const vf3_native_fighter *fighter = fighters[i];
        if (fighter->action != VF3_NATIVE_LAUNCHED &&
            fighter->action != VF3_NATIVE_KNOCKOUT && !fighter->preview_reaction_ticks)
            continue;
        float root[3];
        vf3_stage_fighter_position(terrain, fighter, root);
        impacts[count][0] = root[0];
        impacts[count][1] = root[2];
        ++count;
    }
    vf3_stage_st07_glass_step(glass, impacts, count);
}

static int update_fight_camera_and_gaze(vf3_stage_camera *camera,
    const vf3_stage_heightmap *terrain, vf3_native_pose_workspace *workspace,
    const vf3_native_motion_player players[2], const vf3_native_fight *fight,
    const fight_actor_assets assets[2], uint16_t gaze[2][2][2], bool reset,
    vf3_st0b_load *platform_loads, size_t *load_count, vf3_st0d_dust *dust,
    float st05_anchors[2][3][3])
{
    const vf3_native_fighter *fighters[] = {&fight->player, &fight->cpu};
    const uint8_t kinds[] = {fighters[0]->fighter_kind, fighters[1]->fighter_kind};
    vf3_camera_actor actors[2];
    float heads[2][16];
    float dust_joints[2][3][3];
    *load_count = 0;
    for (unsigned i = 0; i < 2; ++i) {
        float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], height;
        const vf3_native_fighter *fighter = fighters[i];
        if (vf3_native_fight_motion_pose(workspace, fighter, &players[i], 1.0f,
                                         &height, matrices, &actors[i]) != 0)
            return -1;
        vf3_stage_fighter_position(terrain, fighter, actors[i].position);
        if (platform_loads)
            *load_count += st0b_support_preview(platform_loads + *load_count, fighter,
                                                actors[i].position, matrices);
        if (st05_anchors) {
            static const unsigned attachments[] = {14, 17, 1};
            for (unsigned anchor = 0; anchor < SDL_arraysize(attachments); ++anchor) {
                const float *point = matrices[attachments[anchor]] + 12;
                st05_anchors[i][anchor][0] = actors[i].position[0] +
                    (point[0] - matrices[0][12]) * fighter->facing;
                st05_anchors[i][anchor][1] = actors[i].position[1] + point[1];
                st05_anchors[i][anchor][2] = -(
                    actors[i].position[2] + point[2] - matrices[0][14]);
            }
        }
        if (dust) {
            static const unsigned attachments[] = {14, 17, 11};
            for (unsigned joint = 0; joint < SDL_arraysize(attachments); ++joint) {
                const float *point = matrices[attachments[joint]] + 12;
                dust_joints[i][joint][0] = actors[i].position[0] +
                    (point[0] - matrices[0][12]) * fighter->facing;
                dust_joints[i][joint][1] = actors[i].position[1] + point[1];
                dust_joints[i][joint][2] = actors[i].position[2] + point[2] - matrices[0][14];
            }
        }
        /* Use the same world basis and root-relative offsets as the fight
         * renderer. The world X reflection applies to the head basis too. */
        memcpy(heads[i], matrices[1], sizeof heads[i]);
        for (unsigned column = 0; column < 4; ++column)
            heads[i][4 * column] *= (float)fighter->facing;
        heads[i][12] += actors[i].position[0] - matrices[0][12] * fighter->facing;
        heads[i][13] += actors[i].position[1];
        heads[i][14] += actors[i].position[2] - matrices[0][14];
        actors[i].attachment_1[0] *= (float)fighter->facing;
        actors[i].attachment_10[0] *= (float)fighter->facing;
        for (unsigned axis = 0; axis < 3; ++axis) {
            actors[i].attachment_1[axis] += actors[i].position[axis];
            actors[i].attachment_10[axis] += actors[i].position[axis];
        }
    }
    if (reset)
        memset(gaze, 0, sizeof(uint16_t[2][2][2]));
    if (dust)
        vf3_stage_st0d_dust_step(dust, terrain, dust_joints);
    for (unsigned i = 0; i < 2; ++i)
        vf3_native_eye_gaze_step(heads[i], &heads[i ^ 1u][12], assets[i].desc->costume,
                                fighters[i]->action == VF3_NATIVE_KNOCKOUT, gaze[i]);
    float anchors[2][3];
    vf3_native_camera_anchors(actors, 0, anchors);
    *camera = vf3_stage_camera_track(*camera, terrain, anchors, kinds, reset);
    return 0;
}

/* A research file of the repository: relative to the current directory, or
 * else to the repository the executable was built in (build/<preset>/). */
static const char *repository_file(const char *path, char *buffer, size_t size)
{
    SDL_PathInfo info;
    const char *base = SDL_GetBasePath();
    if (SDL_GetPathInfo(path, &info) || !base)
        return path;
    const int length = snprintf(buffer, size, "%s../../%s", base, path);
    return length > 0 && (size_t)length < size && SDL_GetPathInfo(buffer, &info) ? buffer : path;
}

static bool write_physics_tick(FILE *trace, uint64_t tick, uint8_t stage, uint32_t input,
    const uint32_t *opponent_input,
    const vf3_native_fight *fight, const vf3_stage_heightmap *terrain,
    vf3_native_pose_workspace *workspace,
    const vf3_native_motion_player motion[2], const fight_actor_assets assets[2], unsigned round_tick, const uint16_t gaze[2][2][2],
    size_t platform_frame, const vf3_st07_glass *glass)
{
    const vf3_native_fighter *fighters[] = { &fight->player, &fight->cpu };
    const vf3_native_contact_event contacts[] = { fight->player_contact, fight->cpu_contact };
    unsigned glass_mask = 0, broken_glass_mask = 0;
    for (unsigned panel = 0; panel < VF3_ST07_PANEL_COUNT; ++panel) {
        if (glass->age[panel])
            glass_mask |= 1u << panel;
        if (glass->age[panel] == VF3_ST07_LAST_GLASS_AGE)
            broken_glass_mask |= 1u << panel;
    }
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
                           "%.9g,%.9g,%.9g,%u,%d,%d,%d,%d,%u,%u,%d,%d,%d,%u,%u,%d,%u,%d,%u,%u,%u,%d,%lld,%u,%u\n",
                    (unsigned long long)tick, actor, (unsigned)stage, (unsigned)input,
                    (unsigned)fighter->fighter_kind, (unsigned)assets[actor].desc->costume,
                    position[0], position[1], position[2], height,
                    (unsigned)motion[actor].motion_id,
                    (unsigned)motion[actor].pose_frame, fighter->health, fighter->facing,
                    fighter->guarding, (int)fighter->action, fighter->action_frame,
                    (int)contacts[actor].attack, (int)contacts[actor].blocked,
                    (int)fight->phase, (int)fight->round_result,
                    fight->round_result == VF3_NATIVE_RESULT_RING_OUT,
                    effective[0], effective[1], effective[2],
                    (unsigned)vf3_native_fight_face_slot(&motion[actor], round_tick, actor,
                        fight->phase == VF3_NATIVE_FIGHT),
                    (int16_t)gaze[actor][0][0], (int16_t)gaze[actor][0][1],
                    (int16_t)gaze[actor][1][0], (int16_t)gaze[actor][1][1],
                    (unsigned)motion[actor].face_frame,
                    actor ? (unsigned)(opponent_input ? *opponent_input : 0) : (unsigned)input,
                    actor == 0 || opponent_input != NULL,
                    (int)contacts[actor].counter, contacts[actor].damage,
                    fight->round_number, fight->timer_frames,
                    fight->hitstop_tick, fight->hitstop_remaining, contacts[actor].escaped,
                    fighter->started_move_id, contacts[actor].move_id, contacts[actor].window,
                    fighter->preview_throw_damage_taken,
                    terrain->platforms ? (long long)platform_frame : -1LL,
                    glass_mask, broken_glass_mask) < 0)
            return false;
    }
    return true;
}

static bool read_physics_input(FILE *file, uint32_t *mask, uint32_t *opponent_mask,
                               bool *has_opponent)
{
    char line[64], *end;
    if (!fgets(line, sizeof line, file) || (!strchr(line, '\n') && !feof(file)))
        return false;
    errno = 0;
    const unsigned long value = strtoul(line, &end, 16);
    if (end == line || errno || value > VF3_NATIVE_INPUT_MASK)
        return false;
    while (isspace((unsigned char)*end))
        ++end;
    *has_opponent = *end == ',';
    if (*has_opponent) {
        const char *start = end + 1;
        errno = 0;
        const unsigned long opponent = strtoul(start, &end, 16);
        if (end == start || errno || opponent > VF3_NATIVE_INPUT_MASK)
            return false;
        while (isspace((unsigned char)*end))
            ++end;
        *opponent_mask = (uint32_t)opponent;
    }
    if (*end)
        return false;
    *mask = (uint32_t)value;
    return true;
}

/* What one stage is drawn from.  The collision file, MOTHEAD and the HUD stay
 * in `assets`; the drawing assets are released once the views hold them. */
static bool load_stage_scene(SDL_Renderer *renderer, vf3_asset_pack *pack,
    vf3_fighter_raster *raster, uint8_t stage, loaded_asset *assets,
    vf3_stage_heightmap *terrain, SDL_Texture *sky[2], vf3_fighter_view *arena,
    vf3_fighter_view *environment)
{
    for (unsigned page = 0; page < 2; ++page) {
        SDL_DestroyTexture(sky[page]);
        sky[page] = NULL;
    }
    vf3_fighter_view_free(arena);
    vf3_fighter_view_free(environment);
    *arena = (vf3_fighter_view){0};
    *environment = (vf3_fighter_view){0};
    vf3_fighter_raster_forget_textures(raster);
    vf3_port_assets_release(assets, ASSET_FIGHT_MOTHEAD);
    memset(assets, 0, ASSET_FIGHT_MOTHEAD * sizeof assets[0]);
    if (load_fight_assets(pack, assets, stage) != 0)
        return false;
    if (!vf3_stage_heightmap_open(terrain, stage, assets[ASSET_STAGE_CLI].data,
                                  assets[ASSET_STAGE_CLI].size)) {
        fprintf(stderr, "vf3port: invalid ST%02X.CLI height map\n", (unsigned)stage);
        return false;
    }
    if (assets[ASSET_STAGE_SKY].data) {
        const loaded_asset *pages_data = &assets[ASSET_STAGE_SKY];
        const unsigned pages = stage == 1 ? 2 : 1;
        const size_t page_bytes = 2048 + 1024 * 1024 / 4;
        if (pages_data->size != pages * page_bytes) {
            fprintf(stderr, "vf3port: invalid ST%02X sky package size\n", (unsigned)stage);
            return false;
        }
        for (unsigned page = 0; page < pages; ++page) {
            sky[page] = vf3_port_load_stage_sky(renderer, pages_data->data + page * page_bytes,
                                                page_bytes);
            if (!sky[page]) {
                fprintf(stderr, "vf3port: cannot load ST%02X sky: %s\n",
                        (unsigned)stage, SDL_GetError());
                return false;
            }
        }
    }
    /* Keep overlapping scenery and arena surfaces in the same depth buffer. */
    if ((assets[ASSET_STAGE_POL].data &&
         vf3_fighter_view_init_raster(renderer, assets[ASSET_STAGE_POL].data,
                              (uint32_t)assets[ASSET_STAGE_POL].size,
                              assets[ASSET_STAGE_TEX].data, assets[ASSET_STAGE_TEX].size,
                              raster, arena) != 0) ||
        (assets[ASSET_STAGE_ENV_POL].data &&
         vf3_fighter_view_init_raster(renderer, assets[ASSET_STAGE_ENV_POL].data,
                              (uint32_t)assets[ASSET_STAGE_ENV_POL].size,
                              assets[ASSET_STAGE_ENV_TEX].data,
                              assets[ASSET_STAGE_ENV_TEX].size, raster, environment) != 0)) {
        fprintf(stderr, "vf3port: cannot build stage scene: %s\n", SDL_GetError());
        return false;
    }
    arena->preview_stage_light = stage != 0x0c;
    environment->preview_stage_light = stage != 0x0c;
    if (stage == 0x0c)
        arena->shadow_receivers = VF3_ST0C_SHADOW_RECEIVERS;
    /* Terrain borrows bytes from its source asset. */
    vf3_port_assets_release(assets, ASSET_STAGE_CLI);
    memset(assets, 0, ASSET_STAGE_CLI * sizeof assets[0]);
    return true;
}

/* The moving scenery of the stages that have any. */
typedef struct {
    vf3_st02_trains trains;
    vf3_st04_fire fire;
    vf3_st06_spray water_spray;
    vf3_camera_filter water_camera;
    bool water_spray_ready;
    vf3_st05_leaf_system st05_leaves;
    vf3_st09_flock roof_birds;
    vf3_st0f_swimmers swimmers;
    vf3_st0d_sand desert_sand;
    vf3_st0d_dust desert_dust;
} stage_effects;

static void stage_effects_init(stage_effects *fx, uint8_t stage,
    const vf3_native_fight *fight, const vf3_stage_heightmap *terrain)
{
    const uint8_t kinds[] = {fight->player.fighter_kind, fight->cpu.fighter_kind};
    fx->water_spray = (vf3_st06_spray){0};
    fx->water_spray_ready = false;
    if (stage == 2)
        vf3_stage_st02_trains_init(&fx->trains);
    if (stage == 4)
        vf3_stage_st04_fire_init(&fx->fire);
    if (stage == 5)
        vf3_stage_st05_leaf_system_init(&fx->st05_leaves, terrain, kinds);
    if (stage == 9)
        vf3_stage_st09_flock_init(&fx->roof_birds);
    if (stage == 0x0f)
        vf3_stage_st0f_swimmers_init(&fx->swimmers);
    if (stage == 0x0d) {
        /* Seed observed at the ST0D constructor on the cold Taka-Arashi Training route. */
        vf3_stage_st0d_sand_init(&fx->desert_sand, UINT32_C(0x9cfbae39));
        vf3_stage_st0d_dust_init(&fx->desert_dust, kinds);
    }
}

/* VF3_FIGHT_LOG: every motion as it starts, by its number in the game. */
static void log_fight(const vf3_port_retail *retail, uint64_t tick)
{
    for (unsigned side = 0; side < 2; ++side) {
        const vf3_retail_view *now = &retail->now[side], *before = &retail->before[side];
        if (now->motion != before->motion || now->frame < before->frame)
            fprintf(stderr, "vf3port: tick %llu side %u motion %03x (%u frames) health %d/%d\n",
                    (unsigned long long)tick, side, (unsigned)now->motion, (unsigned)now->length,
                    retail->now[0].health, retail->now[1].health);
    }
}

/* Pictures on the way to the last frame: VF3_CAPTURE_AT="60,300" adds
 * "x-60.png" and "x-300.png" to the capture "x.png". Returns the next one after `tick`. */
static uint64_t next_picture(uint64_t tick, uint64_t last)
{
    const char *list = SDL_getenv("VF3_CAPTURE_AT");
    uint64_t next = last;
    while (list && *list) {
        char *end;
        const uint64_t at = SDL_strtoull(list, &end, 10);
        if (end == list) break;
        if (at > tick && at < next) next = at;
        list = *end == ',' ? end + 1 : end;
    }
    return next;
}

static bool save_picture(SDL_Renderer *renderer, const char *path)
{
    SDL_Surface *surface = SDL_RenderReadPixels(renderer, NULL);
    const bool saved = surface && vf3_save_preview_png(surface, path);
    SDL_DestroySurface(surface);
    if (!saved) fprintf(stderr, "vf3port: cannot capture %s: %s\n", path, SDL_GetError());
    return saved;
}

/* The matches of two people. */
typedef struct {
    bool on;
    unsigned matches;      /* so far, for the stages in turn */
    uint8_t champion;      /* who won the last one; the other chooses the stage */
    uint8_t costume[2], stage;
    bool counted;          /* this match is in the records */
    unsigned over;         /* fields since it ended */
    unsigned damage[2];    /* of the combinations seen last */
} versus_play;

static void versus_record(versus_play *versus, vf3_port_records *book, const vf3_port_retail *retail,
                          const vf3_native_fight *fight)
{
    const uint8_t kinds[2] = {fight->player.fighter_kind, fight->cpu.fighter_kind};
    for (unsigned side = 0; side < 2; ++side) {
        unsigned hits, damage;
        vf3_port_retail_combination(retail, side, &hits, &damage);
        if (damage && damage != versus->damage[side])
            vf3_records_combination(&book->records, kinds[side], hits, damage);
        versus->damage[side] = damage;
    }
    if (fight->phase != VF3_NATIVE_MATCH_END || versus->counted) return;
    versus->counted = true;
    versus->over = 0;
    if (fight->player.rounds == fight->cpu.rounds) return;
    versus->champion = fight->player.rounds < fight->cpu.rounds;
    vf3_records_match(&book->records, kinds, versus->champion,
        fight->round_result == VF3_NATIVE_RESULT_RING_OUT ? VF3_RECORD_RING_OUT :
        fight->round_result == VF3_NATIVE_RESULT_TIMEOUT ? VF3_RECORD_JUDGE : VF3_RECORD_KNOCKOUT);
    vf3_port_records_keep(book);
}

static void audio_tick(vf3_port_audio *audio, const vf3_native_fight *fight,
                       const vf3_port_retail *retail)
{
    if (retail->core)
        vf3_port_audio_match_tick(audio, fight, retail->sounds, retail->sound_count);
    else
        vf3_port_audio_tick(audio, fight);
}

static bool begin_retail_match(vf3_port_retail *retail, vf3_native_fight *fight,
    const vf3_stage_heightmap *terrain, const fight_actor_assets actors[2],
    const loaded_asset *mothead, const loaded_asset *pack, int8_t rank,
    vf3_asset_pack *archive, vf3_port_audio *audio)
{
    loaded_asset bodies[2] = {{0}};
    for (unsigned side = 0; side < 2; ++side) {
        char name[16];
        snprintf(name, sizeof name, "ROB_%s.POL", title_costumes[actors[side].desc->costume].suffix);
        if (vf3_port_asset_load(archive, name, &bodies[side]) != 0)
            fprintf(stderr, "vf3port: cannot load %s\n", name);
    }
    const vf3_port_retail_match match = {
        .bodies = { { bodies[0].data, bodies[0].size }, { bodies[1].data, bodies[1].size } },
        .mothead = { mothead->data, mothead->size }, .pack = { pack->data, pack->size },
        .terrain = terrain, .rank = rank,
        .kinds = { actors[0].desc->kind, actors[1].desc->kind },
        .costumes = { actors[0].desc->costume, actors[1].desc->costume }
    };
    const bool begun = vf3_port_retail_begin(retail, &match, fight);
    vf3_port_assets_release(bodies, SDL_arraysize(bodies));
    if (begun) {
        vf3_port_sound_match(&audio->match, archive, retail->program.data, retail->program.size,
                             terrain->stage, match.kinds);
        return true;
    }
    fprintf(stderr, "vf3port: cannot start %s against %s\n", actors[0].desc->label,
            actors[1].desc->label);
    return false;
}

int main(int argc, char **argv)
{
    vf3_asset_pack pack;
    loaded_asset fight_assets[ASSET_COUNT] = {{0}};
    loaded_asset fight_motion = {0}, roster_motion = {0};
    vf3_fighter_view fight_arena = {0};
    title_costume_view fight_costumes[SDL_arraysize(preview_fighters)] = {{0}};
    title_costume_view arcade_costume_view = {0}; /* the ladder's opponent */
    vf3_port_records book = {0};
    vf3_port_stage_select stage_select = {0};
    vf3_port_movie *movie = NULL;
    title_costume_view pair_views[2] = {{0}}; /* of a training match or a bout of teams */
    fight_fighter_desc pair_descs[2] = {{0}};
    vf3_port_training practice = {0};
    vf3_fighter_view stage_environment = {0};
    vf3_st0b_platform *platform_frames = NULL;
    size_t platform_frame_count = 0, platform_frame = 0;
    vf3_st0b_platform reactive_platforms[VF3_ST0B_PLATFORM_COUNT];
    vf3_st0b_motion platform_motion;
    vf3_st0b_load platform_loads[4];
    size_t platform_load_count = 0;
    vf3_st07_glass glass = {0};
    float platform_offsets[VF3_ST0B_PLATFORM_COUNT] = {0};
    char *platform_sidecar = NULL;
    vf3_fighter_view title_arena = {0}, title_environment = {0};
    loaded_asset title_records = {0};
    vf3_title_data opening = {0};
    title_cast cast = {0};
    vf3_stage_camera title_camera = {0};
    vf3_fighter_raster fighter_raster = {0};
    SDL_Window *window = NULL;
    SDL_Renderer *renderer = NULL;
    SDL_Texture *stage_sky[2] = {NULL};
    SDL_Texture *title_sky[2] = {NULL};
    SDL_Texture *hud = NULL;
    SDL_Texture *hud_font = NULL;
    vf3_port_settings settings = {0};
    SDL_Texture *letters = NULL;
    vf3_port_movelist movelist = {0};
    SDL_Texture *title_credits = NULL;
    vf3_port_sprites title_sprites = {0};
    vf3_port_title_card title_card = {0};
    vf3_port_menu menu = {0};
    vf3_port_select select = {0};
    vf3_port_audio audio = {0};
    vf3_native_fight fight;
    vf3_port_moves moves = {0};
    vf3_native_pose_workspace *pose_workspace = NULL;
    FILE *trace = NULL, *physics_trace = NULL, *physics_input = NULL;
    int result = 1;
    void *retail_cpu_image = NULL; /* 1ST_READ.BIN, for the retail CPU AI */
    /* 1ST_READ.BIN for the retail catch test; not in the asset pack. */
    void *throw_image = NULL;
    size_t throw_image_size = 0;
    recorded_catch catches[2];
    recorded_combo combos[2];
    recorded_dashes dashes[2];
    const uint8_t *catch_data = NULL;
    uint8_t catch_kinds[2] = {0};
    vf3_retail_cpu retail_cpu;
    vf3_fight_push body_push = {0};
    vf3_port_retail retail = {0};
    uint32_t retail_cpu_input = 0;

    const char *assets = NULL, *capture = NULL, *trace_path = NULL;
    const char *physics_path = NULL, *physics_input_path = NULL, *moves_path = NULL;
    const char *platform_path = NULL;
    uint64_t frame_limit = 0, title_field = UINT64_MAX;
    uint8_t stage = 0;
    bool title = false, platform_response = false;
    unsigned hitstop_hit = 0, hitstop_block = 0;
    if (!vf3_port_parse_options(argc, argv, &assets, &capture, &trace_path, &physics_path, &physics_input_path,
                       &moves_path, &platform_path, &frame_limit, &title_field,
                       &stage, &title, &platform_response, &hitstop_hit, &hitstop_block)) {
        fprintf(stderr, "Usage: vf3port [archive.vfa] [--stage ST01|ST02|ST04-ST09|ST0B-ST0F] "
                        "[--title] [--frames N [--capture image.png] [--physics-input masks.txt]] "
                        "[--camera-trace output.csv] [--preview-moves file] [--platform-replay file] "
                        "[--platform-response-preview] "
                        "[--preview-hitstop-hit N] [--preview-hitstop-block N]\n"
                        "       vf3port [archive.vfa] --frames N [--physics-trace output.csv] [--physics-input masks.txt]\n"
                        "       vf3port [archive.vfa] --title-field N --capture image.png\n");
        return 1;
    }
    const bool title_capture = title_field != UINT64_MAX;
    const bool title_pose_trace = SDL_getenv("VF3_TITLE_POSE_TRACE") != NULL;
    if (title_capture)
        frame_limit = title_field;
    title = title || !frame_limit || title_capture;
    if (!stage)
        stage = title && !title_capture && !moves_path ? 0x09 : 0x01;
    if (!assets) assets = vf3_port_default_asset_path();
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
    const bool use_gpu_raster = !SDL_getenv("VF3_CPU_RASTER") &&
                                !SDL_getenv("VF3_RASTER_DUMP");
#ifdef _WIN32
    const char *render_driver = SDL_GetHint(SDL_HINT_RENDER_DRIVER);
    const char *video_driver = SDL_GetCurrentVideoDriver();
    /* The compute rasterizer needs SDL's D3D11 device. Respect an explicit
     * renderer choice and let SDL select a fallback if D3D11 is unavailable. */
    if (use_gpu_raster && (!render_driver || !*render_driver) &&
        video_driver && SDL_strcmp(video_driver, "windows") == 0)
        renderer = SDL_CreateRenderer(window, "direct3d11");
#endif
    if (!renderer)
        renderer = SDL_CreateRenderer(window, NULL);
    if (!renderer) {
        fprintf(stderr, "vf3port: renderer creation failed: %s\n", SDL_GetError());
        goto done_sdl;
    }
    /* A game at the keyboard, as opposed to a scripted --frames run. */
    const bool interactive = !frame_limit && !title_capture;
    if (interactive) {
        const int opening = vf3_port_play_opening_logo(renderer, &pack);
        if (opening) {
            if (opening < 0)
                fprintf(stderr, "vf3port: cannot present CP_LOGO.BIN: %s\n", SDL_GetError());
            else
                result = 0;
            goto done_sdl;
        }
    }
    vf3_port_audio_init(&audio, &pack);
    vf3_stage_heightmap terrain;
    pose_workspace = vf3_native_pose_workspace_create();
    if (!pose_workspace) {
        fprintf(stderr, "vf3port: cannot allocate pose workspace\n");
        goto done_sdl;
    }
    char motion_name[VF3_PORT_MOTION_PAIR_NAME_SIZE];
    MtFile motions;
    vf3_native_motion_bank motion_banks[2], roster_banks[2];
    fight_actor_assets fight_actors[2];
    vf3_native_motion_player motion_players[2] = {{0}};
    uint16_t gaze[2][2][2] = {{{0}}};
    unsigned round_tick = 0;
    if (!vf3_port_motion_pair_load(&pack, preview_fighters[0].motion_code,
            preview_fighters[1].motion_code, motion_name, &fight_motion)) {
        fprintf(stderr, "vf3port: %s\n", SDL_GetError());
        goto done_sdl;
    }
    if (fight_motion.size > UINT32_MAX ||
        mt_parse(fight_motion.data, (uint32_t)fight_motion.size, &motions) != 0) {
        fprintf(stderr, "vf3port: invalid motion package %s\n", motion_name);
        goto done_sdl;
    }
    const int mothead = vf3_port_asset_load(&pack, "MOTHEAD.BIN", &fight_assets[ASSET_FIGHT_MOTHEAD]);
    if (mothead == -2) {
        fprintf(stderr, "vf3port: cannot load fighter motion events from MOTHEAD.BIN\n");
        goto done_sdl;
    }
    for (unsigned actor = 0; actor < SDL_arraysize(motion_banks); ++actor) {
        const unsigned kind = preview_fighters[actor].kind;
        if (vf3_native_motion_bank_load(&motion_banks[actor], &motions, (uint8_t)kind) != 0) {
            fprintf(stderr, "vf3port: cannot load fighter %u clips from %s\n", kind, motion_name);
            goto done_sdl;
        }
        if (mothead == 0 && vf3_native_motion_bank_load_events(&motion_banks[actor],
                fight_assets[ASSET_FIGHT_MOTHEAD].data, fight_assets[ASSET_FIGHT_MOTHEAD].size) != 0) {
            fprintf(stderr, "vf3port: cannot read fighter %u strike records from MOTHEAD.BIN\n", kind);
            goto done_sdl;
        }
    }
    SDL_SetRenderTextureAddressMode(renderer, SDL_TEXTURE_ADDRESS_WRAP,
                                    SDL_TEXTURE_ADDRESS_WRAP);
    if (vf3_fighter_raster_init(renderer, WIDTH, HEIGHT, &fighter_raster) != 0) {
        fprintf(stderr, "vf3port: cannot initialize the scene rasterizer: %s\n", SDL_GetError());
        goto done_sdl;
    }
    const bool gpu_raster = use_gpu_raster && vf3_fighter_raster_enable_gpu(renderer, &fighter_raster);
    if (!load_stage_scene(renderer, &pack, &fighter_raster, stage, fight_assets, &terrain,
                          stage_sky, &fight_arena, &stage_environment))
        goto done_sdl;
    if (stage == 0x0b && !platform_path &&
        SDL_asprintf(&platform_sidecar, "%s.st0b-platforms", assets) >= 0) {
        SDL_PathInfo info;
        if (SDL_GetPathInfo(platform_sidecar, &info) && info.type == SDL_PATHTYPE_FILE)
            platform_path = platform_sidecar;
    }
    if (platform_path) {
        platform_frame_count = vf3_port_load_platform_replay(platform_path, &platform_frames);
        if (!platform_frame_count) {
            fprintf(stderr, "vf3port: invalid platform replay %s\n", platform_path);
            goto done_sdl;
        }
        terrain.platforms = platform_frames;
        if (platform_response)
            fprintf(stderr, "vf3port: ST0B response preview uses the first platform sample as its rest pose\n");
        else
            fprintf(stderr, "vf3port: ST0B preview loaded %zu platform samples\n", platform_frame_count);
    } else if (stage == 0x0b) {
        vf3_st0b_motion_init(&platform_motion);
        terrain.platforms = platform_motion.platforms;
        fprintf(stderr, "vf3port: ST0B %s\n",
                platform_response ? "response preview starts from the retail placements" :
                                    "uses the retail wave and buoyancy update");
    }
    hud = vf3_port_hud_load(renderer, fight_assets[ASSET_HUD].data, fight_assets[ASSET_HUD].size, false);
    hud_font = vf3_port_hud_load(renderer, fight_assets[ASSET_HUD_FONT].data,
                                 fight_assets[ASSET_HUD_FONT].size, true);
    letters = vf3_port_letters_load(renderer, fight_assets[ASSET_HUD_FONT].data,
                                    fight_assets[ASSET_HUD_FONT].size);
    if (!hud || !hud_font || !letters) {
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
        const int loaded = vf3_port_asset_load(&pack, VF3_TITLE_ASSET_NAME, &title_records);
        if (loaded != -1 && (loaded != 0 ||
            !vf3_title_data_open(title_records.data, title_records.size, &opening) ||
            !vf3_title_sample_camera(&opening, 0, 1, &title_camera))) {
            fprintf(stderr, "vf3port: cannot read opening camera records\n");
            goto done_sdl;
        }
        if (opening.pair_count &&
            (!vf3_title_load_travel(assets, &opening, &cast) ||
             !vf3_title_load_head_parts(assets, &cast.head_parts) ||
             !vf3_title_load_cloth_track(assets, &cast.cloth_parts) ||
             !vf3_title_load_shadows(assets, &cast.shadows) ||
             !vf3_title_load_cast(renderer, &pack, &fighter_raster, &opening, &cast))) {
            fprintf(stderr, "vf3port: cannot load the opening cast: %s\n", SDL_GetError());
            goto done_sdl;
        }
        if ((!title_capture || opening.pair_count) &&
            !vf3_port_title_card_load(&title_card, renderer, &pack)) {
            fprintf(stderr, "vf3port: cannot load CP_TITL.BIN: %s\n", SDL_GetError());
            goto done_sdl;
        }
        if (opening.pair_count && stage != 0x0c &&
            !vf3_port_load_title_stage(renderer, &pack, &fighter_raster,
                              &title_arena, &title_environment, &title_sky[0])) {
            fprintf(stderr, "vf3port: cannot load the opening arena ST0C: %s\n", SDL_GetError());
            goto done_sdl;
        }
    }
    uint32_t loaded_kinds = 0;
    for (unsigned slot = 0; slot < SDL_arraysize(preview_fighters); ++slot) {
        if (moves_path && slot >= PREVIEW_PAI)
            break;
        const fight_fighter_desc *desc = &preview_fighters[slot];
        if (!vf3_port_costume_load(renderer, &pack, &fighter_raster, desc->costume,
                                  (0x0fu << 4) | (1u << 14), true, &fight_costumes[slot])) {
            fprintf(stderr, "vf3port: cannot load fighter %u costume %u: %s\n",
                    (unsigned)desc->kind, (unsigned)desc->costume, SDL_GetError());
            if (slot < PREVIEW_PAI)
                goto done_sdl;
            continue;
        }
        loaded_kinds |= UINT32_C(1) << desc->kind;
    }
    uint32_t available_kinds = loaded_kinds;
    for (unsigned slot = 0; !moves_path && slot < SDL_arraysize(preview_fighters); ++slot) {
        if (!(loaded_kinds & (UINT32_C(1) << preview_fighters[normal_opponent(slot)].kind)))
            available_kinds &= ~(UINT32_C(1) << preview_fighters[slot].kind);
    }
    if (!SDL_SetRenderLogicalPresentation(renderer, WIDTH, HEIGHT,
                                          SDL_LOGICAL_PRESENTATION_LETTERBOX))
        fprintf(stderr, "vf3port: logical presentation unavailable: %s\n", SDL_GetError());
    vf3_port_input_open();
    vf3_native_fight_init(&fight);
    if (moves_path && !vf3_port_moves_load(&moves, &fight, &motions, &motion_banks[0], moves_path))
        goto done_sdl;
    fight.preview_hitstop_hit_ticks = hitstop_hit;
    fight.preview_hitstop_block_ticks = hitstop_block;
    if (mothead == 0) {
        fight.health_limit = RETAIL_ROUND_HEALTH;
        fight.player.health = fight.cpu.health = fight.health_limit;
    }
    bind_fight_actor(&fight_actors[0], &fight.player, &preview_fighters[0], &motion_banks[0],
                     &fight_costumes[0]);
    bind_fight_actor(&fight_actors[1], &fight.cpu, &preview_fighters[1], &motion_banks[1],
                     &fight_costumes[1]);
    fight_contact_pose contact = {&terrain, pose_workspace, fight_actors,
                                  motion_players, &fight.player, false};
    vf3_retail_motion retail_motions[2];
    MtFile fight_motions = motions; /* the package of the current matchup */
    for (unsigned i = 0; i < 2; ++i)
        vf3_retail_motion_init(&retail_motions[i], fight_assets[ASSET_FIGHT_MOTHEAD].data,
            mothead == 0 ? fight_assets[ASSET_FIGHT_MOTHEAD].size : 0, &fight_motions, i);
    fight.step_distance = fight_step_distance;
    fight.step_distance_context = &contact;
    fight.attack_travel = fight_attack_travel;
    fight.attack_travel_context = &contact;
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
    float st05_anchors[2][3][3] = {{{0}}};
    if (!opening.pair_count) {
        if (vf3_native_motion_player_step(&motion_players[0], fight_actors[0].bank, &fight.player) != 0 ||
            vf3_native_motion_player_step(&motion_players[1], fight_actors[1].bank, &fight.cpu) != 0 ||
            update_fight_camera_and_gaze(&camera, &terrain, pose_workspace,
                                         motion_players, &fight, fight_actors, gaze, true,
                                         stage == 0x0b && !platform_frames && !platform_response ?
                                             platform_loads : NULL, &platform_load_count, NULL,
                                         stage == 5 ? st05_anchors : NULL) != 0) {
            fprintf(stderr, "vf3port: cannot initialize fighter animation and camera anchors\n");
            goto done_sdl;
        }
    }
    audio_tick(&audio, &fight, &retail);
    const uint64_t opening_music_frames = title && opening.pair_count && !title_capture
        ? vf3_port_audio_opening_duration(&audio) : 0;
    if (opening_music_frames)
        fprintf(stderr, "vf3port: opening sync preview, soundtrack %.3f s\n",
                (double)opening_music_frames / VF3_PORT_AUDIO_RATE);
    vf3_stage_camera previous_camera = camera;
    const char *retail_cpu_path = SDL_getenv("VF3_RETAIL_CPU");
    const bool retail_cpu_named = retail_cpu_path && *retail_cpu_path;
    char image_buffer[1024];
    const char *image_path = retail_cpu_named ? retail_cpu_path
        : repository_file("extract/gamedata/1ST_READ.BIN", image_buffer, sizeof image_buffer);
    if (mothead == 0)
        throw_image = SDL_LoadFile(image_path, &throw_image_size);
    /* The game's own fight, unless a trace or a hand-made move file asks for
     * the preview. */
    if (throw_image && !moves_path && !physics_path && !hitstop_hit && !hitstop_block &&
        !platform_response && !retail_cpu_named && !SDL_getenv("VF3_PREVIEW_FIGHT") &&
        !vf3_port_retail_open(&retail, throw_image, throw_image_size)) {
        fprintf(stderr, "vf3port: cannot allocate the fight\n");
        goto done_sdl;
    }
    if (retail.core) {
        fight.health_limit = VF3_RETAIL_HEALTH;
        fight.player.health = fight.cpu.health = fight.health_limit;
    } else if (!throw_image) {
        fprintf(stderr, "vf3port: no %s, the fight is a preview\n", image_path);
    }
    /* In the game the opponent is the retail CPU AI.  Scripted runs keep the
     * preview CPU unless the variable names it. */
    if (!retail.core && (retail_cpu_named || (interactive && !moves_path))) {
        size_t image_size = 0;
        retail_cpu_image = SDL_LoadFile(image_path, &image_size);
        if (retail_cpu_image) {
            vf3_retail_cpu_init(&retail_cpu, retail_cpu_image, image_size);
            fprintf(stderr, "vf3port: the opponent uses the retail CPU AI (experimental)\n");
        } else if (retail_cpu_named) {
            fprintf(stderr, "vf3port: cannot load %s: %s\n", image_path, SDL_GetError());
            goto done_sdl;
        } else {
            fprintf(stderr, "vf3port: no %s, the opponent is the preview CPU\n", image_path);
        }
    }
    if (retail.core && fight.phase != VF3_NATIVE_TITLE &&
        !begin_retail_match(&retail, &fight, &terrain, fight_actors, &fight_assets[ASSET_FIGHT_MOTHEAD],
                            &fight_motion, 1, &pack, &audio))
        goto done_sdl;
    if (physics_input_path && !(physics_input = fopen(physics_input_path, "r"))) {
        fprintf(stderr, "vf3port: cannot open physics input %s\n", physics_input_path);
        goto done_sdl;
    }
    if (physics_path) {
        physics_trace = fopen(physics_path, "w");
        if (!physics_trace || fputs("tick,actor,stage,input,pose_kind,identity,x,y,z,pose_y,motion,pose_frame,"
                                    "health,facing,guarding,action,action_frame,contact,blocked,phase,result,ring_out,"
                                    "effective_x,effective_y,effective_z,face_slot,"
                                    "eye0_y,eye0_z,eye1_y,eye1_z,motion_frame,"
                                    "actor_input,actor_input_driven,counter,damage,round,timer_frames,"
                                    "hitstop,hitstop_remaining,escaped,move_started,contact_move,contact_window,"
                                    "throw_damage_taken,platform_sample,glass_mask,broken_glass_mask\n",
                                    physics_trace) == EOF ||
            (!title && !write_physics_tick(physics_trace, 0, stage, 0, NULL, &fight, &terrain,
                                           pose_workspace, motion_players, fight_actors, round_tick, gaze,
                                           platform_frame, &glass))) {
            fprintf(stderr, "vf3port: cannot initialize physics trace %s\n", physics_path);
            goto done_sdl;
        }
    }
    if (trace_path) {
        trace = fopen(trace_path, "w");
        if (!trace || fputs("tick,present_ms,eye_x,eye_y,eye_z,yaw,pitch,lens,"
                            "update_ms,draw_ms,stage_ms,sdl_present_ms,opening_tick,opening_pair,opening_sample,"
                            "opening_field,opening_audio_frame,opening_card\n",
                            trace) == EOF) {
            fprintf(stderr, "vf3port: cannot write camera trace %s\n", trace_path);
            goto done_sdl;
        }
        const SDL_DisplayMode *mode = SDL_GetCurrentDisplayMode(SDL_GetDisplayForWindow(window));
        int vsync = 0;
        SDL_GetRenderVSync(renderer, &vsync);
        fprintf(stderr, "vf3port: renderer=%s vsync=%d display_hz=%.3f raster=%s\n",
                SDL_GetRendererName(renderer), vsync, mode ? mode->refresh_rate : 0.0f,
                gpu_raster ? "gpu" : "cpu");
    }
    const bool fight_log = SDL_getenv("VF3_FIGHT_LOG") != NULL;
    const uint64_t clock_frequency = SDL_GetPerformanceFrequency();
    if (!clock_frequency) {
        fprintf(stderr, "vf3port: SDL performance clock is unavailable\n");
        goto done_sdl;
    }
    uint64_t previous_counter = SDL_GetPerformanceCounter();
    const uint64_t first_counter = previous_counter;
    uint64_t tick_accumulator = 0;
    bool first_gpu_frame = gpu_raster;
    uint64_t fight_ticks = title_capture ? title_field : 0;
    uint64_t picture = capture && frame_limit ? next_picture(0, frame_limit) : frame_limit;
    uint64_t opening_ticks = fight_ticks;
    float title_wall_alpha[2] = {1.0f, 1.0f};
    float fight_wall_alpha[2] = {1.0f, 1.0f};
    uint64_t animated_stage_fields = 0;
    static stage_effects fx;
    stage_effects_init(&fx, stage, &fight, &terrain);
    /* Normal Mode: the retail ladder.  VF3_ARCADE names the fight a test run
     * starts on, VF3_ARCADE_SEED the draw. */
    const char *arcade_env = SDL_getenv("VF3_ARCADE");
    const char *seed_env = SDL_getenv("VF3_ARCADE_SEED");
    const unsigned arcade_first = arcade_env ? (unsigned)SDL_strtoul(arcade_env, NULL, 0) : 0;
    const bool arcade_wanted = (interactive || arcade_env) && !moves_path && title;
    vf3_arcade_run arcade = {0};
    uint32_t arcade_seed = 0;
    unsigned arcade_slot = 0;
    vf3_team_choice team_choice[2] = {{0}};
    versus_play versus = {0};
    uint64_t movie_fields = 0;
    double movie_offset = 0;
    vf3_team team = {0};        /* its size is 0 outside Team Battle */
    uint8_t team_stage = 0;
    bool team_bout = false;     /* the next pair of the same match */
    bool practice_restarts = false; /* the level was changed behind START */
    bool fight_request = false; /* a match to set up before the next picture */
    vf3_arcade_screen shown_screen = VF3_ARCADE_OFF;
    fight_fighter_desc arcade_cpu_desc = {0};
    const uint8_t versus_stage = stage;
    vf3_port_settings_init(&settings, interactive);
    vf3_port_records_init(&book, interactive);
    const uint32_t versus_round_frames = fight.round_time_frames;
    const uint8_t versus_rounds = fight.rounds_to_win;
    uint64_t title_wall_tick = 0;
    vf3_native_fighter previous_player = fight.player;
    vf3_native_fighter previous_cpu = fight.cpu;
    uint32_t pending_edges[2] = {0};
    uint32_t previous_inputs[2] = {0};
    uint32_t launch_buttons = 0, launch_second = 0;
    const uint32_t edge_mask = VF3_NATIVE_PUNCH | VF3_NATIVE_KICK |
                               VF3_NATIVE_THROW | VF3_NATIVE_ESCAPE | VF3_NATIVE_START | VF3_NATIVE_REMATCH;
    const uint32_t directions = VF3_NATIVE_MOVE_FWD | VF3_NATIVE_MOVE_BACK |
                                VF3_NATIVE_MOVE_LEFT | VF3_NATIVE_MOVE_RIGHT;
    int running = 1;
    while (running) {
        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_EVENT_QUIT ||
                (event.type == SDL_EVENT_KEY_DOWN && event.key.scancode == SDL_SCANCODE_ESCAPE))
                running = 0;
            else vf3_port_input_event(&event);
        }
        if (!running) break;
        uint32_t inputs[2];
        vf3_port_input_read(inputs);
        const uint32_t sampled_edges = title && fight.phase == VF3_NATIVE_TITLE
            ? edge_mask | directions : edge_mask;
        for (unsigned i = 0; i < 2; ++i) pending_edges[i] |= inputs[i] & sampled_edges;
        const uint64_t now = SDL_GetPerformanceCounter();
        uint64_t elapsed = first_gpu_frame ? 0 : now - previous_counter;
        previous_counter = now;
        /* A debugger pause or window switch should not force the fight to
         * simulate minutes of unseen frames when the window resumes. */
        const uint64_t max_elapsed = clock_frequency / MAX_FRAME_LAG_DIVISOR;
        if (elapsed > max_elapsed)
            elapsed = max_elapsed;
        tick_accumulator += elapsed * FPS;
        while (!title_capture && tick_accumulator >= clock_frequency &&
               (!frame_limit || fight_ticks < picture)) {
            uint32_t tick_input = inputs[0] | pending_edges[0];
            uint32_t opponent_input = inputs[1] | pending_edges[1];
            bool has_opponent_input = false;
            if (physics_input) {
                if (!read_physics_input(physics_input, &tick_input, &opponent_input,
                                        &has_opponent_input)) {
                    fprintf(stderr, "vf3port: invalid physics input at tick %llu\n",
                            (unsigned long long)fight_ticks + 1);
                    goto done_sdl;
                }
            }
            SDL_zeroa(pending_edges);
            const uint32_t held_before = previous_inputs[0], second_before = previous_inputs[1];
            uint32_t pressed = tick_input & ~held_before, second_pressed = opponent_input & ~second_before;
            previous_inputs[0] = tick_input;
            previous_inputs[1] = opponent_input;
            if (!versus.on) {
                /* One person: every device is theirs. */
                if (!has_opponent_input || fight.phase == VF3_NATIVE_TITLE) {
                    pressed = (tick_input | opponent_input) & ~(held_before | second_before);
                    tick_input |= opponent_input;
                }
                second_pressed = 0;
            }
            launch_buttons &= tick_input;
            tick_input &= ~launch_buttons;
            launch_second &= opponent_input;
            opponent_input &= ~launch_second;
            if (movie) {
                const double heard = interactive ? vf3_port_movie_heard(movie) : -1;
                const double by_field = (double)++movie_fields / FPS;
                if (heard >= 0) movie_offset = heard - by_field;
                if ((pressed & (VF3_NATIVE_PUNCH | VF3_NATIVE_KICK | VF3_NATIVE_START)) ||
                    !vf3_port_movie_step(movie, by_field + movie_offset)) {
                    vf3_port_movie_close(movie);
                    movie = NULL;
                    audio.title_music = false; /* from the beginning again */
                }
                ++fight_ticks;
                tick_accumulator -= clock_frequency;
                continue;
            }
            if (movelist.open) {
                vf3_port_movelist_step(&movelist, tick_input, pressed);
                if (!movelist.open) launch_buttons = tick_input;
                ++fight_ticks;
                tick_accumulator -= clock_frequency;
                continue;
            }
            if ((pressed & VF3_NATIVE_MOVE_LIST) && retail.core && fight.phase != VF3_NATIVE_TITLE &&
                (arcade.screen == VF3_ARCADE_OFF || arcade.screen == VF3_ARCADE_FIGHTING)) {
                movelist.program = retail.program.data;
                movelist.program_size = retail.program.size;
                movelist.mothead = fight_assets[ASSET_FIGHT_MOTHEAD].data;
                movelist.mothead_size = fight_assets[ASSET_FIGHT_MOTHEAD].size;
                vf3_port_movelist_open(&movelist, fight.player.fighter_kind);
            }
            bool to_menu = false;
            if (practice.on && fight.phase != VF3_NATIVE_TITLE) {
                const uint32_t edges = pressed;
                ++practice.fields;
                /* Nothing here ends or restarts the match. */
                tick_input &= ~(uint32_t)(VF3_NATIVE_START | VF3_NATIVE_REMATCH);
                if (practice.paused) {
                    practice_restarts |= vf3_training_change(&practice.training, edges);
                    if (edges & VF3_NATIVE_START) {
                        practice.paused = false;
                        vf3_port_retail_drill(&retail, practice_restarts);
                    } else if (edges & (VF3_NATIVE_KICK | VF3_NATIVE_GUARD)) {
                        fight.phase = VF3_NATIVE_TITLE;
                        fight.round_started = 0;
                        fight.round_time_frames = versus_round_frames;
                        fight.rounds_to_win = versus_rounds;
                        retail.training = NULL;
                        practice.on = practice.paused = false;
                        opening_ticks = 0;
                        if (edges & VF3_NATIVE_KICK) {
                            menu = (vf3_port_menu){.mode = VF3_PORT_TRAINING, .active = true};
                            SDL_SetWindowTitle(window, "VF3tb Native C Port | Main Menu");
                        } else if (!vf3_port_training_open(&practice, renderer, &pack)) {
                            fprintf(stderr, "vf3port: cannot open training: %s\n", SDL_GetError());
                            goto done_sdl;
                        }
                        audio_tick(&audio, &fight, &retail);
                    }
                    launch_buttons = tick_input;
                    ++fight_ticks;
                    tick_accumulator -= clock_frequency;
                    continue;
                }
                if (edges & VF3_NATIVE_START) {
                    practice.paused = true;
                    practice_restarts = false;
                    practice.training.line = VF3_TRAIN_COMMANDS;
                    ++fight_ticks;
                    tick_accumulator -= clock_frequency;
                    continue;
                }
            }
            if (arcade.screen != VF3_ARCADE_OFF) {
                if (arcade.screen == VF3_ARCADE_CONTINUE && (pressed & VF3_NATIVE_KICK)) {
                    to_menu = true;
                } else {
                    const vf3_arcade_action action = vf3_arcade_run_step(&arcade,
                        fight.phase == VF3_NATIVE_MATCH_END,
                        fight.player.rounds > fight.cpu.rounds,
                        (pressed & (VF3_NATIVE_START | VF3_NATIVE_PUNCH)) != 0);
                    if (arcade.screen != shown_screen) {
                        static const char *const screens[] = {"off", "fighting", "you win",
                            "continue", "game over", "ending"};
                        fprintf(stderr, "vf3port: field %llu, fight %u: %s\n",
                                (unsigned long long)fight_ticks, arcade.fight,
                                screens[arcade.screen]);
                        shown_screen = arcade.screen;
                        if (arcade.screen == VF3_ARCADE_ENDED && arcade.won && !book.records.ending) {
                            book.records.ending = true;
                            vf3_port_records_keep(&book);
                        }
                    }
                    if (action == VF3_ARCADE_LOAD_FIGHT) {
                        launch_buttons = tick_input & (VF3_NATIVE_START | VF3_NATIVE_PUNCH);
                        fight_request = true;
                        ++fight_ticks;
                        tick_accumulator -= clock_frequency;
                        break;
                    }
                    to_menu = action == VF3_ARCADE_LEAVE;
                }
                /* The run decides how a match leads on. */
                uint32_t held = VF3_NATIVE_REMATCH;
                if (fight.phase == VF3_NATIVE_MATCH_END)
                    held |= VF3_NATIVE_START;
                tick_input &= ~held;
                pressed &= ~held;
            } else if (versus.on && fight.phase != VF3_NATIVE_TITLE) {
                enum { AFTER_MATCH = 300, SHOWN = 60 };
                const uint32_t either = pressed | second_pressed;
                const bool over = fight.phase == VF3_NATIVE_MATCH_END;
                if (over) ++versus.over;
                /* The blows of the last round are not an answer yet. */
                const bool shown = over && versus.over >= SHOWN;
                to_menu = shown && (either & VF3_NATIVE_KICK);
                if (shown && !to_menu && (versus.over >= AFTER_MATCH ||
                                         (either & (VF3_NATIVE_START | VF3_NATIVE_PUNCH)))) {
                    /* Both choose again. */
                    const bool teams = team.size != 0;
                    retail.team = false;
                    team.size = 0;
                    fight.phase = VF3_NATIVE_TITLE;
                    fight.round_started = 0;
                    for (unsigned i = 0; teams && i < 2; ++i)
                        vf3_team_open(&team_choice[i], settings.settings.value[VF3_SET_MATCH_POINT]);
                    vf3_port_select_open(&select, 2, teams ? team_choice : NULL);
                    SDL_SetWindowTitle(window, "VF3tb Native C Port | Character Select");
                    audio_tick(&audio, &fight, &retail);
                    ++fight_ticks;
                    tick_accumulator -= clock_frequency;
                    continue;
                }
                /* START pauses on the console; nothing here restarts a match. */
                tick_input &= ~(uint32_t)(VF3_NATIVE_START | VF3_NATIVE_REMATCH);
                opponent_input &= ~(uint32_t)(VF3_NATIVE_START | VF3_NATIVE_REMATCH);
            } else {
                to_menu = title && fight.phase == VF3_NATIVE_MATCH_END &&
                          (pressed & VF3_NATIVE_KICK);
            }
            if (to_menu) {
                const vf3_port_mode mode = versus.on ? (team.size ? VF3_PORT_VS_TEAM : VF3_PORT_VS_NORMAL)
                                                     : team.size ? VF3_PORT_TEAM_BATTLE : VF3_PORT_NORMAL;
                arcade.screen = VF3_ARCADE_OFF;
                versus.on = false;
                retail.team = false;
                team.size = 0;
                fight.phase = VF3_NATIVE_TITLE;
                fight.round_started = 0;
                fight.round_time_frames = versus_round_frames;
                fight.rounds_to_win = versus_rounds;
                menu = (vf3_port_menu){.mode = mode, .active = true};
                opening_ticks = 0;
                SDL_SetWindowTitle(window, "VF3tb Native C Port | Main Menu");
                audio_tick(&audio, &fight, &retail);
                ++fight_ticks;
                tick_accumulator -= clock_frequency;
                continue;
            }
            previous_player = fight.player;
            previous_cpu = fight.cpu;
            previous_camera = camera;
            if (throw_image && !retail.core && fight.phase == VF3_NATIVE_FIGHT) {
                vf3_native_fighter *fighters[2] = {&fight.player, &fight.cpu};
                for (unsigned i = 0; i < 2; ++i) {
                    if (!moves_path && (catch_data != fight_motions.data ||
                            (fighters[i]->fighter_kind == PAI_COMBO_KIND) !=
                            (fighters[i]->preview_commands == combos[i].commands)))
                        bind_recorded_combo(&combos[i], fighters[i], &fight_motions,
                                            &fight_assets[ASSET_FIGHT_MOTHEAD]);
                    if (catch_data == fight_motions.data &&
                        catch_kinds[i] == fighters[i]->fighter_kind &&
                        fighters[i]->standing_catch)
                        continue;
                    bind_recorded_catch(&catches[i], fighters[i], &fight_motions);
                    bind_recorded_dashes(&dashes[i], fighters[i], &fight_motions);
                    catch_kinds[i] = fighters[i]->fighter_kind;
                }
                catch_data = fight_motions.data;
                vf3_retail_throw_range(throw_image, throw_image_size, &fight, retail_motions);
                fight.retail_push = 1;
            }
            const bool was_title = fight.phase == VF3_NATIVE_TITLE;
            if (stage == 0x0b && !platform_response && fight.phase == VF3_NATIVE_FIGHT &&
                !fight.hitstop_remaining) {
                if (!platform_frames) {
                    vf3_st0b_motion_step(&platform_motion, platform_loads, platform_load_count);
                    ++platform_frame;
                } else if (platform_frame + 1 < platform_frame_count) {
                    ++platform_frame;
                    terrain.platforms = platform_frames + platform_frame * VF3_ST0B_PLATFORM_COUNT;
                }
            }
            contact.failed = false;
            if (was_title) {
                if (select.active) {
                    uint8_t kinds[2] = {0};
                    const bool teams = select.sides[0].team != NULL;
                    const bool chosen = vf3_port_select_step(&select,
                        (const uint32_t[]){pressed, second_pressed}, available_kinds, kinds);
                    if (chosen && versus.on) {
                        team.size = teams ? team_choice[0].size : 0;
                        for (unsigned i = 0; i < 2; ++i) {
                            /* 0x0C0C2F3C: without teams the second player wears the other suit. */
                            versus.costume[i] = (uint8_t)(kinds[i] + (i ? VF3_TEAM_OTHER_SUIT : 0));
                            for (unsigned n = 0; n < team.size; ++n)
                                team.costume[i][n] = team_choice[i].costume[n];
                            if (teams) kinds[i] = team.costume[i][0] % VF3_TEAM_OTHER_SUIT;
                        }
                        launch_buttons = tick_input & (VF3_NATIVE_START | VF3_NATIVE_PUNCH);
                        launch_second = opponent_input & (VF3_NATIVE_START | VF3_NATIVE_PUNCH);
                        versus.stage = vf3_port_stage_in_turn(versus.matches);
                        if (settings.settings.value[VF3_SET_STAGE_SELECT] == 0) {
                            if (!vf3_port_stage_select_open(&stage_select, renderer, &pack, kinds,
                                                            versus.champion ^ 1u)) {
                                fprintf(stderr, "vf3port: cannot open stage selection: %s\n", SDL_GetError());
                                goto done_sdl;
                            }
                            SDL_SetWindowTitle(window, "VF3tb Native C Port | Stage Select");
                        } else {
                            fight_request = true;
                            ++fight_ticks;
                            tick_accumulator -= clock_frequency;
                            break;
                        }
                    } else if (chosen) {
                        unsigned slot = 0;
                        while (preview_fighters[slot].kind != (teams ? 0 : kinds[0]))
                            ++slot;
                        arcade_slot = slot;
                        if (arcade_wanted) {
                            const uint32_t seed = seed_env ?
                                (uint32_t)SDL_strtoul(seed_env, NULL, 0) :
                                (uint32_t)SDL_GetPerformanceCounter();
                            vf3_arcade_run_start(&arcade, seed);
                            if (arcade_first > 1 && arcade_first <= VF3_ARCADE_FIGHTS)
                                arcade.fight = arcade_first;
                            arcade_seed = seed;
                        }
                        team.size = 0;
                        if (teams) vf3_team_begin(&team, &team_choice[0], &arcade_seed);
                        launch_buttons = tick_input & (VF3_NATIVE_START | VF3_NATIVE_PUNCH);
                        fight_request = true;
                        ++fight_ticks;
                        tick_accumulator -= clock_frequency;
                        break;
                    } else if (!select.active) {
                        versus.on = false;
                        menu.active = true;
                        SDL_SetWindowTitle(window, "VF3tb Native C Port | Main Menu");
                    }
                } else if (stage_select.active) {
                    const uint8_t picked = vf3_port_stage_select_step(&stage_select,
                        stage_select.chooser ? second_pressed : pressed);
                    if (picked) {
                        versus.stage = picked;
                        launch_buttons = tick_input & (VF3_NATIVE_START | VF3_NATIVE_PUNCH | VF3_NATIVE_KICK);
                        launch_second = opponent_input & (VF3_NATIVE_START | VF3_NATIVE_PUNCH | VF3_NATIVE_KICK);
                        fight_request = true;
                        ++fight_ticks;
                        tick_accumulator -= clock_frequency;
                        break;
                    }
                } else if (book.active) {
                    const char *film = vf3_port_records_step(&book, pressed);
                    if (film) {
                        movie = vf3_port_movie_open(renderer, &pack, film);
                        if (!movie)
                            fprintf(stderr, "vf3port: cannot play %s: %s\n", film, SDL_GetError());
                        movie_fields = 0;
                        movie_offset = 0;
                        if (movie && audio.stream) SDL_ClearAudioStream(audio.stream);
                    }
                    if (!book.active) {
                        menu.active = true;
                        SDL_SetWindowTitle(window, "VF3tb Native C Port | Main Menu");
                    }
                } else if (settings.active) {
                    vf3_port_settings_step(&settings, pressed, interactive);
                    if (!settings.active) {
                        menu.active = true;
                        SDL_SetWindowTitle(window, "VF3tb Native C Port | Main Menu");
                    }
                } else if (practice.choosing) {
                    ++practice.fields;
                    const vf3_training_result result =
                        vf3_training_choose(&practice.choice, tick_input, pressed);
                    practice.choosing = result == VF3_TRAIN_GO_ON;
                    if (result == VF3_TRAIN_LEAVE) {
                        menu.active = true;
                        SDL_SetWindowTitle(window, "VF3tb Native C Port | Main Menu");
                    } else if (result == VF3_TRAIN_START) {
                        vf3_training_begin(&practice.training);
                        practice.on = true;
                        launch_buttons = tick_input & (VF3_NATIVE_START | VF3_NATIVE_PUNCH);
                        fight_request = true;
                        ++fight_ticks;
                        tick_accumulator -= clock_frequency;
                        break;
                    }
                } else if (menu.active) {
                    const bool chosen = vf3_port_menu_step(&menu, pressed,
                        has_opponent_input || vf3_port_input_pads() > 0);
                    const bool two = menu.mode == VF3_PORT_VS_TEAM || menu.mode == VF3_PORT_VS_NORMAL;
                    const bool teams = menu.mode == VF3_PORT_TEAM_BATTLE || menu.mode == VF3_PORT_VS_TEAM;
                    if (chosen && (menu.mode == VF3_PORT_TRAINING || teams || two) &&
                        (!retail.core || (teams && !two && !arcade_wanted))) {
                        menu.active = menu.unavailable = true; /* they need the game's program */
                    } else if (chosen && menu.mode == VF3_PORT_TRAINING) {
                        if (!vf3_port_training_open(&practice, renderer, &pack)) {
                            fprintf(stderr, "vf3port: cannot open training: %s\n", SDL_GetError());
                            goto done_sdl;
                        }
                        SDL_SetWindowTitle(window, "VF3tb Native C Port | Training");
                    } else if (chosen && menu.mode == VF3_PORT_OPTIONS) {
                        if (!vf3_port_settings_open(&settings, renderer, &pack)) {
                            fprintf(stderr, "vf3port: cannot open the options: %s\n", SDL_GetError());
                            goto done_sdl;
                        }
                        SDL_SetWindowTitle(window, "VF3tb Native C Port | Options");
                    } else if (chosen && (menu.mode == VF3_PORT_VS_RECORDS || menu.mode == VF3_PORT_HISTORY)) {
                        const bool history = menu.mode == VF3_PORT_HISTORY;
                        if (!vf3_port_records_open(&book, renderer, &pack, history)) {
                            fprintf(stderr, "vf3port: cannot open the records: %s\n", SDL_GetError());
                            goto done_sdl;
                        }
                        SDL_SetWindowTitle(window, history ? "VF3tb Native C Port | History"
                                                           : "VF3tb Native C Port | VS Records");
                    } else if (chosen) {
                        if (!select.pages[1][1] && !vf3_port_select_load(&select, renderer, &pack,
                                                                           throw_image, throw_image_size)) {
                            fprintf(stderr, "vf3port: cannot load character selection: %s\n", SDL_GetError());
                            goto done_sdl;
                        }
                        for (unsigned i = 0; teams && i < 2; ++i)
                            vf3_team_open(&team_choice[i], settings.settings.value[VF3_SET_MATCH_POINT]);
                        if (two) versus = (versus_play){.on = true};
                        vf3_port_select_open(&select, two ? 2 : 1, teams ? team_choice : NULL);
                        SDL_SetWindowTitle(window, "VF3tb Native C Port | Character Select");
                    } else if (!menu.active) {
                        SDL_SetWindowTitle(window, "VF3tb Native C Port | Opening Preview");
                    }
                } else if (pressed & VF3_NATIVE_START) {
                    menu = (vf3_port_menu){.active = true};
                    SDL_SetWindowTitle(window, "VF3tb Native C Port | Main Menu");
                } else {
                    ++opening_ticks;
                }
            } else if (retail.core) {
                vf3_port_retail_step(&retail, &fight, tick_input,
                                     has_opponent_input || versus.on ? &opponent_input : NULL, &terrain,
                                     (uint16_t)camera.filter.yaw);
                if (versus.on) versus_record(&versus, &book, &retail, &fight);
                if (fight_log)
                    log_fight(&retail, fight_ticks);
            } else if (has_opponent_input) {
                vf3_native_fight_step_pair(&fight, tick_input, opponent_input,
                                           fight_pose_contact, &contact);
            } else if (retail_cpu_image && fight.phase == VF3_NATIVE_FIGHT) {
                /* The pad is held through hitstop, as the fighters are. */
                if (!fight.hitstop_remaining)
                    retail_cpu_input = vf3_retail_cpu_step(&retail_cpu, &fight, retail_motions);
                if (SDL_getenv("VF3_RETAIL_CPU_LOG") && fight_ticks % 60u == 0u)
                    fprintf(stderr, "vf3port: cpu tick %llu pad %02x distance %.2f behaviour %u "
                            "health %d/%d\n", (unsigned long long)fight_ticks,
                            retail_cpu.self.pad, retail_cpu.self.value5c,
                            (unsigned)retail_cpu.brain.behaviour, fight.player.health,
                            fight.cpu.health);
                vf3_native_fight_step_pair(&fight, tick_input, retail_cpu_input,
                                           fight_pose_contact, &contact);
            } else {
                vf3_native_fight_step_with_contact(&fight, tick_input, fight_pose_contact, &contact);
            }
            if (contact.failed) {
                fprintf(stderr, "vf3port: cannot build contact geometry for the active pose\n");
                goto done_sdl;
            }
            if (was_title && fight.phase != VF3_NATIVE_TITLE)
                SDL_SetWindowTitle(window, "VF3tb Native C Port | Fight Preview");
            if (fight.phase == VF3_NATIVE_FIGHT && !fight.hitstop_tick)
                ++round_tick;
            if (fight.round_started) {
                round_tick = 0;
                if (retail_cpu_image) {
                    vf3_retail_cpu_new_round(&retail_cpu);
                    retail_cpu_input = 0;
                }
                platform_frame = 0;
                glass = (vf3_st07_glass){0};
                if (stage == 2)
                    vf3_stage_st02_trains_reset(&fx.trains);
                if (stage == 5) {
                    const uint8_t kinds[] = {fight.player.fighter_kind, fight.cpu.fighter_kind};
                    vf3_stage_st05_leaf_system_init(&fx.st05_leaves, &terrain, kinds);
                }
                if (stage == 0x0d) {
                    const uint8_t kinds[] = {fight.player.fighter_kind, fight.cpu.fighter_kind};
                    vf3_stage_st0d_dust_init(&fx.desert_dust, kinds);
                }
                if (stage == 0x0b && !platform_frames)
                    vf3_st0b_motion_init(&platform_motion);
                terrain.platforms = stage == 0x0b && !platform_frames ?
                    platform_motion.platforms : platform_frames;
                SDL_zeroa(platform_offsets);
                previous_player = fight.player;
                previous_cpu = fight.cpu;
                SDL_zeroa(motion_players);
                body_push = (vf3_fight_push){0};
                for (unsigned i = 0; i < 2; ++i)
                    vf3_retail_motion_init(&retail_motions[i], retail_motions[i].mothead,
                        retail_motions[i].mothead_size, &fight_motions, i);
            }
            if (fight.phase != VF3_NATIVE_TITLE && !retail.core)
                follow_retail_motions(retail_motions, &fight, fight_actors);
            if (fight.phase != VF3_NATIVE_TITLE && !fight.hitstop_tick)
                ++animated_stage_fields;
            const bool desert_update = stage == 0x0d && fight.phase != VF3_NATIVE_TITLE &&
                !fight.hitstop_tick && animated_stage_fields % 3u == 0;
            if (platform_response && fight.phase == VF3_NATIVE_FIGHT && !fight.round_started && !fight.hitstop_tick) {
                const vf3_native_fighter *fighters[] = {&fight.player, &fight.cpu};
                float anchors[SDL_arraysize(fighters)][2];
                size_t anchor_count = 0;
                for (size_t i = 0; i < SDL_arraysize(fighters); ++i) {
                    const vf3_native_fighter *fighter = fighters[i];
                    if (fighter->action == VF3_NATIVE_LAUNCHED)
                        continue;
                    float position[3];
                    vf3_stage_fighter_position(&terrain, fighter, position);
                    anchors[anchor_count][0] = position[0];
                    anchors[anchor_count][1] = position[2];
                    ++anchor_count;
                }
                vf3_platform_response_preview(reactive_platforms,
                                              platform_frames ? platform_frames : platform_motion.platforms,
                                              platform_offsets, anchors, anchor_count);
                terrain.platforms = reactive_platforms;
            }
            if (retail.core && fight.phase != VF3_NATIVE_TITLE) {
                const bool rafts = stage == 0x0b && !platform_frames;
                const vf3_port_retail_effects effects = {
                    .loads = rafts ? platform_loads : NULL, .load_count = &platform_load_count,
                    .dust = desert_update ? &fx.desert_dust : NULL,
                    .leaves = stage == 5 ? st05_anchors : NULL
                };
                vf3_port_retail_camera(&retail, &camera, &terrain, gaze, fight.round_started != 0,
                                       &effects);
            } else if (!fight.hitstop_tick && (fight.phase != VF3_NATIVE_TITLE || !opening.pair_count)) {
                if (vf3_native_motion_player_step(&motion_players[0],
                        fight_actors[0].bank, &fight.player) != 0 ||
                    vf3_native_motion_player_step(&motion_players[1],
                        fight_actors[1].bank, &fight.cpu) != 0 ||
                    update_fight_camera_and_gaze(&camera, &terrain, pose_workspace, motion_players,
                                                 &fight, fight_actors, gaze, fight.round_started != 0,
                                                 stage == 0x0b && !platform_frames && !platform_response ?
                                                     platform_loads : NULL, &platform_load_count,
                                                 desert_update ? &fx.desert_dust : NULL,
                                                 stage == 5 ? st05_anchors : NULL) != 0) {
                    fprintf(stderr, "vf3port: cannot advance fighter animation and camera anchors\n");
                    goto done_sdl;
                }
                if (fight.retail_push && fight.phase == VF3_NATIVE_FIGHT) {
                    const vf3_native_fighter *both[2] = {&fight.player, &fight.cpu};
                    const vf3_motion_state *states[2] = {&retail_motions[0].state,
                                                         &retail_motions[1].state};
                    float points[2][VF3_BODY_POINTS][3], center[2][3], origin[3];
                    for (unsigned i = 0; i < 2; ++i) {
                        vf3_stage_fighter_position(&terrain, both[i], origin);
                        if (vf3_native_fight_motion_body(pose_workspace, both[i],
                                &motion_players[i], origin, points[i], center[i]) != 0) {
                            fprintf(stderr, "vf3port: cannot pose the fighter bodies\n");
                            goto done_sdl;
                        }
                    }
                    if (vf3_fight_push_step(&body_push, throw_image, throw_image_size, &fight,
                                            (const float (*)[VF3_BODY_POINTS][3])points,
                                            (const float (*)[3])center, states) != 0) {
                        fprintf(stderr, "vf3port: the image has no body tables\n");
                        goto done_sdl;
                    }
                }
            }
            if (stage == 5 && fight.phase != VF3_NATIVE_TITLE && !fight.hitstop_tick)
                vf3_stage_st05_leaf_system_step(&fx.st05_leaves, &terrain, st05_anchors);
            if (fight.round_started)
                previous_camera = camera;
            if (fight.phase != VF3_NATIVE_TITLE && !fight.hitstop_tick) {
                vf3_stage_wall_alpha_step(fight_wall_alpha, stage,
                                          camera.filter.eye[0], camera.filter.eye[2]);
                /* Draw each arena effect at the cadence observed in its
                 * active retail match. */
                if (stage == 2 && animated_stage_fields % 3u == 0)
                    vf3_stage_st02_trains_step(&fx.trains);
                if (stage == 4 && animated_stage_fields % 3u == 0)
                    vf3_stage_st04_fire_step(&fx.fire);
                if (stage == 6 && !fx.water_spray_ready) {
                    const uint8_t kinds[] = {fight.player.fighter_kind, fight.cpu.fighter_kind};
                    vf3_stage_st06_spray_init(&fx.water_spray, kinds, (uint16_t)camera.filter.yaw);
                    fx.water_camera = camera.filter;
                    fx.water_spray_ready = true;
                }
                if (stage == 6 && animated_stage_fields % 4u == 0) {
                    const float calm[2] = {0, 0};
                    /* The droplets respawn with the camera from the preceding stage update. */
                    vf3_stage_st06_spray_step(&fx.water_spray, fx.water_camera.eye,
                                             (uint16_t)fx.water_camera.yaw, calm);
                    fx.water_camera = camera.filter;
                }
                if (stage == 9 && animated_stage_fields % 3u == 0) {
                    float roots[2][3];
                    vf3_stage_fighter_position(&terrain, &fight.player, roots[0]);
                    vf3_stage_fighter_position(&terrain, &fight.cpu, roots[1]);
                    vf3_stage_st09_flock_step(&fx.roof_birds, roots, camera.filter.eye);
                }
                if (desert_update)
                    vf3_stage_st0d_sand_step(&fx.desert_sand, &camera.filter, false);
                if (stage == 0x0f && animated_stage_fields % 3u == 0)
                    vf3_stage_st0f_swimmers_step(&fx.swimmers);
                if (stage == 7 && !fight.round_started)
                    step_st07_glass_preview(&glass, &fight, &terrain);
            }
            ++fight_ticks;
            if (physics_trace && fight.phase != VF3_NATIVE_TITLE &&
                !write_physics_tick(physics_trace, fight_ticks, stage, tick_input,
                    has_opponent_input ? &opponent_input : NULL,
                    &fight, &terrain, pose_workspace, motion_players, fight_actors, round_tick, gaze,
                    platform_frame, &glass)) {
                fprintf(stderr, "vf3port: cannot write physics trace %s\n", physics_path);
                goto done_sdl;
            }
            audio_tick(&audio, &fight, &retail);
            tick_accumulator -= clock_frequency;
            if (retail.team && fight.round_started) {
                team_bout = fight_request = true;
                break;
            }
        }
        /* Set up the match the selection or the ladder asked for. */
        uint8_t wanted_stage = stage;
        const bool fight_new = fight_request;
        if (fight_request) {
            fight_request = false;
            const bool ladder = arcade.screen != VF3_ARCADE_OFF;
            const bool rules = ladder || versus.on; /* the options hold */
            const bool teams = rules && team.size;
            const unsigned slot = arcade_slot;
            const fight_fighter_desc *player_desc = &preview_fighters[slot];
            const fight_fighter_desc *cpu_desc;
            title_costume_view *cpu_view, *player_view = &fight_costumes[slot];
            unsigned opponent = slot ^ 1u;
            uint8_t cpu_kind;
            wanted_stage = versus_stage;
            if (ladder && !teams) {
                cpu_kind = arcade.ladder[arcade.fight - 1u];
                arcade_cpu_desc = *fighter_of_kind(cpu_kind);
                arcade_cpu_desc.costume = vf3_arcade_costume(player_desc->costume, cpu_kind);
                cpu_desc = &arcade_cpu_desc;
                cpu_view = &arcade_costume_view;
                wanted_stage = vf3_arcade_stage(cpu_kind);
                if (cpu_kind == VF3_ARCADE_DURAL)
                    wanted_stage = vf3_arcade_dural_stage(throw_image, throw_image_size,
                                       player_desc->costume, &arcade_seed) & 15u;
                if (!wanted_stage)
                    wanted_stage = versus_stage;
                vf3_port_costume_free(&arcade_costume_view);
                arcade_costume_view = (title_costume_view){0};
                vf3_fighter_raster_forget_textures(&fighter_raster);
                if (!vf3_port_costume_load(renderer, &pack, &fighter_raster, cpu_desc->costume,
                        (0x0fu << 4) | (1u << 14), true, &arcade_costume_view)) {
                    fprintf(stderr, "vf3port: cannot load %s's costume: %s\n", cpu_desc->label,
                            SDL_GetError());
                    goto done_sdl;
                }
            }
            if (versus.on && !team_bout) {
                ++versus.matches;
                versus.counted = false;
                versus.damage[0] = versus.damage[1] = 0;
            }
            if (teams && !versus.on && !team_bout) {
                vf3_team_meet(&team, arcade.fight);
                team_stage = vf3_team_stage(&team, arcade.fight, throw_image, throw_image_size,
                                            &arcade_seed) & 15u;
                if (!team_stage) team_stage = versus_stage;
            }
            if (practice.on || teams || versus.on) {
                const unsigned lost[2] = {
                    team_bout ? (unsigned)fight.cpu.rounds : 0, team_bout ? (unsigned)fight.player.rounds : 0
                };
                for (unsigned i = 0; i < 2; ++i) {
                    const uint8_t costume = teams ? vf3_team_member(&team, i, lost[i])
                                            : versus.on ? versus.costume[i] : practice.choice.costume[i];
                    if (team_bout && pair_descs[i].costume == costume)
                        continue; /* the winner stays */
                    pair_descs[i] = *fighter_of_kind(costume % VF3_TRAIN_ALTERNATE);
                    pair_descs[i].costume = costume;
                    vf3_port_costume_free(&pair_views[i]);
                    pair_views[i] = (title_costume_view){0};
                    vf3_fighter_raster_forget_textures(&fighter_raster);
                    if (!vf3_port_costume_load(renderer, &pack, &fighter_raster, costume,
                            (0x0fu << 4) | (1u << 14), true, &pair_views[i])) {
                        fprintf(stderr, "vf3port: cannot load %s's costume: %s\n",
                                pair_descs[i].label, SDL_GetError());
                        goto done_sdl;
                    }
                }
                player_desc = &pair_descs[0];
                cpu_desc = &pair_descs[1];
                player_view = &pair_views[0];
                cpu_view = &pair_views[1];
                cpu_kind = cpu_desc->kind;
                wanted_stage = versus.on ? versus.stage : teams ? team_stage : practice.choice.stage;
            } else if (!ladder) {
                if (!moves_path)
                    opponent = normal_opponent(slot);
                cpu_desc = &preview_fighters[opponent];
                cpu_view = &fight_costumes[opponent];
                cpu_kind = cpu_desc->kind;
            }
            const vf3_native_motion_bank *player_bank, *cpu_bank;
            if (!moves_path) {
                MtFile pair;
                vf3_port_assets_release(&roster_motion, 1);
                if (!vf3_port_motion_pair_load(&pack, player_desc->motion_code,
                        cpu_desc->motion_code, motion_name, &roster_motion) ||
                    roster_motion.size > UINT32_MAX ||
                    mt_parse(roster_motion.data, (uint32_t)roster_motion.size, &pair) != 0 ||
                    !load_preview_bank(&roster_banks[0], &pair, player_desc,
                        cpu_kind == preview_fighters[PREVIEW_LAU].kind,
                        &fight_assets[ASSET_FIGHT_MOTHEAD]) ||
                    !load_preview_bank(&roster_banks[1], &pair, cpu_desc,
                        cpu_kind == preview_fighters[PREVIEW_LAU].kind,
                        &fight_assets[ASSET_FIGHT_MOTHEAD])) {
                    fprintf(stderr, "vf3port: cannot bind %s vs %s from %s (%s)\n",
                            player_desc->label, cpu_desc->label, motion_name, SDL_GetError());
                    goto done_sdl;
                }
                fight_motions = pair;
                player_bank = &roster_banks[0];
                cpu_bank = &roster_banks[1];
            } else {
                player_bank = &motion_banks[slot];
                cpu_bank = &motion_banks[opponent];
            }
            catch_data = NULL;
            bind_fight_actor(&fight_actors[0], &fight.player, player_desc, player_bank, player_view);
            bind_fight_actor(&fight_actors[1], &fight.cpu, cpu_desc, cpu_bank, cpu_view);
            fight.round_time_frames = rules ? vf3_settings_seconds(&settings.settings) * 60u : versus_round_frames;
            fight.rounds_to_win = rules ? (uint8_t)settings.settings.value[VF3_SET_MATCH_POINT] : versus_rounds;
            retail.team = teams;
            if (rules && retail.core) {
                fight.health_limit = vf3_settings_health(&settings.settings, 0);
                fight.cpu_health_limit = vf3_settings_health(&settings.settings, 1);
                retail.difficulty = (uint8_t)settings.settings.value[VF3_SET_DIFFICULTY];
                retail.options = (vf3_retail_options){
                    { (uint16_t)fight.health_limit, (uint16_t)fight.cpu_health_limit },
                    (uint8_t)settings.settings.value[VF3_SET_TIME_LIMIT],
                    (uint8_t)settings.settings.value[VF3_SET_RECOVERY]
                };
            }
            retail.training = practice.on ? &practice.training : NULL;
            if (practice.on) {
                fight.round_time_frames = 60000;
                fight.health_limit = fight.cpu_health_limit = VF3_RETAIL_HEALTH;
                retail.difficulty = (uint8_t)settings.settings.value[VF3_SET_DIFFICULTY];
                retail.options = (vf3_retail_options){ { VF3_RETAIL_HEALTH, VF3_RETAIL_HEALTH }, 3, 0 };
            }
            if (!team_bout) {
                retail.last = (vf3_retail_bout){.winner = 2};
                fight.phase = VF3_NATIVE_TITLE;
                fight.start_down = 0;
                vf3_native_fight_step_with_contact(&fight, VF3_NATIVE_START, NULL, NULL);
            }
            if (ladder)
                fprintf(stderr, "vf3port: fight %u of %u, %s against %s on ST%02X\n",
                        arcade.fight, (unsigned)VF3_ARCADE_FIGHTS, player_desc->label,
                        cpu_desc->label, (unsigned)wanted_stage);
            else if (versus.on)
                fprintf(stderr, "vf3port: %s against %s on ST%02X\n", player_desc->label,
                        cpu_desc->label, (unsigned)wanted_stage);
        } else if (fight.phase == VF3_NATIVE_TITLE) {
            wanted_stage = versus_stage;
        }
        if (wanted_stage != stage) {
            stage = wanted_stage;
            if (!load_stage_scene(renderer, &pack, &fighter_raster, stage, fight_assets, &terrain,
                                  stage_sky, &fight_arena, &stage_environment))
                goto done_sdl;
            if (!fight_new)
                stage_effects_init(&fx, stage, &fight, &terrain);
        }
        if (fight_new) {
            if (stage == 0x0b && !platform_frames)
                vf3_st0b_motion_init(&platform_motion);
            terrain.platforms = stage != 0x0b ? NULL :
                platform_frames ? platform_frames : platform_motion.platforms;
            if (!team_bout) {
                stage_effects_init(&fx, stage, &fight, &terrain);
                glass = (vf3_st07_glass){0};
            }
            team_bout = false;
            platform_frame = 0;
            platform_load_count = 0;
            SDL_zeroa(platform_offsets);
            body_push = (vf3_fight_push){0};
            round_tick = 0;
            fight_wall_alpha[0] = fight_wall_alpha[1] = 1.0f;
            SDL_zeroa(motion_players);
            for (unsigned i = 0; i < 2; ++i)
                vf3_retail_motion_init(&retail_motions[i], retail_motions[i].mothead,
                    retail_motions[i].mothead_size, &fight_motions, i);
            if (retail_cpu_image) {
                retail_cpu.env.rank = arcade.screen != VF3_ARCADE_OFF ? (int8_t)arcade.fight : 1;
                vf3_retail_cpu_new_round(&retail_cpu);
                retail_cpu_input = 0;
            }
            if (retail.core) {
                const vf3_port_retail_effects effects = {
                    .load_count = &platform_load_count,
                    .dust = stage == 0x0d ? &fx.desert_dust : NULL,
                    .leaves = stage == 5 ? st05_anchors : NULL
                };
                if (!begin_retail_match(&retail, &fight, &terrain, fight_actors,
                        &fight_assets[ASSET_FIGHT_MOTHEAD], &roster_motion,
                        arcade.screen != VF3_ARCADE_OFF ? (int8_t)arcade.fight : 1, &pack, &audio))
                    goto done_sdl;
                vf3_port_retail_camera(&retail, &camera, &terrain, gaze, true, &effects);
            } else if (vf3_native_motion_player_step(&motion_players[0],
                    fight_actors[0].bank, &fight.player) != 0 ||
                vf3_native_motion_player_step(&motion_players[1],
                    fight_actors[1].bank, &fight.cpu) != 0 ||
                update_fight_camera_and_gaze(&camera, &terrain, pose_workspace, motion_players,
                    &fight, fight_actors, gaze, true, NULL, &platform_load_count,
                    stage == 0x0d ? &fx.desert_dust : NULL,
                    stage == 5 ? st05_anchors : NULL) != 0) {
                fprintf(stderr, "vf3port: cannot start fighter animation\n");
                goto done_sdl;
            }
            SDL_SetWindowTitle(window, "VF3tb Native C Port | Fight Preview");
            previous_camera = camera;
            previous_player = fight.player;
            previous_cpu = fight.cpu;
            audio_tick(&audio, &fight, &retail);
            tick_accumulator %= clock_frequency;
        }
        const bool opening_active = fight.phase == VF3_NATIVE_TITLE && opening.pair_count &&
                                    !menu.active && !select.active && !settings.active && !practice.choosing &&
                                    !book.active && !stage_select.active && !movie;
        if (!title_capture && !movie && (!opening_music_frames || fight.phase != VF3_NATIVE_TITLE ||
                               (opening_active && !first_gpu_frame))) {
            vf3_port_audio_pump(&audio);
        }
        uint64_t opening_audio_frame = 0;
        double opening_position = (double)opening_ticks;
        if (opening_active && opening_music_frames) {
            if (!vf3_port_audio_played_frames(&audio, &opening_audio_frame))
                opening_audio_frame = opening_ticks * VF3_PORT_AUDIO_RATE / FPS;
            /* Align the existing preview to the first pass of the local track.
             * The card then advances at the normal field rate. */
            if (opening_audio_frame < opening_music_frames)
                opening_position = (double)opening_audio_frame * VF3_TITLE_CARD_FIELD / opening_music_frames;
            else
                opening_position = VF3_TITLE_CARD_FIELD +
                    (double)(opening_audio_frame - opening_music_frames) * FPS / VF3_PORT_AUDIO_RATE;
        }
        const uint64_t opening_field = (uint64_t)opening_position;
        const bool opening_card = opening_active && opening_field >= VF3_TITLE_CARD_FIELD;
        const uint64_t draw_start = trace ? SDL_GetPerformanceCounter() : 0;
        vf3_native_fighter render_player = fight.player;
        vf3_native_fighter render_cpu = fight.cpu;
        const bool final_frame = title_capture || (frame_limit && fight_ticks == frame_limit);
        const bool picture_frame = frame_limit && fight_ticks == picture;
        const float render_alpha = final_frame || picture_frame || fight.hitstop_tick ? 1.0f :
                                   (float)tick_accumulator / (float)clock_frequency;
        render_player.x = previous_player.x +
                          (fight.player.x - previous_player.x) * render_alpha;
        render_player.depth = previous_player.depth +
                              (fight.player.depth - previous_player.depth) * render_alpha;
        render_cpu.x = previous_cpu.x +
                       (fight.cpu.x - previous_cpu.x) * render_alpha;
        render_cpu.depth = previous_cpu.depth +
                           (fight.cpu.depth - previous_cpu.depth) * render_alpha;
        color(renderer, 0, 0, 0, 255);
        SDL_RenderClear(renderer);
        vf3_stage_camera render_camera = vf3_stage_camera_blend(previous_camera, camera, render_alpha);
        uint64_t stage_start = 0, stage_end = 0;
        size_t opening_pair = 0;
        uint16_t opening_time = 0;
        if (select.active) {
            if (!vf3_port_select_draw(&select, renderer, &pack, &fighter_raster, hud_font,
                                      WIDTH, HEIGHT)) {
                fprintf(stderr, "vf3port: cannot draw character selection: %s\n", SDL_GetError());
                goto done_sdl;
            }
            goto present_frame;
        }
        if (stage_select.active) {
            if (!vf3_port_stage_select_draw(&stage_select, renderer, WIDTH, HEIGHT)) {
                fprintf(stderr, "vf3port: cannot draw stage selection: %s\n", SDL_GetError());
                goto done_sdl;
            }
            goto present_frame;
        }
        if (movie || book.active) {
            if (!(movie ? vf3_port_movie_draw(movie, renderer, WIDTH, HEIGHT)
                        : vf3_port_records_draw(&book, renderer, hud_font, WIDTH, HEIGHT))) {
                fprintf(stderr, "vf3port: cannot draw the records: %s\n", SDL_GetError());
                goto done_sdl;
            }
            goto present_frame;
        }
        if (practice.choosing) {
            if (!vf3_port_training_draw_choice(&practice, renderer, WIDTH, HEIGHT)) {
                fprintf(stderr, "vf3port: cannot draw training: %s\n", SDL_GetError());
                goto done_sdl;
            }
            goto present_frame;
        }
        if (settings.active) {
            if (!vf3_port_settings_draw(&settings, renderer, hud_font, WIDTH, HEIGHT)) {
                fprintf(stderr, "vf3port: cannot draw the options: %s\n", SDL_GetError());
                goto done_sdl;
            }
            goto present_frame;
        }
        if (menu.active) {
            if (!vf3_port_menu_draw(&menu, renderer, title_card.page, hud_font, WIDTH, HEIGHT)) {
                fprintf(stderr, "vf3port: cannot draw main menu: %s\n", SDL_GetError());
                goto done_sdl;
            }
            goto present_frame;
        }
        const bool opening_view = opening_active;
        const uint64_t scene_ticks = opening_view ? opening_field : fight_ticks;
        if (opening_view) {
            if (!vf3_title_pair_time(&opening, &cast.travel, opening_field, &opening_pair, &opening_time)) {
                fprintf(stderr, "vf3port: cannot advance the opening tracks\n");
                goto done_sdl;
            }
            vf3_title_sample_camera(&opening, opening_pair, opening_time, &title_camera);
            /* A direct --title-field seek must reproduce the accumulated wall
             * alpha, not start both walls opaque at the requested frame. */
            const uint64_t target = opening_field / 3u;
            if (target < title_wall_tick) {
                title_wall_alpha[0] = title_wall_alpha[1] = 1.0f;
                title_wall_tick = 0;
            }
            while (title_wall_tick < target) {
                size_t pair;
                uint16_t time;
                vf3_stage_camera historical_camera;
                if (!vf3_title_pair_time(&opening, &cast.travel, title_wall_tick * 3u, &pair, &time) ||
                    !vf3_title_sample_camera(&opening, pair, time, &historical_camera)) {
                    fprintf(stderr, "vf3port: cannot reconstruct wall alpha\n");
                    goto done_sdl;
                }
                vf3_st0c_wall_alpha_step(title_wall_alpha, historical_camera.filter.eye[0]);
                ++title_wall_tick;
            }
            if (title_capture && SDL_getenv("VF3_TITLE_WALL_TRACE"))
                fprintf(stderr, "title walls TA=%llu alpha=(%.9g,%.9g)\n",
                        (unsigned long long)(TITLE_FIRST_TA + target),
                        title_wall_alpha[0], title_wall_alpha[1]);
        }
        if (opening_view)
            render_camera = title_camera;
        const bool separate_stage = opening_view && title_sky[0];
        vf3_fighter_view *arena = separate_stage ? &title_arena : &fight_arena;
        vf3_fighter_view *environment = separate_stage ? &title_environment : &stage_environment;
        const bool draw_fighters = fight.phase != VF3_NATIVE_TITLE;
        const bool draw_raster = arena->raster || environment->raster || draw_fighters;
        if (draw_raster)
            vf3_fighter_raster_clear(&fighter_raster);
        SDL_Texture **sky = separate_stage ? title_sky : stage_sky;
        /* The preview's TA index is one behind the captured list number. */
        const uint32_t opening_ta = TITLE_FIRST_TA + (uint32_t)(scene_ticks / 3u);
        fighter_raster.fog = opening_view;
        fighter_raster.fog_state = opening_view ? vf3_opening_fade_fog(opening_ta + 1u) : NULL;
        fighter_raster.key_light = opening_view ?
            vf3_opening_key_light(opening_ta) : NULL;
        /* The retail sky sprites sit at 1/w 0.003322 (TA 277). */
        if (sky[0])
            vf3_port_draw_stage_sky(renderer, sky, &render_camera.filter, separate_stage ? 0x0c : stage,
                           scene_ticks,
                           opening_view ? vf3_fighter_fog_at(fighter_raster.fog_state,
                                                             0.003322259f) : 0.0f,
                           fighter_raster.fog_state ? fighter_raster.fog_state->colour : 0xc00040u);
        stage_start = trace ? SDL_GetPerformanceCounter() : 0;
        /* The opening's ST0C_E has two walls and eight animated flags. */
        if (!separate_stage && terrain.platforms) {
            if (!vf3_stage_view_draw_platforms(renderer, environment, render_camera,
                                                terrain.platforms, animated_stage_fields / 3u)) {
                fprintf(stderr, "vf3port: cannot draw the replayed platforms\n");
                goto done_sdl;
            }
        } else if (!separate_stage && stage == 2) {
            if (!vf3_stage_view_draw_st02(renderer, environment, &render_camera,
                                          &fx.trains, fight_wall_alpha)) {
                fprintf(stderr, "vf3port: cannot draw the ST02 trains\n");
                goto done_sdl;
            }
        } else if (!separate_stage && stage == 4) {
            if (!vf3_stage_view_draw_st04(renderer, environment, &render_camera,
                                          &fx.fire, fight_wall_alpha)) {
                fprintf(stderr, "vf3port: cannot draw the ST04 fire effects\n");
                goto done_sdl;
            }
        } else if (!separate_stage && stage == 5) {
            if (!vf3_stage_view_draw_st05_leaves(renderer, environment, &render_camera,
                                                 fx.st05_leaves.leaves, fx.st05_leaves.count)) {
                fprintf(stderr, "vf3port: cannot draw the ST05 leaves\n");
                goto done_sdl;
            }
        } else if (!separate_stage && stage == 6) {
            if (!vf3_stage_view_draw_st06(renderer, environment, &render_camera,
                                         &fx.water_spray, animated_stage_fields / 4u, fight_wall_alpha)) {
                fprintf(stderr, "vf3port: cannot draw the ST06 water effects\n");
                goto done_sdl;
            }
        } else if (!separate_stage && stage == 7) {
            if (!vf3_stage_view_draw_st07_glass(renderer, environment, &render_camera, &glass)) {
                fprintf(stderr, "vf3port: cannot draw the ST07 glass panels\n");
                goto done_sdl;
            }
        } else if (!separate_stage && stage == 9) {
            if (!vf3_stage_view_draw_st09_environment(renderer, environment, &render_camera,
                                                       &fx.roof_birds, fight_wall_alpha)) {
                fprintf(stderr, "vf3port: cannot draw the ST09 scenery\n");
                goto done_sdl;
            }
        } else if (!separate_stage && stage == 0x0d) {
            if (!vf3_stage_view_draw_st0d_floor(renderer, arena, &render_camera) ||
                !vf3_stage_view_draw_st0d_dust(renderer, environment, &render_camera, &fx.desert_dust) ||
                !vf3_stage_view_draw_st0d_sand(renderer, environment, &render_camera,
                                             &terrain, &fx.desert_sand)) {
                fprintf(stderr, "vf3port: cannot draw the ST0D scenery\n");
                goto done_sdl;
            }
        } else if (!separate_stage && stage == 0x0f) {
            if (!vf3_stage_view_draw_st0f_swimmers(renderer, environment, &render_camera,
                                                   &fx.swimmers)) {
                fprintf(stderr, "vf3port: cannot draw the ST0F swimmers\n");
                goto done_sdl;
            }
        } else if (!separate_stage && stage != 0x0c) {
            if (!vf3_stage_view_draw_environment(renderer, environment, render_camera,
                    stage, scene_ticks, fight_wall_alpha)) {
                fprintf(stderr, "vf3port: cannot draw ST%02X scenery\n", (unsigned)stage);
                goto done_sdl;
            }
        } else if (!vf3_stage_view_draw_flags(renderer, environment, &render_camera,
                                              opening_ta,
                                              title_capture && SDL_getenv("VF3_TITLE_OPAQUE_WALLS") ? NULL :
                                              (opening_view ? title_wall_alpha : fight_wall_alpha))) {
            fprintf(stderr, "vf3port: cannot draw the ST0C flags\n");
            goto done_sdl;
        }
        if (separate_stage || stage != 0x0d) {
            vf3_stage_view_draw(renderer, arena, render_camera);
        }
        stage_end = trace ? SDL_GetPerformanceCounter() : 0;
        if (opening_view && !vf3_title_draw_shadows(&fighter_raster, &cast.shadows,
                                                opening_ta)) {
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
            if (!vf3_title_sample_cast(&opening, &cast, pose_workspace, opening_pair, actor_time)) {
                fprintf(stderr, "vf3port: cannot advance opening pair %zu: %s\n",
                        opening_pair + 1, SDL_GetError());
                goto done_sdl;
            }
            const float pose_fraction = title_capture ? 0.0f :
                (float)(opening_position - (opening_field / 3u) * 3u) / 3.0f;
            for (unsigned actor = 0; actor < 2; ++actor) {
                if (!vf3_title_draw_actor(renderer, &fighter_raster, &cast, pose_workspace,
                                      &render_camera, opening_time, opening_ta,
                                      actor, pose_fraction, title_pose_trace)) {
                    fprintf(stderr, "vf3port: cannot draw opening pair %zu actor %u: %s\n",
                            opening_pair + 1, actor, SDL_GetError());
                    goto done_sdl;
                }
            }
        }
        if (draw_fighters && retail.core) {
            fighter_raster.camera = &render_camera;
            fighter_raster.actor_scale = 1.0f;
            for (unsigned actor = 0; actor < 2; ++actor) {
                const fight_actor_assets *assets = &fight_actors[actor];
                const vf3_retail_view *shown = &retail.now[actor];
                const vf3_native_fighter fighter = { .fighter_kind = assets->desc->kind,
                                                     .facing = 1, .action = VF3_NATIVE_IDLE };
                float joints[VF3_RETAIL_JOINTS][VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS];
                vf3_port_retail_pose(&retail, actor, render_alpha, joints);
                if (!shown->out) {
                    const float below[3] = { joints[11][12], shown->ground, joints[11][14] };
                    draw_contact_shadow(renderer, &render_camera, below, 1.0f);
                }
                const vf3_stage_projection root = vf3_stage_project(&render_camera,
                    joints[0][12], joints[0][13], joints[0][14]);
                fighter_raster.actor_depth = root.depth;
                vf3_retail_piece piece;
                for (unsigned i = 0; vf3_port_retail_piece(&retail, actor, i, render_alpha, &piece); ++i)
                    if (vf3_fighter_piece_is_shadow(piece.model))
                        draw_contact_shadow(renderer, &render_camera, &piece.matrix[12], 0.6f);
                vf3_retail_cloth cloth;
                vf3_port_retail_cloth(&retail, actor, render_alpha, &cloth);
                vf3_port_costume_move_cloth(assets->view, &cloth);
                if (!vf3_port_costume_draw(renderer, assets->view, assets->desc->costume, &fighter,
                        joints, root, shown->face, gaze[actor], true) ||
                    !vf3_port_costume_draw_hands(renderer, &assets->view->body, &fighter, joints, root,
                                                 shown->hands)) {
                    fprintf(stderr, "vf3port: cannot assemble %s\n", assets->desc->label);
                    goto done_sdl;
                }
                for (unsigned i = 0; vf3_port_retail_piece(&retail, actor, i, render_alpha, &piece); ++i) {
                    if (vf3_fighter_piece_is_shadow(piece.model) || vf3_port_costume_draw_piece(renderer, assets->view, assets->desc->costume, &fighter,
                                                    joints, root, piece.model, piece.matrix))
                        continue;
                    fprintf(stderr, "vf3port: %s: %s\n", assets->desc->label, SDL_GetError());
                    goto done_sdl;
                }
            }
        } else if (draw_fighters) {
            const float fall = fight.phase == VF3_NATIVE_FIGHT ? 0.0f :
                (fight.phase == VF3_NATIVE_MATCH_END ? 30.0f : fight.phase_frames + render_alpha);
            float player_matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                                  [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS];
            float cpu_matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                              [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS];
            float player_height, cpu_height;
            if (vf3_native_fight_motion_pose(pose_workspace, &render_player, &motion_players[0],
                    render_alpha, &player_height, player_matrices, NULL) != 0 ||
                vf3_native_fight_motion_pose(pose_workspace, &render_cpu, &motion_players[1],
                    render_alpha, &cpu_height, cpu_matrices, NULL) != 0) {
                fprintf(stderr, "vf3port: cannot build fighter attachment matrices\n");
                goto done_sdl;
            }
            const vf3_stage_projection positions[] = {
                project_fighter(renderer, &terrain, render_camera,
                    &render_player, fall, player_height, player_matrices[0]),
                project_fighter(renderer, &terrain, render_camera,
                    &render_cpu, fall, cpu_height, cpu_matrices[0])
            };
            const vf3_native_fighter *fighters[] = {&render_player, &render_cpu};
            float (*poses[])[VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS] = {
                player_matrices, cpu_matrices
            };
            fighter_raster.camera = &render_camera;
            fighter_raster.actor_scale = 1.0f;
            for (unsigned actor = 0; actor < SDL_arraysize(fighters); ++actor) {
                const vf3_native_fighter *fighter = fighters[actor];
                const fight_actor_assets *assets = &fight_actors[actor];
                title_costume_view *view = assets->view;
                const vf3_stage_projection p = positions[actor];
                fighter_raster.actor_depth = p.depth;
                const uint8_t face_slot = vf3_native_fight_face_slot(&motion_players[actor],
                    round_tick, actor, fight.phase == VF3_NATIVE_FIGHT);
                if (!vf3_port_costume_draw(renderer, view, assets->desc->costume, fighter,
                        poses[actor], p, face_slot, gaze[actor], true) ||
                    !vf3_port_draw_fight_headwear(renderer, &view->head, assets->desc->costume,
                                                  fighter, poses[actor], p) ||
                    !vf3_port_costume_draw_hands(renderer, &view->body, fighter, poses[actor], p,
                                                motion_players[actor].hands)) {
                    fprintf(stderr, "vf3port: cannot assemble fighter kind %u\n",
                            (unsigned)fighter->fighter_kind);
                    goto done_sdl;
                }
            }
        }
        dump_raster(&fighter_raster);
        if (draw_raster && !vf3_fighter_raster_present(renderer, &fighter_raster)) {
            fprintf(stderr, "vf3port: cannot draw the scene: %s\n", SDL_GetError());
            goto done_sdl;
        }
        if (fight.phase == VF3_NATIVE_TITLE) {
            /* Match the 640x480 aperture used by the title sprites and camera. */
            const float margin = (WIDTH - HEIGHT * (640.0f / 480.0f)) * 0.5f;
            color(renderer, 0, 0, 0, 255);
            fill(renderer, 0, 0, margin, HEIGHT);
            fill(renderer, WIDTH - margin, 0, margin, HEIGHT);
            if (opening_card) {
                /* Retail leaves for the idle fight after 320 fields. That
                 * fight is not ported, so the preview stays on the card. */
                if (!vf3_port_title_card_draw(&title_card, renderer, hud, title_credits,
                                              opening_field - VF3_TITLE_CARD_FIELD, WIDTH, HEIGHT)) {
                    fprintf(stderr, "vf3port: cannot draw the title screen: %s\n", SDL_GetError());
                    goto done_sdl;
                }
            } else {
            if (!vf3_port_sprites_draw(&title_sprites, renderer, opening_field / 3u, WIDTH, HEIGHT)) {
                fprintf(stderr, "vf3port: cannot draw opening portrait sprites: %s\n", SDL_GetError());
                goto done_sdl;
            }
            if (!vf3_port_title_overlay(renderer, hud, hud_font, title_credits, opening_field, WIDTH, HEIGHT)) {
                fprintf(stderr, "vf3port: cannot draw title sprites: %s\n", SDL_GetError());
                goto done_sdl;
            }
            }
        } else {
            if (movelist.open)
                vf3_port_movelist_draw(&movelist, renderer, hud, letters, WIDTH, HEIGHT);
            else if (practice.on)
                vf3_port_training_draw(&practice, renderer, hud, letters, WIDTH, HEIGHT);
            else
                vf3_port_draw_ui(renderer, hud, hud_font, letters, &fight,
                                 FPS, WIDTH, HEIGHT, title, versus.on, &arcade, retail.team ? &team : NULL);
        }
present_frame:
        if (final_frame) {
            if (capture && !save_picture(renderer, capture)) goto done_sdl;
            running = 0;
        } else if (picture_frame) {
            char *path = NULL;
            const bool saved = SDL_asprintf(&path, "%.*s-%llu.png",
                                            (int)SDL_max((int)SDL_strlen(capture) - 4, 0), capture,
                                            (unsigned long long)fight_ticks) >= 0 &&
                               save_picture(renderer, path);
            SDL_free(path);
            if (!saved) goto done_sdl;
            picture = next_picture(fight_ticks, frame_limit);
        }
        const uint64_t present_start = trace ? SDL_GetPerformanceCounter() : 0;
        if (!SDL_RenderPresent(renderer)) {
            fprintf(stderr, "vf3port: cannot present frame: %s\n", SDL_GetError());
            goto done_sdl;
        }
        const uint64_t present_end = trace || first_gpu_frame ? SDL_GetPerformanceCounter() : 0;
        if (trace) {
            const vf3_camera_filter *filter = &render_camera.filter;
            const double ms_per_count = 1000.0 / clock_frequency;
            if (fprintf(trace, "%llu,%.6f,%.9g,%.9g,%.9g,%d,%d,%u,%.6f,%.6f,%.6f,%.6f,%llu,%zu,%u,%llu,%llu,%u\n",
                (unsigned long long)fight_ticks, (present_end - first_counter) * ms_per_count,
                filter->eye[0], filter->eye[1], filter->eye[2],
                filter->yaw, filter->pitch, (unsigned)filter->lens,
                (draw_start - now) * ms_per_count, (present_start - draw_start) * ms_per_count,
                (stage_end - stage_start) * ms_per_count,
                (present_end - present_start) * ms_per_count,
                (unsigned long long)opening_ticks, opening_time ? opening_pair + 1 : 0,
                (unsigned)opening_time, (unsigned long long)opening_field,
                (unsigned long long)opening_audio_frame, (unsigned)opening_card) < 0) {
                fprintf(stderr, "vf3port: cannot write camera trace %s\n", trace_path);
                goto done_sdl;
            }
        }
        if (first_gpu_frame) {
            /* First submission can compile the device program and upload the
             * atlas. Start the game clock on its completed presentation. */
            previous_counter = present_end;
            tick_accumulator = 0;
            first_gpu_frame = false;
        }
        if (running)
            wait_for_next_tick(previous_counter, tick_accumulator, clock_frequency);
    }
    result = 0;
done_sdl:
    vf3_port_costume_free(&arcade_costume_view);
    vf3_port_movie_close(movie);
    vf3_port_records_free(&book);
    vf3_port_stage_select_free(&stage_select);
    vf3_port_costume_free(&pair_views[0]);
    vf3_port_costume_free(&pair_views[1]);
    vf3_port_training_free(&practice);
    vf3_port_retail_close(&retail);
    SDL_free(retail_cpu_image);
    SDL_free(throw_image);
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
    vf3_port_input_close();
    for (unsigned page = 0; page < SDL_arraysize(stage_sky); ++page)
        SDL_DestroyTexture(stage_sky[page]);
    SDL_DestroyTexture(title_sky[0]);
    vf3_title_free_cast(&cast);
    vf3_fighter_view_free(&title_environment);
    vf3_fighter_view_free(&title_arena);
    if (hud) SDL_DestroyTexture(hud);
    if (hud_font) SDL_DestroyTexture(hud_font);
    if (letters) SDL_DestroyTexture(letters);
    if (title_credits) SDL_DestroyTexture(title_credits);
    vf3_port_sprites_free(&title_sprites);
    vf3_port_title_card_free(&title_card);
    vf3_port_select_free(&select);
    vf3_port_settings_free(&settings);
    vf3_fighter_view_free(&stage_environment);
    vf3_fighter_view_free(&fight_arena);
    for (unsigned slot = 0; slot < SDL_arraysize(fight_costumes); ++slot)
        vf3_port_costume_free(&fight_costumes[slot]);
    vf3_fighter_raster_free(&fighter_raster);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (window) SDL_DestroyWindow(window);
    SDL_Quit();
done:
    SDL_free(platform_sidecar);
    free(platform_frames);
    vf3_port_moves_free(&moves);
    vf3_native_pose_workspace_destroy(pose_workspace);
    vf3_port_assets_release(&title_records, 1);
    vf3_port_assets_release(fight_assets, sizeof fight_assets / sizeof fight_assets[0]);
    vf3_port_assets_release(&fight_motion, 1);
    vf3_port_assets_release(&roster_motion, 1);
    vf3_asset_pack_close(&pack);
    return result;
}
