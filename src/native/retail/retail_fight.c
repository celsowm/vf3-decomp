/* Sets up the game's memory and runs the fight's tasks in the game's order. */
#include "retail_fight.h"

#include "fighter_core.h"
#include "fighter_cloth.h"
#include "fighter_hat.h"
#include "fighter_pieces.h"
#include "fighter_hair.h"
#include "move_task.h"

#include <stdlib.h>

enum {
    PROGRAM = 0x0C010000, PROGRAM_SIZE = 0x1F0000,
    MOTHEAD = 0x0C300000, PACK = 0x0C400000, GROUND = 0x0CBCE800,
    TASK_BLOCKS = 0x0C250000,  /* free memory for the tasks around the fighters */
    FIRST_BLOCK = 0x0C29BB9C, LAST_BLOCK = 0x0C29BBFC,
    OUTLINES = 0x0C119B78,     /* halves: how far before this each stage's walls are */
    STAGE_RECORDS = 0x0C110B88, /* 0x40 bytes each, the flags first */
    CLOTH_TASK_B = 0x0C29BBE0,
    WIN_ROWS = 0x0C102E34,     /* six rows, a motion for each character */
    ROUND_OPTION = 0x0C11E50E, ROUND_LENGTHS = 0x0C10BDBC, /* in 64 frames */
    GRAVITY = 0x3B32674F,      /* per frame, a float */
    PHASE_FIGHT = 0x00400000,
    PHASE_OVER = 0x00200000,
    MODE_NORMAL = 0x01000000,
    EVENT_TRAINING = 0x00020000, EVENT_TEAM = 4, EVENT_SUDDEN_DEATH = 0x08000000,
    RAFT_TASK = 0x0C29BBC8, RAFT_OBJECT = 0x94, RAFTS = 0xD4, RAFT_SIZE = 0xB0,
    HATS = 0x6C, HATS_BLOCK = 0x4000, LYING_COUNT = 0x14, /* in the same task */
    HAND = 0x20C8, HAND_SIZE = 0xB4, HAND_TARGET = 52, HAND_NOW = 104,
    HAND_PHASE = 0x9C, HAND_STEP = 0xA0
};

struct vf3_retail_fight {
    vf3_retail g;
    size_t mothead_size;
    vf3_move_env input;
    unsigned ticks; /* of the whole round */
    uint16_t health[2];
    int winner;
    unsigned choice;
    bool celebrated;
    bool training;
    uint32_t events; /* what kind of round comes next */
    uint16_t left;   /* health of the last round's winner */
    uint8_t stays;   /* that winner; 2 for nobody */
    uint8_t *body[2]; /* ROB_xxx.POL of each costume */
    size_t body_size[2];
};

vf3_retail *vf3_retail_fight_memory(vf3_retail_fight *fight) { return &fight->g; }
uint32_t vf3_retail_fighter(unsigned side) { return side ? FIGHTER_B : FIGHTER_A; }

vf3_retail_fight *vf3_retail_fight_create(void)
{
    vf3_retail_fight *fight = calloc(1, sizeof *fight);
    if (!fight) return NULL;
#ifdef VF3_PAGED_RAM
    fight->g.ram = vf3_pages[1];
#else
    fight->g.ram = calloc(1, VF3_RAM_SIZE);
#endif
    fight->winner = -1;
    fight->health[0] = fight->health[1] = VF3_RETAIL_HEALTH;
    fight->stays = 2;
    if (fight->g.ram) return fight;
    free(fight);
    return NULL;
}

void vf3_retail_fight_destroy(vf3_retail_fight *fight)
{
    if (!fight) return;
#ifndef VF3_PAGED_RAM
    free(fight->g.ram);
#endif
    free(fight->body[0]);
    free(fight->body[1]);
    free(fight);
}

bool vf3_retail_fight_costume(vf3_retail_fight *fight, unsigned side, const vf3_retail_file *body)
{
    free(fight->body[side]);
    fight->body[side] = body->size ? malloc(body->size) : NULL;
    fight->body_size[side] = fight->body[side] ? body->size : 0;
    if (!fight->body[side]) return false;
    memcpy(fight->body[side], body->data, body->size);
    return true;
}

void vf3_retail_fight_sounds(vf3_retail_fight *fight,
                             void (*sound)(void *user, uint32_t request), void *user)
{
    fight->g.sound = sound;
    fight->g.user = user;
}

/* On paged memory the files are already where they belong, and the fight's own
 * pages are empty. */
static bool load(vf3_retail *g, uint32_t address, uint32_t end, const vf3_retail_file *file)
{
#ifdef VF3_PAGED_RAM
    (void)g;
    return file->size && file->size <= end - address;
#endif
    if (!file->data || !file->size || file->size > end - address) return false;
    memcpy(ram_at(g, address), file->data, file->size);
    return true;
}

static uint32_t wall_angle(void *user, const uint8_t *self)
{
    vf3_retail_fight *fight = user;
    const uint32_t f = self == ram_at(&fight->g, FIGHTER_A) ? FIGHTER_A : FIGHTER_B;
    return (uint32_t)fighter_wall(&fight->g, f).angle;
}

bool vf3_retail_fight_load(vf3_retail_fight *fight, const vf3_retail_files *files)
{
    vf3_retail *g = &fight->g;
#ifndef VF3_PAGED_RAM
    memset(g->ram, 0, VF3_RAM_SIZE);
#endif
    if (!load(g, PROGRAM, PROGRAM + PROGRAM_SIZE, &files->program)
        || !load(g, MOTHEAD, PACK, &files->mothead)
        || !load(g, PACK, GROUND, &files->pack)
        || !load(g, GROUND, VF3_RAM_BASE + VF3_RAM_SIZE, &files->ground) || files->ground.size < 8u)
        return false;
    fight->mothead_size = files->mothead.size;
    w32(g, 0x0C29BEB4u, GROUND + u32(g, GROUND));
    w32(g, 0x0C1B9610u, GROUND + u32(g, GROUND + 4u));
    uint32_t block = TASK_BLOCKS;
    for (uint32_t at = FIRST_BLOCK; at <= LAST_BLOCK; at += 4u) {
        if (at == 0x0C29BBDCu) continue;
        w32(g, at, block);
        block += 0x8000u;
    }
    /* This block starts where the contact keeps two words of its own. */
    w32(g, CLOTH_TASK_B, u32(g, CLOTH_TASK_B) + 0x1000u);
    w32(g, u32(g, RAFT_TASK) + HATS, u32(g, RAFT_TASK) + HATS_BLOCK);
    w32(g, G_PLAYER_A, FIGHTER_A);
    w32(g, G_PLAYER_B, FIGHTER_B);
    w32(g, G_MOTHEAD, MOTHEAD);
    w32(g, G_PACK, PACK);
    w32(g, 0x0C29BA30u, 1); /* everything is loaded */
    w32(g, G_MODE, MODE_NORMAL);
    w32(g, G_GRAVITY, GRAVITY);
    w32(g, 0x0C29BD74u, 1);
    w32(g, 0x0C29BB60u, 1); /* this version's long ponytails, set when it starts */

    const uint32_t stage = files->stage & 15u, record = STAGE_RECORDS + 0x40u * stage;
    w8(g, G_STAGE, stage);
    w32(g, u32(g, G_VIEW) + 0x3C4u, OUTLINES - u16(g, OUTLINES + 2u * stage));
    w32(g, 0x0C29C160u, record);
    w32(g, G_STAGE_FLAGS, u32(g, record));
    return true;
}

/* 0x0C0C7E1C without the loading it starts. */
static void place(vf3_retail *g, unsigned side, uint32_t character, uint32_t costume, uint32_t health)
{
    const uint32_t f = vf3_retail_fighter(side);
    /* One unit from the middle, facing it, along the stage's own line. */
    const uint32_t yaw = u16(g, u32(g, 0x0C29C160u) + 50u);
    float x = side ? 1.0f : -1.0f, z = 0.0f;
    turn_pair(yaw, &x, &z);
    memset(ram_at(g, f), 0, FIGHTER_SIZE);
    w32(g, f, 1);
    w8(g, f + F_SIDE, side);
    wf(g, f + F_X, x);
    wf(g, f + F_HIPS, x);
    wf(g, f + F_Z, z);
    wf(g, f + F_HIPS_Z, z);
    const float height = ground_height(g, x, -z);
    wf(g, f + F_Y, height);
    wf(g, f + F_HIPS_Y, height);
    w16(g, f + F_ANGLE, yaw + (side ? 0x4000u : 0xC000u));
    w8(g, f + F_COSTUME, costume);
    w8(g, f + F_CHARACTER, character);
    w32(g, f + 0x1BB8u, 0x80000000u >> character);
    w16(g, f + 0xFFAu, health);
    w16(g, f + F_HEALTH, health);
    w8(g, f + 0x23A6u, character);
    w32(g, f + F_RING, 4);                /* stands inside the ring */
    w32(g, f + F_MARKS, 0x10000000u);     /* forget the input history */
}

void vf3_retail_fight_set(vf3_retail_fight *fight, const vf3_retail_options *options)
{
    fight->health[0] = options->health[0];
    fight->health[1] = options->health[1];
    w16(&fight->g, ROUND_OPTION, options->time_limit);
    w8(&fight->g, 0x0C11E518u, options->recovery);
}

void vf3_retail_fight_after(vf3_retail_fight *fight, const vf3_retail_bout *last, bool team)
{
    vf3_retail *g = &fight->g;
    fight->events = (team ? EVENT_TEAM : 0u) | (last->sudden_death ? EVENT_SUDDEN_DEATH : 0u);
    fight->stays = team ? last->winner : 2;
    fight->left = last->health;
    w8(g, 0x0C29BCE0u, last->number);
    w8(g, 0x0C29BCDDu, last->winner);
    w8(g, 0x0C29BCDCu, !last->knockout);
    w16(g, 0x0C29C172u, last->health);
    w32(g, 0x0C29C120u, (uint32_t)last->seconds << 6);
}

void vf3_retail_fight_training(vf3_retail_fight *fight, bool on) { fight->training = on; }

void vf3_retail_fight_round(vf3_retail_fight *fight, const uint8_t kinds[2],
                            const uint8_t costumes[2], unsigned ticks)
{
    vf3_retail *g = &fight->g;
    const fight_float last = fight_float_begin();
    fight->winner = -1;
    fight->celebrated = false;
    memset(&fight->input, 0, sizeof fight->input);
    w32(g, G_PHASE, PHASE_FIGHT);
    w32(g, G_EVENTS, fight->training ? EVENT_TRAINING : fight->events);
    w32(g, G_PAUSE, 0);
    w32(g, 0x0C29BB64u, 0); /* nobody speaks */
    w32(g, G_CLOCK, ticks);
    fight->ticks = ticks;
    place(g, 0, kinds[0], costumes[0], fight->health[0]);
    place(g, 1, kinds[1], costumes[1], fight->health[1]);
    /* Without recovery the record still holds what was left. */
    if (fight->stays < 2u) w16(g, vf3_retail_fighter(fight->stays) + F_HEALTH, fight->left);
    create_fighter(g, FIGHTER_A);
    create_fighter(g, FIGHTER_B);
    begin_contact(g, u32(g, 0x0C29BBA0u));
    w32(g, u32(g, RAFT_TASK) + LYING_COUNT, 0);
    hats_begin(g);
    hair_begin(g, FIGHTER_A, 0);
    hair_begin(g, FIGHTER_B, 0);
    hair_step(g);
    for (unsigned side = 0; side < 2u; ++side) {
        cloth_begin(g, vf3_retail_fighter(side), fight->body[side], fight->body_size[side]);
        cloth_step(g, vf3_retail_fighter(side));
    }
    fight_float_end(last);
}

void vf3_retail_fight_camera(vf3_retail_fight *fight, uint16_t yaw)
{
    w16(&fight->g, u32(&fight->g, G_VIEW) + F_ANGLE, yaw);
}

void vf3_retail_fight_rafts(vf3_retail_fight *fight,
                            const vf3_st0b_platform rafts[VF3_ST0B_PLATFORM_COUNT])
{
    vf3_retail *g = &fight->g;
    const uint32_t task = u32(g, RAFT_TASK);
    w32(g, task + RAFT_OBJECT, rafts ? task : 0u);
    for (uint32_t i = 0; rafts && i < VF3_ST0B_PLATFORM_COUNT; ++i) {
        const uint32_t raft = task + RAFTS + RAFT_SIZE * i;
        for (uint32_t j = 0; j < 16u; ++j) wf(g, raft + 4u * j, rafts[i].matrix[j]);
        for (uint32_t j = 0; j < 2u; ++j) wf(g, raft + 0x98u + 4u * j, rafts[i].size_xz[j]);
        for (uint32_t j = 0; j < 3u; ++j) wf(g, raft + 0xA0u + 4u * j, rafts[i].origin[j]);
    }
}

static void read_pad(vf3_retail_fight *fight, uint32_t f, uint32_t other, uint32_t pad)
{
    vf3_retail *g = &fight->g;
    vf3_move_env *env = &fight->input;
    w8(g, f + F_PAD, pad);
    env->image = ram_at(g, PROGRAM);
    env->image_size = PROGRAM_SIZE;
    env->motion = ram_at(g, MOTHEAD);
    env->motion_size = fight->mothead_size;
    env->self = ram_at(g, f);
    env->other = ram_at(g, other);
    env->game_flags = u32(g, G_PHASE);
    env->stage_flags = u32(g, G_STAGE_FLAGS);
    /* The scripts only ask how long the round has been going, by the length of
     * the option's rounds; these can be longer. */
    env->course = (uint16_t)u16(g, ROUND_OPTION);
    env->clock = (u32(g, ROUND_LENGTHS + 4u * env->course) << 6) - (fight->ticks - u32(g, G_CLOCK));
    env->wall_angle = wall_angle;
    env->user = fight;
    vf3_move_task(env, (uint16_t)u16(g, u32(g, G_VIEW) + F_ANGLE));
}

/* The drawing code moves the fingers; 0x0C0B1C92's path does it here. */
static void move_hands(vf3_retail *g, uint32_t f)
{
    for (uint32_t hand = f + HAND; hand < f + HAND + 2u * HAND_SIZE; hand += HAND_SIZE) {
        float phase = f32(g, hand + HAND_PHASE);
        int16_t from[VF3_NATIVE_HAND_TURN_COUNT], to[VF3_NATIVE_HAND_TURN_COUNT];
        int16_t now[VF3_NATIVE_HAND_TURN_COUNT];
        if (!(phase < 1.0f)) continue;
        for (uint32_t i = 0; i < VF3_NATIVE_HAND_TURN_COUNT; ++i) {
            from[i] = (int16_t)s16(g, hand + 2u * i);
            to[i] = (int16_t)s16(g, hand + HAND_TARGET + 2u * i);
        }
        if (!vf3_native_hand_turns_step(&phase, f32(g, hand + HAND_STEP), from, to, now)) continue;
        wf(g, hand + HAND_PHASE, phase);
        for (uint32_t i = 0; i < VF3_NATIVE_HAND_TURN_COUNT; ++i)
            w16(g, hand + HAND_NOW + 2u * i, (uint16_t)now[i]);
    }
}

/* 0x0C0A93F8 draws one of six motions for the winner. */
static void celebrate(vf3_retail_fight *fight)
{
    vf3_retail *g = &fight->g;
    if (fight->winner < 0 || fight->celebrated) return;
    const uint32_t f = vf3_retail_fighter((unsigned)fight->winner);
    if (u8(g, f + F_ACTION_KIND) != 1u) return;
    const uint32_t row = u32(g, WIN_ROWS + 4u * (fight->choice % 6u));
    w32(g, f + F_NEXT_REQUEST, u16(g, row + 2u * u8(g, f + F_CHARACTER)));
    fight->celebrated = true;
}

void vf3_retail_fight_decide(vf3_retail_fight *fight, int winner, unsigned choice)
{
    w32(&fight->g, G_PHASE, PHASE_OVER);
    fight->winner = winner;
    fight->choice = choice;
    fight->celebrated = false;
}

void vf3_retail_fight_step(vf3_retail_fight *fight, const uint8_t pads[2])
{
    vf3_retail *g = &fight->g;
    const fight_float last = fight_float_begin();
    const bool runs = (u32(g, G_PHASE) & PHASE_FIGHT) != 0;
    w8(g, 0x0C29B881u, 0); /* the sounds of this frame */
    read_pad(fight, FIGHTER_A, FIGHTER_B, runs ? pads[0] : 0u);
    read_pad(fight, FIGHTER_B, FIGHTER_A, runs ? pads[1] : 0u);
    celebrate(fight);
    run_fighter(g, FIGHTER_A);
    run_fighter(g, FIGHTER_B);
    run_contact(g, u32(g, 0x0C29BBA0u));
    run_pair(g);
    hats_step(g);
    move_hands(g, FIGHTER_A);
    move_hands(g, FIGHTER_B);
    hair_step(g);
    cloth_step(g, FIGHTER_A);
    cloth_step(g, FIGHTER_B);
    if (runs) w32(g, G_CLOCK, u32(g, G_CLOCK) - 1u);
    fight_float_end(last);
}

static uint8_t face_slot(const vf3_retail *g, uint32_t f)
{
    const uint32_t face = u16(g, f + 0x2232u), table = u32(g, f + F_TABLE);
    if (face == u16(g, table + 0x28u)) return 14;
    for (uint32_t i = 0; i < 4u; ++i)
        if (face == u16(g, table + 0x2Au + 2u * i)) return (uint8_t)(4u + i);
    return 1;
}

typedef struct {
    vf3_retail_piece *pieces;
    unsigned count;
    unsigned costume;
} piece_list;

static void keep_piece(void *user, uint32_t model, const float matrix[16])
{
    piece_list *list = user;
    vf3_fighter_piece loaded; /* like the program, which passes over what it has not: 0xEE0 */
    if (list->count == VF3_RETAIL_PIECES || !vf3_fighter_piece_find(list->costume, model, &loaded)) return;
    vf3_retail_piece *piece = &list->pieces[list->count++];
    piece->model = model;
    memcpy(piece->matrix, matrix, sizeof piece->matrix);
}

void vf3_retail_fight_cloth(const vf3_retail_fight *fight, unsigned side, vf3_retail_cloth *cloth)
{
    const vf3_retail *g = &fight->g;
    unsigned used = 0;
    cloth_panel panel;
    for (cloth->panels = 0; cloth->panels < VF3_RETAIL_PANELS
         && cloth_get(g, vf3_retail_fighter(side), cloth->panels, &panel); ++cloth->panels) {
        cloth->count[cloth->panels] = (uint16_t)panel.count;
        for (uint32_t i = 0; i < panel.count && used < VF3_RETAIL_CLOTH_POINTS; ++i, ++used)
            for (uint32_t k = 0; k < 6u; ++k)
                cloth->points[used][k] = f32(g, panel.points + i * CLOTH_VERTEX_SIZE + 4u * k);
    }
}

unsigned vf3_retail_fight_pieces(vf3_retail_fight *fight, unsigned side,
                                 vf3_retail_piece pieces[VF3_RETAIL_PIECES])
{
    piece_list list = { pieces, 0, u8(&fight->g, vf3_retail_fighter(side) + F_COSTUME) };
    hair_draw(&fight->g, vf3_retail_fighter(side), keep_piece, &list);
    accessories_draw(&fight->g, vf3_retail_fighter(side), keep_piece, &list);
    hat_draw(&fight->g, vf3_retail_fighter(side), keep_piece, &list);
    hat_shadow_draw(&fight->g, vf3_retail_fighter(side), keep_piece, &list);
    return list.count;
}

void vf3_retail_fight_view(const vf3_retail_fight *fight, unsigned side, vf3_retail_view *view)
{
    const vf3_retail *g = &fight->g;
    const uint32_t f = vf3_retail_fighter(side);
    for (uint32_t i = 0; i < VF3_RETAIL_JOINTS; ++i)
        for (uint32_t j = 0; j < 16u; ++j) view->joints[i][j] = f32(g, f + 0x180u + 64u * i + 4u * j);
    for (uint32_t i = 0; i < 2u; ++i) {
        const uint32_t hand = f + HAND + i * HAND_SIZE;
        view->hands[i] = (vf3_native_hand_blend){ .phase = 1.0f };
        for (uint32_t j = 0; j < VF3_NATIVE_HAND_TURN_COUNT; ++j)
            view->hands[i].current[j] = (int16_t)s16(g, hand + HAND_NOW + 2u * j);
    }
    for (uint32_t i = 0; i < 3u; ++i) view->position[i] = f32(g, f + F_X + 4u * i);
    view->ground = f32(g, f + F_GROUND);
    view->state = u32(g, f);
    view->flags = u32(g, f + F_FLAGS);
    view->flags2 = u32(g, f + F_FLAGS2);
    view->traits = u32(g, f + 0x18C4u);
    view->face_angle = (int16_t)s16(g, f + F_FACE_ANGLE);
    view->angle = (uint16_t)u16(g, f + F_BODY_ANGLE);
    view->motion = (uint16_t)u16(g, f + F_MOTION);
    view->frame = (uint16_t)u16(g, f + F_FRAME);
    view->length = (uint16_t)u16(g, f + F_LENGTH);
    view->action = (uint8_t)u8(g, f + F_ACTION_KIND);
    view->face = face_slot(g, f);
    view->health = s16(g, f + F_HEALTH);
    view->down = (view->state & S_KO) != 0 || view->health <= 0;
    view->out = (view->state & S_RING_OUT) != 0;
}
