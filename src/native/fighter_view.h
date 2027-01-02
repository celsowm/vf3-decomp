/* SDL presentation for the native fighter scene; contains no guest runtime. */
#ifndef VF3_NATIVE_FIGHTER_VIEW_H
#define VF3_NATIVE_FIGHTER_VIEW_H

#include <SDL3/SDL.h>

#include "fight.h"
#include "fight_camera.h"
#include "pol_mesh.h"
#include "terrain_height.h"
#include "title_records.h"

typedef struct vf3_stage_camera vf3_stage_camera;
typedef struct vf3_fighter_translucent_triangle vf3_fighter_translucent_triangle;
typedef struct vf3_d3d11_raster vf3_d3d11_raster;

/* The PVR fog registers of one TA list: FOG_COL_RAM, FOG_DENSITY and the 129
 * points of FOG_TABLE. */
typedef struct {
    uint32_t colour;
    uint16_t density;
    uint8_t table[129];
} vf3_fighter_fog_state;

typedef struct {
    SDL_Texture *texture;
    vf3_d3d11_raster *gpu;
    uint32_t *pixels;
    float *depth;
    int width, height;
    float actor_depth, actor_scale;
    const vf3_stage_camera *camera;
    vf3_fighter_translucent_triangle *translucent;
    size_t translucent_count, translucent_capacity;
    bool fog;          /* apply the Great Wall's PVR table fog */
    const vf3_fighter_fog_state *fog_state; /* NULL = the usual registers */
    uint8_t *shadow;   /* modifier-volume bits, one byte per pixel */
    const float *key_light; /* world light of the fighters; NULL = preview light */
    uint8_t *receiver; /* opaque pixels that take shadows */
    bool receiving;    /* the meshes drawn now are shadow receivers */
    uint8_t mirror;    /* TSP flip bits of the mesh drawn now: 1 = V, 2 = U */
} vf3_fighter_raster;

typedef struct {
    uint32_t *pixels;
    uint32_t width, height;
} vf3_fighter_texture;

enum { VF3_FACE_SLOT_COUNT = 16, VF3_FACE_HIDDEN = 0xff };

typedef struct {
    PolScene scene;
    SDL_Texture **textures;
    SDL_Vertex *vertices;
    int *indices;
    uint32_t *depth_order;
    uint32_t texture_count;
    vf3_fighter_raster *raster;
    vf3_fighter_texture *cpu_textures;
    float *vertex_depth;
    uint32_t shadow_receivers; /* stage model slots that take shadows */
    bool preview_stage_light;
    uint8_t face_slot_by_chain[VF3_FACE_SLOT_COUNT];
    uint8_t face_slot; /* zero selects the default face in slot 1 */
} vf3_fighter_view;

/* ST0C floor models; see the receiver note in docs/re/boot_sdl_intro.md. */
#define VF3_ST0C_SHADOW_RECEIVERS (1u << 0 | 1u << 1 | 1u << 3 | 1u << 6 | 1u << 7)

enum {
    VF3_NATIVE_BONE_COUNT = 23,
    VF3_NATIVE_BONE_MATRIX_FLOATS = 16,
    VF3_NATIVE_ATTACHMENT_COUNT = 18,
    VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS = 16
};

int vf3_fighter_view_init(SDL_Renderer *renderer,
                          const void *pol_data, uint32_t pol_size,
                          const void *tex_data, size_t tex_size,
                          vf3_fighter_view *out);
int vf3_fighter_view_init_raster(SDL_Renderer *renderer,
    const void *pol_data, uint32_t pol_size, const void *tex_data, size_t tex_size,
    vf3_fighter_raster *raster, vf3_fighter_view *out);
int vf3_fighter_view_init_linked(SDL_Renderer *renderer,
    const void *pol_data, uint32_t pol_size, const void *tex_data, size_t tex_size,
    vf3_fighter_raster *raster, const PolLinkNode *nodes, uint32_t node_count,
    vf3_fighter_view *out);
int vf3_fighter_view_init_faces(SDL_Renderer *renderer, const void *pol_data, uint32_t pol_size,
    const void *tex_data, size_t tex_size, vf3_fighter_raster *raster,
    uint32_t face_mask, vf3_fighter_view *out);
int vf3_fighter_raster_init(SDL_Renderer *renderer, int width, int height,
                            vf3_fighter_raster *raster);
bool vf3_fighter_raster_enable_gpu(SDL_Renderer *renderer, vf3_fighter_raster *raster);
/* Call after freeing views and before drawing their replacements. */
void vf3_fighter_raster_forget_textures(vf3_fighter_raster *raster);
void vf3_fighter_raster_clear(vf3_fighter_raster *raster);
/* The registers at TA `ta` once the demo starts fading to white, or NULL while
 * the opening still uses its usual fog. */
const vf3_fighter_fog_state *vf3_opening_fade_fog(uint32_t ta);
/* Coefficient under `state`; NULL selects the opening's usual fog. */
float vf3_fighter_fog_at(const vf3_fighter_fog_state *state, float inverse_depth);

/* Table-fog coefficient for a surface at this reciprocal view depth, and the
 * fog colour it blends toward. */
float vf3_fighter_fog(float inverse_depth);
enum { VF3_FIGHTER_FOG_RED = 0xc0, VF3_FIGHTER_FOG_GREEN = 0x00, VF3_FIGHTER_FOG_BLUE = 0x40 };
/* PVR opaque modifier volumes over what the raster holds so far. Triangles are
 * {x, y, 1/w} in raster pixels. Submit a volume's faces, then close it as an
 * inclusion or exclusion group; apply darkens the resulting area. */
int vf3_fighter_raster_shadow_begin(vf3_fighter_raster *raster);
void vf3_fighter_raster_shadow_triangle(vf3_fighter_raster *raster, const float vertices[3][3]);
void vf3_fighter_raster_shadow_close(vf3_fighter_raster *raster, bool exclude);
void vf3_fighter_raster_shadow_apply(vf3_fighter_raster *raster, float factor);
bool vf3_fighter_raster_present(SDL_Renderer *renderer, vf3_fighter_raster *raster);
void vf3_fighter_raster_free(vf3_fighter_raster *raster);
bool vf3_save_preview_png(SDL_Surface *surface, const char *path);
void vf3_fighter_view_free(vf3_fighter_view *view);
void vf3_fighter_view_draw(SDL_Renderer *renderer, vf3_fighter_view *view,
                           const vf3_native_fighter *fighter,
                           float center_x, float ground_y, float scale);
void vf3_fighter_view_draw_model_slot(SDL_Renderer *renderer,
                                      vf3_fighter_view *view,
                                      const vf3_native_fighter *fighter,
                                      uint32_t slot_index,
                                      float center_x, float ground_y,
                                      float scale);
/* Offline pose preview: apply one captured SH-4 column-major bone matrix,
 * expressed relative to matrix 0's translation, to one POL model slot. */
void vf3_fighter_view_draw_model_bone(
    SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, uint32_t slot_index,
    const float matrices[VF3_NATIVE_BONE_COUNT][VF3_NATIVE_BONE_MATRIX_FLOATS],
    uint32_t bone_index, float center_x, float ground_y, float scale);
/* Apply the same-index row from the actor's 18-entry attachment matrix table.
 * Retail refresh dispatches selector i under matrix row i for the ordinary
 * attachment entries. The root translation is taken from row zero. */
void vf3_fighter_view_draw_model_attachment(
    SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, uint32_t slot_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                   [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    uint32_t attachment_index, float center_x, float ground_y, float scale);
/* Apply scene * attachment[index], using scene * attachment[0] as the actor
 * origin. This mirrors the retail draw helper's matrix composition. */
void vf3_fighter_view_draw_model_attachment_scene(
    SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, uint32_t slot_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                   [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    const float scene_matrix[VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    uint32_t attachment_index, float center_x, float ground_y, float scale);
/* Depth-sort the recovered multi-slot fighter by its transformed POL mesh
 * centers, then draw one mesh at a time with its native attachment matrix. */
int vf3_fighter_view_attachment_mesh_depth(
    const vf3_fighter_view *view, uint32_t mesh_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                   [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    const float scene_matrix[VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    uint32_t attachment_index, float *out_depth);

/* Each pair maps a vertex in the mesh to the corresponding point in a
 * neighboring attachment. A zero point count describes a rigid mesh. */
typedef struct {
    float source[3], target[3];
} vf3_fighter_seam_point;

typedef struct {
    const vf3_fighter_seam_point *points;
    size_t point_count;
    uint32_t target_attachment;
    bool mirror_z;
} vf3_fighter_mesh_seam;

typedef struct {
    vf3_fighter_view *view;
    uint32_t mesh_index, attachment_index;
    float depth;
} vf3_fighter_mesh_draw;

int vf3_fighter_view_queue_mesh(vf3_fighter_mesh_draw *draws,
    size_t *count, size_t capacity, vf3_fighter_view *view,
    uint32_t mesh_index, uint32_t attachment_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], const float scene_matrix[16]);
int vf3_fighter_view_queue_links(vf3_fighter_mesh_draw *draws,
    size_t *count, size_t capacity, vf3_fighter_view *view,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], const float scene_matrix[16]);
int vf3_fighter_view_queue_face(vf3_fighter_mesh_draw *draws,
    size_t *count, size_t capacity, vf3_fighter_view *view,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], const float scene_matrix[16]);
/* Queue the ordinary rigid attachment slots for the supplied body layout.
 * The articulated hands use separate joint chains. */
int vf3_fighter_view_queue_title_parts(vf3_fighter_mesh_draw *draws,
    size_t *count, size_t capacity, vf3_fighter_view *body, vf3_fighter_view *head,
    uint32_t body_start, const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    const float scene_matrix[16]);
int vf3_fighter_view_draw_queued(SDL_Renderer *renderer, const vf3_fighter_mesh_draw *draws,
    size_t count, const vf3_native_fighter *fighter,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], const float scene_matrix[16],
    const vf3_fighter_mesh_seam seams[VF3_NATIVE_ATTACHMENT_COUNT],
    float center_x, float ground_y, float scale);

int vf3_fighter_view_draw_eyes(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    const float scene_matrix[16], unsigned costume, const uint16_t turns[2][2],
    float center_x, float ground_y, float scale);
/* Projection rows map POL-local XYZ1 to screen_x*w, screen_y*w and w.
 * The head is its face, which changes, and the slot of all the rest. */
int vf3_fighter_view_draw_projected_head(vf3_fighter_view *view,
    const float projection[3][4], const float light[4], unsigned costume,
    unsigned face_slot, unsigned rest_slot, float left, float scale);

/* Draw the meshes of one POL slot of a whole-scene view with a projection that
 * already includes the part's offset. */
int vf3_fighter_view_draw_projected_slot(vf3_fighter_view *view,
    const float projection[3][4], const float light[4], unsigned slot,
    float left, float scale);

int vf3_fighter_view_draw_attachment_mesh(
    SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, uint32_t mesh_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                   [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    const float scene_matrix[VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    uint32_t attachment_index, const vf3_fighter_mesh_seam *seam,
    float center_x, float ground_y, float scale);
struct vf3_stage_camera {
    float x, y, z, depth;
    vf3_camera_filter filter;
    vf3_camera_orbit orbit;
    vf3_camera_profile profile;
    unsigned profile_style;
    vf3_camera_motion anchors[2], eye, target;
    float view[16];
    float lens_scale;
    bool tracking;
};

typedef struct {
    float x, y, scale, depth;
} vf3_stage_projection;

typedef struct {
    float x, y, width, height;
    float u_end, v_start, v_end;
    uint8_t texture_page;
    bool nearest;
} vf3_stage_sky_sprite;

enum { VF3_STAGE_SKY_MAX_SPRITES = 8 };
const char *vf3_stage_sky_file(uint8_t stage);
/* At least VF3_STAGE_SKY_MAX_SPRITES entries for ST01, four for other arenas. */
size_t vf3_stage_sky(uint8_t stage, const vf3_camera_filter *camera,
                     float left_edge, float right_edge, vf3_stage_sky_sprite *sprites);
size_t vf3_stage_st01_sky(const vf3_camera_filter *camera, float left_edge, float right_edge,
                          vf3_stage_sky_sprite sprites[VF3_STAGE_SKY_MAX_SPRITES]);
/* ST0C's sky sprites in the retail 640x480 viewport, in submission order. */
size_t vf3_stage_st0c_sky(const vf3_camera_filter *camera,
                         vf3_stage_sky_sprite sprites[4]);
size_t vf3_stage_st09_sky(const vf3_camera_filter *camera,
                         vf3_stage_sky_sprite sprites[4]);
enum { VF3_ST0D_SKY_ROWS = 35 };
size_t vf3_stage_st0d_sky_rows(vf3_stage_sky_sprite tile, uint64_t tick,
    vf3_stage_sky_sprite rows[VF3_ST0D_SKY_ROWS]);

typedef struct {
    const uint8_t *samples;
    const uint8_t *cli;
    size_t cli_size;
    uint8_t stage;
    const vf3_st0b_platform *platforms; /* Borrowed ST0B regions from the current tick. */
} vf3_stage_heightmap;

enum { VF3_ST07_PANEL_COUNT = 14, VF3_ST07_LAST_GLASS_AGE = 16 };
typedef struct {
    uint8_t age[VF3_ST07_PANEL_COUNT];
} vf3_st07_glass;

/* Impacts are the world X/Z roots of actors eligible to break glass. */
void vf3_stage_st07_glass_step(vf3_st07_glass *glass, const float (*impacts)[2], size_t count);
bool vf3_stage_view_draw_st07_glass(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st07_glass *glass);

enum { VF3_ST02_TRACK_COUNT = 3, VF3_ST02_MAX_CARS = VF3_ST02_TRACK_COUNT * 8 };
typedef struct {
    float track_z[VF3_ST02_TRACK_COUNT];
    uint16_t outer_tick, center_tick;
} vf3_st02_trains;

typedef struct {
    float position[3];
    uint16_t yaw;
} vf3_st02_car;

void vf3_stage_st02_trains_init(vf3_st02_trains *trains);
void vf3_stage_st02_trains_reset(vf3_st02_trains *trains);
void vf3_stage_st02_trains_step(vf3_st02_trains *trains);
size_t vf3_stage_st02_car_positions(const vf3_st02_trains *trains, bool center_visible,
    vf3_st02_car cars[VF3_ST02_MAX_CARS]);
bool vf3_stage_view_draw_st02(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st02_trains *trains, const float wall_alpha[2]);

enum { VF3_ST04_SPARK_COUNT = 10 };
typedef struct {
    float position[3];
    float rise, gravity, size, shrink, height_limit, drift;
    uint16_t phase[2];
    int16_t phase_step[2];
} vf3_st04_spark;

typedef struct {
    vf3_st04_spark sparks[VF3_ST04_SPARK_COUNT];
    uint32_t random;
    unsigned next_spawn, spawn_wait, flame_frame;
    bool allow_spawn_wrap;
} vf3_st04_fire;

typedef struct {
    float matrix[16];
    unsigned slot;
} vf3_st04_fire_draw;

void vf3_stage_st04_fire_init(vf3_st04_fire *fire);
void vf3_stage_st04_fire_step(vf3_st04_fire *fire);
size_t vf3_stage_st04_fire_draws(const vf3_st04_fire *fire, const float eye[3],
    vf3_st04_fire_draw draws[VF3_ST04_SPARK_COUNT + 1]);
bool vf3_stage_view_draw_st04(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st04_fire *fire, const float wall_alpha[2]);

enum { VF3_ST05_MAX_LEAVES = 400 };
typedef struct {
    float position[3];
    float velocity[3];
    uint16_t spin;
    uint8_t slot;
    uint8_t frame;
    uint8_t flags;
} vf3_st05_leaf;

typedef struct {
    vf3_st05_leaf leaves[VF3_ST05_MAX_LEAVES];
    size_t count;
    float previous_anchors[2][3][3];
    float query_center[3];
    float query_vector[3];
    float query_amplitude;
    float height_limit;
    uint32_t random;
    uint8_t cooldown, actor_toggle;
} vf3_st05_leaf_system;

size_t vf3_stage_st05_leaf_positions(const vf3_stage_heightmap *terrain, const uint8_t kinds[2],
    vf3_st05_leaf leaves[VF3_ST05_MAX_LEAVES]);
void vf3_stage_st05_leaf_system_init(vf3_st05_leaf_system *system,
    const vf3_stage_heightmap *terrain, const uint8_t kinds[2]);
void vf3_stage_st05_leaf_system_step(vf3_st05_leaf_system *system,
    const vf3_stage_heightmap *terrain, const float actor_anchors[2][3][3]);
bool vf3_stage_view_draw_st05_leaves(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st05_leaf *leaves, size_t count);

enum { VF3_ST0D_SAND_COUNT = 13 };
typedef struct {
    float x, z;
    uint16_t age, ticks, yaw;
    int16_t slot;
    bool initial_bank;
} vf3_st0d_cloud;
typedef struct {
    vf3_st0d_cloud clouds[VF3_ST0D_SAND_COUNT];
} vf3_st0d_sand;

void vf3_stage_st0d_sand_init(vf3_st0d_sand *sand, uint32_t seed);
void vf3_stage_st0d_sand_step(vf3_st0d_sand *sand, const vf3_camera_filter *camera,
    bool hold_inactive);
bool vf3_stage_st0d_cloud_matrix(const vf3_st0d_cloud *cloud,
    const vf3_stage_heightmap *terrain, float matrix[16]);
bool vf3_stage_view_draw_st0d_sand(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_stage_heightmap *terrain, const vf3_st0d_sand *sand);

enum { VF3_ST0D_DUST_CAPACITY = 250 };
typedef struct {
    float position[3], life;
    uint8_t flags;
} vf3_st0d_dust_particle;
typedef struct {
    float shoes[2][3];
    bool above_ground;
} vf3_st0d_dust_actor;
typedef struct {
    vf3_st0d_dust_particle particles[VF3_ST0D_DUST_CAPACITY];
    vf3_st0d_dust_actor actors[2];
    uint32_t random;
    uint16_t capacity, delay;
} vf3_st0d_dust;

void vf3_stage_st0d_dust_init(vf3_st0d_dust *dust, const uint8_t kinds[2]);
void vf3_stage_st0d_dust_step(vf3_st0d_dust *dust, const vf3_stage_heightmap *terrain,
    const float joints[2][3][3]);
uint16_t vf3_stage_st0d_dust_slot(const vf3_st0d_dust_particle *particle);
bool vf3_stage_view_draw_st0d_dust(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st0d_dust *dust);

/* Open the 128-by-128 height grid referenced by the retail CLI header. */
bool vf3_stage_heightmap_open(vf3_stage_heightmap *map, uint8_t stage,
                              const void *data, size_t size);
float vf3_stage_height(const vf3_stage_heightmap *map, float x, float z);
/* Convert an active opening placement to world coordinates on ST0C. */
bool vf3_stage_title_position(const vf3_stage_heightmap *terrain,
    const vf3_title_placement *placement, float position[3]);

/* The fighters' world light in the opening at TA `ta`. */
const float *vf3_opening_key_light(uint32_t ta);

/* Update the two ST0C wall alphas after drawing, using the retail camera test. */
void vf3_st0c_wall_alpha_step(float alpha[2], float camera_x);
void vf3_stage_wall_alpha_step(float alpha[2], uint8_t stage, float camera_x, float camera_z);
/* The eight animated flags of ST0C_E at TA `ta` of the opening's clock. */
bool vf3_stage_view_draw_flags(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, uint32_t ta, const float wall_alpha[2]);
/* Anchors have already converted world Z to camera-space Z. */
vf3_stage_camera vf3_stage_camera_track(vf3_stage_camera camera,
    const vf3_stage_heightmap *terrain, const float anchors[2][3],
    const uint8_t kinds[2], bool snap);
vf3_stage_camera vf3_stage_camera_look_at(const float eye[3], const float target[3], uint16_t lens);
vf3_stage_camera vf3_stage_camera_blend(vf3_stage_camera previous,
    vf3_stage_camera current, float alpha);
vf3_stage_projection vf3_stage_project(const vf3_stage_camera *camera,
                                        float x, float y, float z);
void vf3_stage_fighter_position(const vf3_stage_heightmap *terrain,
    const vf3_native_fighter *fighter, float position[3]);
void vf3_stage_view_draw(SDL_Renderer *renderer, vf3_fighter_view *view,
                         vf3_stage_camera camera);
void vf3_stage_st06_water_slots(uint64_t tick, uint32_t slots[2]);
enum { VF3_ST06_DROPLETS = 1000, VF3_ST06_EMITTERS = 5, VF3_ST06_SPLASH_POOL = 52 };
typedef struct {
    float position[3];
    uint16_t drift;
} vf3_st06_droplet;

typedef struct {
    float position[3], velocity[3];
    uint16_t life;
    uint8_t frame, frame_wait;
    bool long_spray;
} vf3_st06_splash;

typedef struct {
    vf3_st06_splash particles[VF3_ST06_SPLASH_POOL];
    uint16_t count, burst_age, angle, angle_step;
    uint8_t wait, spawn_age;
} vf3_st06_emitter;

typedef struct {
    vf3_st06_droplet droplets[VF3_ST06_DROPLETS];
    vf3_st06_emitter emitters[VF3_ST06_EMITTERS];
    uint16_t drift_angle[10], droplet_count, next_drift;
    uint32_t random;
} vf3_st06_spray;

typedef struct {
    float position[3];
    uint16_t slot;
} vf3_st06_spray_draw;

void vf3_stage_st06_spray_init(vf3_st06_spray *spray, const uint8_t kinds[2], uint16_t yaw);
void vf3_stage_st06_spray_step(vf3_st06_spray *spray, const float eye[3],
    uint16_t yaw, const float wind[2]);
size_t vf3_stage_st06_spray_draws(const vf3_st06_spray *spray, uint16_t yaw,
    vf3_st06_spray_draw draws[VF3_ST06_DROPLETS + VF3_ST06_EMITTERS * VF3_ST06_SPLASH_POOL]);
bool vf3_stage_view_draw_st06(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st06_spray *spray, uint64_t water_tick,
    const float wall_alpha[2]);
bool vf3_stage_view_draw_environment(SDL_Renderer *renderer, vf3_fighter_view *view,
    vf3_stage_camera camera, uint8_t stage, uint64_t tick, const float wall_alpha[2]);
bool vf3_stage_view_draw_st0d_floor(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera);
enum { VF3_ST0B_WATER_DRAWS = 42 };
typedef struct {
    float position[3];
    uint16_t slot, roll;
} vf3_st0b_water_draw;

void vf3_stage_st0b_water_draws(uint64_t tick, vf3_st0b_water_draw draws[VF3_ST0B_WATER_DRAWS]);
bool vf3_stage_view_draw_platforms(SDL_Renderer *renderer, vf3_fighter_view *view,
    vf3_stage_camera camera, const vf3_st0b_platform platforms[VF3_ST0B_PLATFORM_COUNT],
    uint64_t water_tick);

enum { VF3_ST09_BIRD_COUNT = 32 };
typedef struct {
    float position[3], velocity[3];
    uint16_t yaw, flight_age, wait;
    uint8_t phase, perch_side;
    bool flying;
    int8_t call_timer;
} vf3_st09_bird;

typedef struct {
    vf3_st09_bird birds[VF3_ST09_BIRD_COUNT];
    uint32_t random;
    float scare_radius_sq;
    uint8_t takeoff_delay, calling_birds;
} vf3_st09_flock;

void vf3_stage_st09_flock_init(vf3_st09_flock *flock);
/* Fighter roots use world Z. The camera eye uses the opposite Z sign. */
void vf3_stage_st09_flock_step(vf3_st09_flock *flock, const float roots[2][3],
    const float eye[3]);
uint8_t vf3_stage_st09_bird_slot(const vf3_st09_bird *bird);
bool vf3_stage_view_draw_st09_environment(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st09_flock *flock, const float wall_alpha[2]);

enum { VF3_ST0F_SWIMMER_COUNT = 2 };
typedef struct {
    float position[3], velocity[3], local_x, vertical_acceleration;
    uint16_t yaw, pitch, roll;
    int16_t yaw_step;
    uint8_t motion, phase, turn;
} vf3_st0f_swimmer;

typedef struct {
    vf3_st0f_swimmer swimmers[VF3_ST0F_SWIMMER_COUNT];
    uint32_t random;
} vf3_st0f_swimmers;

void vf3_stage_st0f_swimmers_init(vf3_st0f_swimmers *swimmers);
void vf3_stage_st0f_swimmers_step(vf3_st0f_swimmers *swimmers);
uint8_t vf3_stage_st0f_swimmer_pose(const vf3_st0f_swimmer *swimmer, float matrix[16]);
bool vf3_stage_view_draw_st0f_swimmers(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st0f_swimmers *swimmers);
/* Draw a POL model at the stage-object region's column-major transform. */
bool vf3_stage_view_draw_model(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, uint32_t slot, const float region_matrix[16]);

#endif
