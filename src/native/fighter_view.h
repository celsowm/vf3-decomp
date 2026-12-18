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
/* Projection rows map POL-local XYZ1 to screen_x*w, screen_y*w and w. */
int vf3_fighter_view_draw_projected_head(vf3_fighter_view *view,
    const float projection[3][4], const float light[4], unsigned costume,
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
size_t vf3_stage_st01_sky(const vf3_camera_filter *camera, float left_edge, float right_edge,
                          vf3_stage_sky_sprite sprites[VF3_STAGE_SKY_MAX_SPRITES]);
/* ST0C's sky sprites in the retail 640x480 viewport, in submission order. */
size_t vf3_stage_st0c_sky(const vf3_camera_filter *camera,
                         vf3_stage_sky_sprite sprites[4]);

typedef struct {
    const uint8_t *samples;
    uint8_t stage;
    const vf3_st0b_platform *platforms; /* Borrowed ST0B regions from the current tick. */
} vf3_stage_heightmap;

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
bool vf3_stage_view_draw_platforms(SDL_Renderer *renderer, vf3_fighter_view *view,
    vf3_stage_camera camera, const vf3_st0b_platform platforms[VF3_ST0B_PLATFORM_COUNT]);
/* Draw a POL model at the stage-object region's column-major transform. */
bool vf3_stage_view_draw_model(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, uint32_t slot, const float region_matrix[16]);

#endif
