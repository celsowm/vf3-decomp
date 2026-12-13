/* Column-major affine math shared by the native motion and renderer paths. */
#ifndef VF3_NATIVE_MATRIX_H
#define VF3_NATIVE_MATRIX_H

#include <stdbool.h>
#include <stdint.h>

void vf3_native_matrix_identity(float out[16]);
void vf3_native_matrix_multiply(const float left[16], const float right[16],
                                float out[16]);
void vf3_native_matrix_transform_point(const float matrix[16],
                                       const float point[3], float out[3]);
void vf3_native_matrix_translate_local(const float matrix[16],
                                       const float offset[3], float out[16]);
void vf3_native_matrix_scale_axes(const float matrix[16],
                                  float x, float y, float z, float out[16]);

/* Apply 16-bit-turn rotations in the recovered Z-then-Y-then-X order. */
int vf3_native_matrix_euler_z_y_x(uint16_t z, uint16_t y, uint16_t x,
                                 float out[16]);

/* Apply the recovered Z-Y-X turns to `base`, then keep the translation from
 * `translation_source`. This ports the D480 + D4E6 helper pair used by the
 * aim-frame builders. The fourth matrix row/column follows the composed
 * basis; only translation elements 12..14 are preserved. */
int vf3_native_matrix_apply_euler_keep_translation(
    const float base[16], uint16_t z, uint16_t y, uint16_t x,
    const float translation_source[16], float out[16]);

/* Native port of 0x8C09D9EA. Reset to the identity and compose
 * Ry(yaw), Rz(fields[0]), Ry(fields[1]) and Rx(fields[2]), with zero
 * translation. This is the root-orientation builder; the translation
 * elements 12..14 are zero and element 15 is 1. */
int vf3_native_root_orientation(uint16_t yaw, const uint16_t fields[3],
                                float out[16]);

/* Native port of 0x8C09DA1E. Compose the owner Y turn, the three input turns
 * (Z, Y, then X), and preserve the input matrix's translation. The final X
 * turn adds the owner's second turn to input_angles[2], modulo 65536. */
int vf3_native_matrix_pose_angles(const float translation_source[16],
                                  int16_t owner_y, int16_t owner_x,
                                  const uint16_t input_angles[3],
                                  float out[16]);

/* Native port of 0x8C09DC34. Build the heading/pitch basis from the input
 * triple, then compose it after `base`. `xz_length` receives sqrt(x*x+y*y);
 * `inverse_length` receives 1/sqrt(x*x+y*y+z*z). Values below the game's
 * 1e-7 threshold produce zero reciprocals/lengths. */
int vf3_native_matrix_unit_triple(const float base[16], const float triple[3],
                                  float out[16], float *xz_length,
                                  float *inverse_length);

/* Retail eyes use signed 16-bit turns about Y and -Z. */
void vf3_native_eye_matrix(const float head[16], unsigned costume, unsigned side,
                            const uint16_t turns[2], float out[16]);
void vf3_native_eye_gaze_step(const float head[16], const float target[3],
                              unsigned costume, bool neutral, uint16_t turns[2][2]);

enum { VF3_NATIVE_HAND_FINGERS = 5, VF3_NATIVE_HAND_LINKS = 3,
       VF3_NATIVE_HAND_PARTS = 1 + VF3_NATIVE_HAND_FINGERS * VF3_NATIVE_HAND_LINKS,
       VF3_NATIVE_HAND_TURN_COUNT = 26 };

typedef struct {
    float origin[VF3_NATIVE_HAND_FINGERS][3];
    float length[VF3_NATIVE_HAND_FINGERS][VF3_NATIVE_HAND_LINKS - 1];
} vf3_native_hand_geometry;

typedef struct {
    int16_t x, z, y, middle_y, tip_y;
} vf3_native_finger_turns;

typedef struct {
    float phase, step;
    int16_t start[VF3_NATIVE_HAND_TURN_COUNT];
    int16_t target[VF3_NATIVE_HAND_TURN_COUNT];
    int16_t current[VF3_NATIVE_HAND_TURN_COUNT];
} vf3_native_hand_blend;

/* Start from the current angles. Pose 0–31 interpolates the two actor
 * endpoints and pose 32–35 selects one of four authored presets. */
bool vf3_native_hand_pose_start(vf3_native_hand_blend *hand, uint8_t pose,
    uint16_t duration, const int16_t endpoints[2][VF3_NATIVE_HAND_TURN_COUNT],
    const int16_t presets[4][VF3_NATIVE_HAND_TURN_COUNT]);

/* Advance a normalized hand blend and evaluate its signed angle fields. */
bool vf3_native_hand_turns_step(float *phase, float step,
    const int16_t start[VF3_NATIVE_HAND_TURN_COUNT],
    const int16_t target[VF3_NATIVE_HAND_TURN_COUNT], int16_t out[VF3_NATIVE_HAND_TURN_COUNT]);

/* Output the palm, then three consecutive transforms for each finger.
 * Each finger starts from the supplied wrist basis. */
void vf3_native_hand_matrices(const float wrist[16], const vf3_native_hand_geometry *geometry,
    const vf3_native_finger_turns turns[VF3_NATIVE_HAND_FINGERS], bool mirrored,
    float out[VF3_NATIVE_HAND_PARTS][16]);

#endif
