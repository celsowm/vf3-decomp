/* Shared support for the native-view replay test, which is split into
 * native_view_support.c (the helpers below), native_view_title.c,
 * native_view_stage.c, native_view_fighter.c, native_view_motion.c and
 * native_view_replay.c (main).  The checks are named after the retail
 * behaviour each one pins; main() picks them by argument. */
#ifndef VF3_TESTS_NATIVE_VIEW_SUPPORT_H
#define VF3_TESTS_NATIVE_VIEW_SUPPORT_H

#include "fighter_view.h"
#include "fight_camera.h"
#include "asset_pack.h"
#include "akira_parts.h"
#include "wolf_parts.h"
#include "matrix.h"
#include "motion_pose.h"
#include "native_port_hud.h"
#include "pose_data.h"
#include "title_records.h"

#include <errno.h>
#include <math.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *data;
    size_t size;
} blob;

#define MAX_PREVIEW_SLOTS 64u

int load(vf3_asset_pack *pack, const char *name, blob *out);
void release(blob *b);
int load_view(SDL_Renderer *renderer, vf3_asset_pack *pack, const char *stem,
              vf3_fighter_raster *raster, vf3_fighter_view *view);
int parse_u32(const char *text, uint32_t *out);
int read_pose_matrices(const char *path,
                       float matrices[VF3_NATIVE_BONE_COUNT][VF3_NATIVE_BONE_MATRIX_FLOATS]);
int has_model_slot(const vf3_fighter_view *view, uint32_t slot);
void draw_slots(SDL_Renderer *renderer, vf3_fighter_view *view,
                const vf3_native_fighter *fighter, const uint32_t *slots,
                size_t slot_count, float center_x, float ground_y, float scale);
size_t collect_model_slots(const vf3_fighter_view *view, uint32_t *slots,
                           size_t capacity);

int check_title_overlay(const char *path);
int check_title_camera(const char *path);
int check_title_placements(const char *path);
int check_title_parts(const char *costume, uint32_t body_start, const char *archive);

int check_st01_camera_filter(void);
int check_st01_heightmap(const vf3_stage_heightmap *terrain);
int check_live_anchors(void);
int check_cinematic_follow(void);
int check_camera_stage_floor(void);
int check_st01_framing(const vf3_stage_heightmap *terrain);
int check_st01_camera_motion(void);
int check_st01_reference_projection(void);
int check_stage_depth(SDL_Renderer *renderer);
int check_st0c_stage(vf3_asset_pack *pack);
int check_st01_sky(void);
int check_st09_sky(void);
int check_st09_birds(const char *path);
int check_st05_leaves(const char *path, const char *archive);
int check_st0f_swimmers(const char *path);
int check_st06_water(const char *path);
int check_st06_spray(const char *path);
int check_st02_trains(const char *path);
int check_st04_fire(const char *path);
int check_st07_glass(void);
int check_st0d_stage(void);
int check_st0d_sand(const char *path, const char *cli_path);
int check_st0d_sand_init(const char *path);
int check_st0d_dust(const char *path, const char *cli_path);
int check_st0b_motion(void);
int check_st0b_water(const char *path);
bool check_st0b_heights(vf3_asset_pack *pack, const char *input_path, bool actor_audit);
bool draw_st0b_platforms(SDL_Renderer *renderer, vf3_fighter_view *view,
                         const char *input_path);
int check_wall_alpha(void);
int check_normal_uv(void);

int check_attachment_projection(SDL_Renderer *renderer);
int check_fighter_assembly(SDL_Renderer *renderer, vf3_asset_pack *pack);
int check_fighter_links(const char *asset, const char *archive, bool parse_meshes);
int check_fight_contacts(const char *archive);

int check_motion_clock(const char *archive, unsigned motion_id);
int check_fight_faces(const char *archive);
int check_fight_gaze(const char *path);
int check_hand_event(void);
int check_hand_turns(void);
int check_hand_matrices(void);

#endif
