#ifndef VF3_NATIVE_PORT_TITLE_H
#define VF3_NATIVE_PORT_TITLE_H

#include "native_port_assets.h"
#include "fighter_view.h"
#include "motion_pose.h"
#include "pose_data.h"
#include "retail/retail_fight.h"
#include "title_records.h"
#include <SDL3/SDL.h>

enum { TITLE_PAIR_COUNT = 6, TITLE_FIRST_TA = 149, TITLE_COSTUME_COUNT = 26, TITLE_DURAL_KIND = 9, TITLE_DURAL_BODY_START = 6 };
enum { TITLE_CLOTH_NODES = 8, TITLE_CLOTH_HEADER_BYTES = 8, TITLE_CLOTH_RECORD_BYTES = 84,
       TITLE_CLOTH_ROW = 1 };
enum { TITLE_HEAD_HEADER_BYTES = 8, TITLE_HEAD_RECORD_BYTES = 72, TITLE_BODY_SLOT = 0x8000 };
enum { TITLE_FACE_HEADER_BYTES = 8, TITLE_FACE_ROW_BYTES = 4 };

typedef struct {
    const char *suffix;
    uint8_t kind, pair, body_start; /* of the rigid parts */
    uint16_t idle;
} title_costume;
extern const title_costume title_costumes[TITLE_COSTUME_COUNT];

typedef struct {
    vf3_fighter_view body, head;
    vf3_fighter_mesh_draw *draws;
    size_t capacity;
    unsigned body_start;
} title_costume_view;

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
    title_costume_view costumes[TITLE_COSTUME_COUNT];
    loaded_asset motions[TITLE_PAIR_COUNT];
    MtFile mt[TITLE_PAIR_COUNT];
    loaded_asset collision, motion_events;
    vf3_stage_heightmap terrain;
    void *travel_data;
    vf3_title_travel travel;
    loaded_asset head_parts, cloth_parts, shadows, faces;
    title_cloth_view cloth[TITLE_COSTUME_COUNT];
    title_actor_state actors[2];
    size_t pair;
    unsigned tick;
} title_cast;

uint32_t vf3_title_head_word(const unsigned char *record);
uint32_t vf3_title_cloth_record_bytes(const unsigned char *record);
bool vf3_title_load_head_parts(const char *archive, loaded_asset *parts);
bool vf3_title_load_cloth_track(const char *archive, loaded_asset *parts);
bool vf3_title_load_shadows(const char *archive, loaded_asset *shadows);
bool vf3_title_draw_shadows(vf3_fighter_raster *raster, const loaded_asset *shadows, uint64_t ta);
bool vf3_title_load_travel(const char *archive, const vf3_title_data *data, title_cast *cast);
bool vf3_title_load_cast(SDL_Renderer *renderer, const vf3_asset_pack *pack,
    vf3_fighter_raster *raster, const vf3_title_data *data, title_cast *cast);
bool vf3_port_costume_load(SDL_Renderer *renderer, const vf3_asset_pack *pack,
    vf3_fighter_raster *raster, unsigned costume, uint32_t face_mask, bool fight,
    title_costume_view *view);
void vf3_port_costume_free(title_costume_view *view);
bool vf3_port_costume_draw(SDL_Renderer *renderer, title_costume_view *view,
    unsigned costume, const vf3_native_fighter *fighter,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], vf3_stage_projection root,
    uint8_t face_slot, const uint16_t eye_turns[2][2], bool eyes_submitted);
bool vf3_port_costume_draw_hands(SDL_Renderer *renderer, vf3_fighter_view *body,
    const vf3_native_fighter *fighter, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    vf3_stage_projection root, const vf3_native_hand_blend hands[2]);
/* Moves the loose panels of a costume loaded with them; the next draw shows it. */
void vf3_port_costume_move_cloth(title_costume_view *view, const vf3_retail_cloth *cloth);
/* One piece that hangs from the fighter, by the program's number. */
bool vf3_port_costume_draw_piece(SDL_Renderer *renderer, title_costume_view *view, unsigned costume,
    const vf3_native_fighter *fighter, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    vf3_stage_projection root, uint32_t model, const float matrix[16]);
bool vf3_port_draw_fight_headwear(SDL_Renderer *renderer, vf3_fighter_view *head, unsigned costume,
    const vf3_native_fighter *fighter, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    vf3_stage_projection root);
void vf3_title_free_cast(title_cast *cast);
bool vf3_title_pair_time(const vf3_title_data *data, const vf3_title_travel *travel,
    uint64_t fields, size_t *pair, uint16_t *local_time);
bool vf3_title_sample_camera(const vf3_title_data *data, size_t pair, uint16_t time,
    vf3_stage_camera *camera);
bool vf3_title_sample_cast(const vf3_title_data *data, title_cast *cast,
    vf3_native_pose_workspace *workspace, size_t pair, uint16_t time);
bool vf3_title_draw_actor(SDL_Renderer *renderer, vf3_fighter_raster *raster,
    title_cast *cast, vf3_native_pose_workspace *workspace,
    const vf3_stage_camera *camera, uint16_t time, uint64_t ta, unsigned actor,
    float pose_fraction, bool trace);

#endif
