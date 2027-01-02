/* The game's own fight (src/native/retail) behind the port's match, camera and
 * picture.  It needs 1ST_READ.BIN; without it the port plays its preview. */
#ifndef VF3_NATIVE_PORT_RETAIL_H
#define VF3_NATIVE_PORT_RETAIL_H

#include "fight.h"
#include "fighter_view.h"
#include "retail/retail_fight.h"
#include "retail/retail_opponent.h"
#include "training.h"

/* The start of a round: its number, "Ready" and "Go" at the end. */
enum { VF3_PORT_READY_FRAMES = 108, VF3_PORT_SAY_ROUND = 80, VF3_PORT_SAY_READY = 43 };

typedef struct {
    vf3_retail_fight *core;  /* NULL: the preview plays */
    vf3_retail_file program;
    vf3_retail_opponent cpu;
    vf3_retail_view now[2], before[2];
    vf3_retail_piece pieces[2][VF3_RETAIL_PIECES], earlier[2][VF3_RETAIL_PIECES];
    unsigned piece_count[2], earlier_count[2];
    vf3_retail_cloth cloth[2], cloth_before[2];
    uint8_t kinds[2], costumes[2], difficulty;
    vf3_retail_options options;
    int8_t rank;             /* the fight of the ladder, from 1 */
    bool decided;
    bool team;               /* each round brings other fighters: begin again when one starts */
    vf3_retail_bout last;    /* how the last round went */
    vf3_training *training;  /* of a training match; NULL in the others */
    unsigned outside;        /* fields since somebody left the ring */
    uint32_t sounds[16];     /* asked for in the last frame */
    unsigned sound_count;
} vf3_port_retail;

typedef struct {
    vf3_retail_file mothead, pack, bodies[2]; /* ROB_xxx.POL of each costume */
    const vf3_stage_heightmap *terrain;
    uint8_t kinds[2], costumes[2];
    int8_t rank;
} vf3_port_retail_match;

/* `program` is borrowed and has to outlive it. */
bool vf3_port_retail_open(vf3_port_retail *retail, const void *program, size_t size);
void vf3_port_retail_close(vf3_port_retail *retail);

/* Loads a pair and a stage and starts a round of the match in `fight`. */
bool vf3_port_retail_begin(vf3_port_retail *retail, const vf3_port_retail_match *match,
                           vf3_native_fight *fight);
/* One frame of the match.  Without an opponent's input the game's CPU plays. */
void vf3_port_retail_step(vf3_port_retail *retail, vf3_native_fight *fight, uint32_t input,
                          const uint32_t *opponent_input, const vf3_stage_heightmap *terrain,
                          uint16_t camera_yaw);

/* The training page was left; `restart` when the opponent has to begin anew. */
void vf3_port_retail_drill(vf3_port_retail *retail, bool restart);

/* The combination that `side` has landed last. */
void vf3_port_retail_combination(const vf3_port_retail *retail, unsigned side, unsigned *hits,
                                 unsigned *damage);

/* Port input to the game's pad byte. */
uint8_t vf3_port_retail_pad(uint32_t input);

/* What the stages' effects follow; the unused ones are NULL. */
typedef struct {
    vf3_st0b_load *loads;
    size_t *load_count;
    vf3_st0d_dust *dust;
    float (*leaves)[3][3];
} vf3_port_retail_effects;

void vf3_port_retail_camera(const vf3_port_retail *retail, vf3_stage_camera *camera,
                            const vf3_stage_heightmap *terrain, uint16_t gaze[2][2][2], bool reset,
                            const vf3_port_retail_effects *effects);

/* The joints to draw, `alpha` of the way from the last frame to this one. */
void vf3_port_retail_pose(const vf3_port_retail *retail, unsigned side, float alpha,
                          float joints[VF3_RETAIL_JOINTS][16]);
/* The same for one of its hanging pieces; false after the last. */
bool vf3_port_retail_piece(const vf3_port_retail *retail, unsigned side, unsigned index, float alpha,
                           vf3_retail_piece *piece);
/* And for its loose panels. */
void vf3_port_retail_cloth(const vf3_port_retail *retail, unsigned side, float alpha,
                           vf3_retail_cloth *cloth);

#endif
