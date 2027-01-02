#include "native_port_retail.h"

#include <string.h>

#include "fight_camera.h"
#include "matrix.h"

enum { NORMAL_DIFFICULTY = 1, HIPS = 11, LEFT_FOOT = 14, RIGHT_FOOT = 17, HEAD = 1, WAIST = 10 };
#define IN_THE_AIR 0x20000000u

static void keep_sound(void *user, uint32_t number)
{
    vf3_port_retail *retail = user;
    for (unsigned i = 0; i < retail->sound_count; ++i)
        if (retail->sounds[i] == number) return;
    if (retail->sound_count < sizeof retail->sounds / sizeof retail->sounds[0])
        retail->sounds[retail->sound_count++] = number;
}

bool vf3_port_retail_open(vf3_port_retail *retail, const void *program, size_t size)
{
    *retail = (vf3_port_retail){ .program = { program, size }, .difficulty = NORMAL_DIFFICULTY,
                                 .options = { { VF3_RETAIL_HEALTH, VF3_RETAIL_HEALTH }, 1, 0 } };
    if (program && size) retail->core = vf3_retail_fight_create();
    if (retail->core) vf3_retail_fight_sounds(retail->core, keep_sound, retail);
    return retail->core != NULL;
}

void vf3_port_retail_close(vf3_port_retail *retail)
{
    vf3_retail_fight_destroy(retail->core);
    retail->core = NULL;
}

uint8_t vf3_port_retail_pad(uint32_t input)
{
    static const struct { uint32_t input; uint8_t pad; } buttons[] = {
        {VF3_NATIVE_PUNCH, VF3_PAD_PUNCH}, {VF3_NATIVE_KICK, VF3_PAD_KICK},
        {VF3_NATIVE_GUARD, VF3_PAD_GUARD}, {VF3_NATIVE_ESCAPE, VF3_PAD_ESCAPE},
        {VF3_NATIVE_THROW, VF3_PAD_PUNCH | VF3_PAD_GUARD},
        {VF3_NATIVE_MOVE_FWD, VF3_PAD_DOWN}, {VF3_NATIVE_MOVE_BACK, VF3_PAD_UP},
        {VF3_NATIVE_MOVE_LEFT, VF3_PAD_LEFT}, {VF3_NATIVE_MOVE_RIGHT, VF3_PAD_RIGHT}
    };
    unsigned pad = 0;
    for (size_t i = 0; i < sizeof buttons / sizeof buttons[0]; ++i)
        if (input & buttons[i].input) pad |= buttons[i].pad;
    /* A lever cannot point both ways. */
    if ((pad & (VF3_PAD_LEFT | VF3_PAD_RIGHT)) == (VF3_PAD_LEFT | VF3_PAD_RIGHT))
        pad &= ~(unsigned)(VF3_PAD_LEFT | VF3_PAD_RIGHT);
    if ((pad & (VF3_PAD_UP | VF3_PAD_DOWN)) == (VF3_PAD_UP | VF3_PAD_DOWN))
        pad &= ~(unsigned)(VF3_PAD_UP | VF3_PAD_DOWN);
    return (uint8_t)pad;
}

/* The stages' effects, the sounds and the HUD read the match's fighters. */
static void publish(vf3_port_retail *retail, vf3_native_fight *fight)
{
    vf3_native_fighter *fighters[] = {&fight->player, &fight->cpu};
    for (unsigned side = 0; side < 2; ++side) {
        const vf3_retail_view *view = &retail->now[side];
        vf3_native_fighter *fighter = fighters[side];
        fighter->x = view->joints[HIPS][12] / VF3_NATIVE_RING_SCENE_WIDTH + 0.5f;
        fighter->depth = 0.5f - view->joints[HIPS][14] / VF3_NATIVE_RING_SCENE_DEPTH;
        fighter->facing = 1;
        fighter->action = view->state & IN_THE_AIR ? VF3_NATIVE_LAUNCHED :
            view->down ? VF3_NATIVE_KNOCKOUT : VF3_NATIVE_IDLE;
        fighter->health = view->health;
    }
}

static void look(vf3_port_retail *retail)
{
    for (unsigned side = 0; side < 2; ++side) {
        vf3_retail_fight_view(retail->core, side, &retail->now[side]);
        retail->piece_count[side] = vf3_retail_fight_pieces(retail->core, side, retail->pieces[side]);
        vf3_retail_fight_cloth(retail->core, side, &retail->cloth[side]);
    }
}

static void remember(vf3_port_retail *retail)
{
    memcpy(retail->before, retail->now, sizeof retail->before);
    memcpy(retail->earlier, retail->pieces, sizeof retail->earlier);
    memcpy(retail->cloth_before, retail->cloth, sizeof retail->cloth_before);
    memcpy(retail->earlier_count, retail->piece_count, sizeof retail->earlier_count);
}

static void drill(vf3_port_retail *retail, bool fresh)
{
    const vf3_training *training = retail->training;
    vf3_retail_opponent_drill(retail->core, &(vf3_retail_drill){
        training->level, training->attack, training->frequency, fresh});
}

void vf3_port_retail_drill(vf3_port_retail *retail, bool restart)
{
    drill(retail, restart);
    if (restart)
        vf3_retail_opponent_start(&retail->cpu, retail->core, 1, retail->difficulty, retail->rank);
}

static void begin_round(vf3_port_retail *retail, vf3_native_fight *fight)
{
    retail->last.number = (uint8_t)fight->round_number;
    retail->last.sudden_death = fight->sudden_death;
    vf3_retail_fight_after(retail->core, &retail->last, retail->team);
    vf3_retail_fight_round(retail->core, retail->kinds, retail->costumes, fight->timer_frames);
    vf3_retail_opponent_start(&retail->cpu, retail->core, 1, retail->difficulty, retail->rank);
    retail->decided = false;
    retail->sound_count = 0;
    retail->outside = 0;
    fight->ready_frames = retail->training ? 0 : VF3_PORT_READY_FRAMES;
    look(retail);
    remember(retail);
    publish(retail, fight);
}

bool vf3_port_retail_begin(vf3_port_retail *retail, const vf3_port_retail_match *match,
                           vf3_native_fight *fight)
{
    const vf3_stage_heightmap *terrain = match->terrain;
    const vf3_retail_files files = {
        .program = retail->program, .mothead = match->mothead, .pack = match->pack,
        .ground = { terrain->cli, terrain->cli_size }, .stage = terrain->stage
    };
    if (!vf3_retail_fight_load(retail->core, &files)) return false;
    memcpy(retail->kinds, match->kinds, sizeof retail->kinds);
    memcpy(retail->costumes, match->costumes, sizeof retail->costumes);
    for (unsigned side = 0; side < 2; ++side)
        if (!vf3_retail_fight_costume(retail->core, side, &match->bodies[side])) return false;
    retail->rank = match->rank;
    vf3_retail_fight_set(retail->core, &retail->options);
    vf3_retail_fight_training(retail->core, retail->training != NULL);
    if (retail->training) drill(retail, true);
    vf3_retail_fight_rafts(retail->core, terrain->platforms);
    begin_round(retail, fight);
    return true;
}

void vf3_port_retail_combination(const vf3_port_retail *retail, unsigned side, unsigned *hits,
                                 unsigned *damage)
{
    enum { COMBINATION = 0x224A, JUGGLE_HITS = 0x201D, THROW_HITS = 0x2365 };
    const uint8_t *ram = vf3_retail_fight_memory(retail->core)->ram;
    const uint8_t *attacker = ram + (vf3_retail_fighter(side) - VF3_RAM_BASE);
    const uint8_t *victim = ram + (vf3_retail_fighter(side ^ 1u) - VF3_RAM_BASE);
    uint16_t points;
    memcpy(&points, attacker + COMBINATION, sizeof points);
    *damage = points;
    *hits = (unsigned)victim[JUGGLE_HITS] + victim[THROW_HITS];
}

/* A training fight has no end: the clock stands, and who leaves the ring
 * starts again with the other a moment later. */
static void train(vf3_port_retail *retail, vf3_native_fight *fight, uint8_t pad)
{
    enum { OUTSIDE_FIELDS = 120, COMBINATION = 0x224A };
    const uint8_t *ram = vf3_retail_fight_memory(retail->core)->ram;
    uint16_t damage[2];
    for (unsigned side = 0; side < 2; ++side)
        memcpy(&damage[side], ram + (vf3_retail_fighter(side) - VF3_RAM_BASE) + COMBINATION, sizeof damage[side]);
    vf3_training_count(retail->training, pad, damage);
    retail->training->reached = (uint8_t)retail->cpu.env.adaptive_level;
    fight->round_started = 0;
    fight->hitstop_tick = false;
    fight->hitstop_remaining = 0;
    retail->outside += retail->now[0].out || retail->now[1].out || retail->outside;
    /* The game's own clock must not run out either. */
    if (retail->outside > OUTSIDE_FIELDS || !--fight->timer_frames) {
        fight->timer_frames = fight->round_time_frames;
        begin_round(retail, fight);
        fight->round_started = 1;
        return;
    }
    publish(retail, fight);
}

void vf3_port_retail_step(vf3_port_retail *retail, vf3_native_fight *fight, uint32_t input,
                          const uint32_t *opponent_input, const vf3_stage_heightmap *terrain,
                          uint16_t camera_yaw)
{
    vf3_retail_fight *core = retail->core;
    remember(retail);
    vf3_retail_fight_rafts(core, terrain->platforms);
    vf3_retail_fight_camera(core, camera_yaw);
    uint8_t pads[2] = {0};
    if (!fight->ready_frames) {
        pads[0] = vf3_port_retail_pad(input);
        pads[1] = opponent_input ? vf3_port_retail_pad(*opponent_input)
                                 : vf3_retail_opponent_pad(&retail->cpu, core);
    }
    retail->sound_count = 0;
    vf3_retail_fight_step(core, pads);
    look(retail);

    if (retail->training) {
        train(retail, fight, pads[0]);
        return;
    }
    vf3_native_played_round round;
    for (unsigned side = 0; side < 2; ++side) {
        round.health[side] = retail->now[side].health;
        round.out[side] = retail->now[side].out;
        round.down[side] = retail->now[side].down && !round.out[side];
    }
    vf3_native_fight_step_played(fight, input, &round);
    if (fight->round_started) {
        if (!retail->team || fight->round_number == 1u) begin_round(retail, fight);
        return;
    }
    if (fight->phase != VF3_NATIVE_FIGHT && !retail->decided) {
        retail->decided = true;
        const int winner = fight->round_winner > 0 ? 0 : fight->round_winner < 0 ? 1 : 2;
        retail->last = (vf3_retail_bout){
            .winner = (uint8_t)winner,
            .health = (uint16_t)(winner < 2 ? SDL_max(round.health[winner], 0) : 0),
            .seconds = (uint16_t)(fight->timer_frames / 60u),
            .knockout = fight->round_result == VF3_NATIVE_RESULT_KNOCKOUT
        };
        vf3_retail_fight_decide(core, fight->round_winner > 0 ? 0 : fight->round_winner < 0 ? 1 : -1,
                                vf3_cpu_random(&retail->cpu.env.seed));
    }
    publish(retail, fight);
}

void vf3_port_retail_camera(const vf3_port_retail *retail, vf3_stage_camera *camera,
                            const vf3_stage_heightmap *terrain, uint16_t gaze[2][2][2], bool reset,
                            const vf3_port_retail_effects *effects)
{
    static const unsigned leaf_joints[] = {LEFT_FOOT, RIGHT_FOOT, HEAD};
    static const unsigned dust_joints[] = {LEFT_FOOT, RIGHT_FOOT, HIPS};
    vf3_camera_actor actors[2];
    float dust[2][3][3];
    size_t loads = 0;
    for (unsigned i = 0; i < 2; ++i) {
        const vf3_retail_view *view = &retail->now[i];
        actors[i] = (vf3_camera_actor){ .flags = view->flags, .traits = view->traits,
            .state = view->flags2, .correction_angle = view->face_angle };
        for (unsigned axis = 0; axis < 3; ++axis) {
            const float mirror = axis == 2 ? -1.0f : 1.0f;
            actors[i].position[axis] = view->position[axis];
            actors[i].attachment_1[axis] = view->joints[HEAD][12 + axis];
            actors[i].attachment_10[axis] = view->joints[WAIST][12 + axis];
            for (unsigned j = 0; j < 3; ++j) {
                dust[i][j][axis] = view->joints[dust_joints[j]][12 + axis];
                if (effects->leaves)
                    effects->leaves[i][j][axis] = mirror * view->joints[leaf_joints[j]][12 + axis];
            }
        }
        /* A fighter's weight rests on the feet: 0x0C0A985E's table. */
        static const float weight[] = {79, 75, 55, 66, 65, 111, 48, 101, 63, 200, 61, 47, 230};
        const unsigned kind = retail->kinds[i];
        if (!effects->loads || (view->state & IN_THE_AIR) || kind >= sizeof weight / sizeof weight[0])
            continue;
        const float mass = weight[kind] < 100.0f ? weight[kind] : 100.0f;
        for (unsigned foot = 0; foot < 2; ++foot) {
            vf3_st0b_load *load = &effects->loads[loads++];
            memcpy(load->position, view->joints[leaf_joints[foot]] + 12, sizeof load->position);
            load->force = mass * 0.5f * -0x1.61e4f6p-9f;
        }
    }
    if (effects->load_count) *effects->load_count = loads;
    if (effects->dust) vf3_stage_st0d_dust_step(effects->dust, terrain, dust);
    if (reset) memset(gaze, 0, sizeof(uint16_t[2][2][2]));
    for (unsigned i = 0; i < 2; ++i)
        vf3_native_eye_gaze_step(retail->now[i].joints[HEAD], &retail->now[i ^ 1u].joints[HEAD][12],
                                 retail->costumes[i], retail->now[i].down, gaze[i]);
    float anchors[2][3];
    vf3_native_camera_anchors(actors, 0, anchors);
    *camera = vf3_stage_camera_track(*camera, terrain, anchors, retail->kinds, reset);
}

void vf3_port_retail_pose(const vf3_port_retail *retail, unsigned side, float alpha,
                          float joints[VF3_RETAIL_JOINTS][16])
{
    for (unsigned i = 0; i < VF3_RETAIL_JOINTS; ++i)
        for (unsigned j = 0; j < 16; ++j) {
            const float from = retail->before[side].joints[i][j];
            joints[i][j] = from + (retail->now[side].joints[i][j] - from) * alpha;
        }
}

void vf3_port_retail_cloth(const vf3_port_retail *retail, unsigned side, float alpha,
                           vf3_retail_cloth *cloth)
{
    const vf3_retail_cloth *from = &retail->cloth_before[side];
    unsigned points = 0;
    *cloth = retail->cloth[side];
    for (unsigned i = 0; i < cloth->panels; ++i) points += cloth->count[i];
    for (unsigned i = 0; i < points; ++i)
        for (unsigned k = 0; k < 6; ++k)
            cloth->points[i][k] = from->points[i][k] + (cloth->points[i][k] - from->points[i][k]) * alpha;
}

bool vf3_port_retail_piece(const vf3_port_retail *retail, unsigned side, unsigned index, float alpha,
                           vf3_retail_piece *piece)
{
    if (index >= retail->piece_count[side]) return false;
    *piece = retail->pieces[side][index];
    const vf3_retail_piece *from = &retail->earlier[side][index];
    /* One that has just come out has no place to come from. */
    if (retail->earlier_count[side] != retail->piece_count[side] || from->model != piece->model) return true;
    for (unsigned i = 0; i < 16; ++i)
        piece->matrix[i] = from->matrix[i] + (piece->matrix[i] - from->matrix[i]) * alpha;
    return true;
}
