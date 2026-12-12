#ifndef VF3_NATIVE_FIGHT_CAMERA_H
#define VF3_NATIVE_FIGHT_CAMERA_H

#include <stdbool.h>
#include <stdint.h>

typedef struct {
    float slope, base, minimum;
} vf3_camera_gain;

typedef struct {
    /* Retail camera coordinates negate world Z. */
    float eye[3], target[3];
    int16_t pitch, yaw;
    uint16_t lens;
    int8_t lens_ticks;
} vf3_camera_filter;

typedef struct {
    float eye[3], target[3];
    vf3_camera_gain eye_gain, target_gain;
    float lens_floor, lens_limit, lens_offset, lens_width, lens_distance;
    bool snap;
} vf3_camera_goal;

typedef struct {
    float position[3], velocity[3];
} vf3_camera_motion;

typedef struct {
    float radius, damping_radius_scale, damping, speed_limit_scale;
    float aligned_acceleration, opposing_acceleration;
} vf3_camera_motion_parameters;

typedef struct {
    float anchor_radius[2], eye_radius, target_radius;
    float orbit_deadband, orbit_speed_scale;
    float eye_height_offset, height_base, minimum_distance;
} vf3_camera_profile;

typedef struct {
    uint32_t flags;
    int16_t frame, previous_frame;
    uint32_t previous_flags;
} vf3_camera_profile_actor;

typedef struct {
    float position[3], attachment_1[3], attachment_10[3];
    uint32_t flags, traits, state;
    int16_t correction_angle;
} vf3_camera_actor;

/* Resolve the vectors at camera +0x7c/+0xc4 from an already selected
 * pair of actor records, as in 0x8C08E68C. Output uses camera-space Z. */
void vf3_native_camera_anchors(const vf3_camera_actor actors[2], uint32_t camera_flags,
                               float anchors[2][3]);

/* Apply the stage/style adjustment at 0x8C0906B6. The random word is the
 * caller's draw for the branch that starts a new style. */
void vf3_native_camera_adjust_profile(vf3_camera_profile *profile, uint8_t stage,
    uint32_t camera_flags, uint32_t common_actor_flags,
    const vf3_camera_profile_actor actors[2], uint32_t random_word,
    unsigned *style, float weight);
vf3_camera_profile vf3_native_camera_normal_profile(void);

/* Apply 0x8C08E910 to one actor anchor, eye or target channel. */
void vf3_native_camera_motion(vf3_camera_motion *motion, const float input[3],
                              const vf3_camera_motion_parameters *parameters,
                              uint32_t flags);

typedef struct {
    float anchor[2][3], filtered_anchor[2][3];
    float yaw, edge_bias;
    uint8_t actor_kind[2], stage;
    bool follow_both, reverse_orbit, reset;
} vf3_camera_framing;

typedef struct {
    float yaw, velocity;
    bool reverse;
} vf3_camera_orbit;

/* The ordinary two-actor orbit update at 0x8C08F8BE. */
void vf3_native_camera_orbit(vf3_camera_orbit *orbit, const float anchors[2][3],
                                  const float eye[3], const float target[3], bool reset,
                                  const vf3_camera_profile *profile);

typedef float (*vf3_camera_ground_height)(const void *context, float x, float z);

/* The normal combat leg of 0x8C08FFD0, with camera-space Z. */
void vf3_native_camera_frame(vf3_camera_framing *framing,
                                  const vf3_camera_filter *camera,
                                  const vf3_camera_profile *profile,
                                  vf3_camera_ground_height ground, const void *context,
                                  float eye[3], float target[3]);

/* Commit camera position, aim angles and lens as in 0x8C08F11C.
 * The caller supplies the goal produced by the preceding camera stages. */
void vf3_native_camera_filter(vf3_camera_filter *camera, const vf3_camera_goal *goal);

/* Commit the eye, aim and lens of the mode-7 transition at 0x8C0C8758.
 * The cinematic director supplies its phase and camera-space destinations. */
void vf3_native_camera_cinematic_follow(vf3_camera_filter *camera, uint32_t *flags,
    unsigned phase, const float eye[3], const float target[3], uint16_t lens);

typedef struct {
    float attachment_10[3];
    uint32_t flags, motion_flags;
    uint16_t heading;
    uint8_t side, motion_phase;
} vf3_cinematic_actor;

typedef struct {
    uint32_t flags;
    uint8_t mode, phase;
} vf3_cinematic_camera;

typedef struct {
    uint32_t flags, round_flags, side_flags;
    uint8_t scene, presentation, result;
    bool wait;
} vf3_cinematic_scene;

/* 0x8C0C8C5C selects the camera's actor pair from the fight's two slots. */
void vf3_native_camera_order(vf3_cinematic_camera *director, uint8_t pair[2],
                             const vf3_cinematic_scene *scene);

/* 0x8C0C8CA4 selects a cinematic mode using the first ordered actor's side. */
void vf3_native_camera_direct(vf3_cinematic_camera *director,
                              const vf3_cinematic_scene *scene, uint8_t side);

/* Mode 7 at 0x8C0C8BE4. The actor pair is already ordered by the director.
 * Both points are in world coordinates. Every phase uses motion_eye to
 * update the proximity flag. Phases 0 and 1 use second_attachment_1. */
void vf3_native_camera_mode7(vf3_camera_filter *camera, vf3_cinematic_camera *director,
    uint32_t scene_flags, bool scene_wait, const vf3_cinematic_actor actors[2],
    const float motion_eye[3], const float second_attachment_1[3]);

/* Mode 23 at 0x8C0C8640 shares mode 7's destinations and follow step. */
void vf3_native_camera_mode23(vf3_camera_filter *camera, vf3_cinematic_camera *director,
    const vf3_cinematic_scene *scene, const vf3_cinematic_actor actors[2],
    const float motion_eye[3], const float second_attachment_1[3]);

/* Rotate and translate as in the ordinary path at 0x8C06D16A. */
void vf3_native_camera_view(const vf3_camera_filter *camera, float matrix[16]);

/* Initialize a camera from authored eye/target points in camera data units. */
vf3_camera_filter vf3_native_camera_look_at(const float eye[3], const float target[3],
                                           uint16_t lens);

#endif
