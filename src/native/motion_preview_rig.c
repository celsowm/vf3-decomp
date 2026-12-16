/* Native MT pose playback and diagnostic bind rig.
 *
 * The SDL fight uses vf3_native_fight_motion_pose in motion_pose.c.
 * The bind tables and motion_pose_fields entry below remain available to
 * the offline diagnostic tools.
 *
 * The two ends this module connects are both validated:
 *
 *   1.  vf3_native_motion_eval_pose_fields() (src/native/motion.c) evaluates
 *       one motion from an extracted MT*.BIN asset at a Q8 phase and returns
 *       the 42 halfword pose fields the guest writes at actor+0x1F50.
 *   2.  vf3_native_akira_draw() / vf3_native_wolf_draw() (src/native/
 *       akira_parts.c, wolf_parts.c) render the fighter's 18 POL attachment
 *       rows, each driven by a column-major 4x4 matrix (row 0 defines the
 *       actor origin whose translation the draw subtracts as root).
 *
 * The diagnostic bind rig is approximate. A multi-track comparison of
 * captured row-relative rotations proves four group/parent relationships:
 * rows 2/0, 5/4, 6/0 and 9/8 follow pose groups 3, 5, 6 and 8 respectively in
 * Z-Y-X order. The other row/group assignments and most bind transforms are
 * still inferred; the preview remains diagnostic rather than a verified
 * fighter pose.
 *
 * What the guest does pin down:
 *   * 0x8C09D9EA (the root orientation, ported readable as
 *     src/fight/readable/root_orientation.c) reads actor+0x1F50, +0x1F52
 *     and +0x1F54 - the first three pose fields - as angles, composing
 *     Ry(yaw at +0x1E), Rz(field0), Ry(field1) and Rx(field2) post-multiply
 *     into XMTRX.  vf3_native_root_orientation() in src/native/matrix.c
 *     mirrors that chain and matches the guest's FSCA sine table to
 *     9e-8 on a mixed-angle case (tests/native_matrix_replay.c).  It is a
 *     verified primitive, but it is NOT row 0's final matrix: the captured
 *     row-0 matrices do not match this intermediate, which the aim-frame
 *     producer in 0x8C09EAF2 transforms further - so the rig below still
 *     uses its authored bind rotation for row 0 until that producer is
 *     ported;
 *   * the evaluator flips the sign of every third output channel of the
 *     whole 63-channel block, so the 42 fields group as 14 turn triples and
 *     the third component is the angle the FSCA path consumes;
 *   * the repo's recovered turn helpers use 16-bit turns, 65536 units to a
 *     revolution (vf3_native_matrix_euler_z_y_x).
 *
 * What remains inferred here:
 *   * the other pose-group-to-row links and the complete attachment hierarchy;
 *   * the bind skeletons below - standing mannequins built from each
 *     character's own POL mesh bounds, not from captured state.  Every part
 *     is authored around its joint in its own local frame; the table says
 *     where the joint sits at rest, which way the part's local axes point,
 *     which row is its parent where not measured, and how far its mesh has to slide to meet the
 *     joint. Akira and Jacky have different proportions, so each character
 *     carries its own table.
 *
 * Composition, per row:
 *
 *     world[i] = world[parent] * bind_local[i] * anim[i]
 *     draw[i]  = world[i] * T(shift[i])
 *
 * with bind_local = inverse(bind_world[parent]) * bind_world[i] and anim the
 * row's Euler triple.  At all-zero fields every anim is the identity and the
 * figure stands in the bind pose.  The draw shift is applied after the pose
 * because it is a modelling gap in the POL mesh (Akira's forearm begins 0.049
 * local units past its elbow, the shin 0.023 past its knee), not part of the
 * joint hierarchy.  Row 0 carries no shift, so matrices[0][12..14] stays the
 * pelvis origin the renderer subtracts as root.
 *
 * Geometry sources (POL units).  Akira: ROB_AKI/ROB_WO2 slot 50 torso, MKAO
 * slot 3 head, slots 51/54 shoulder markers, 52/55 upper arms, 53/56
 * forearms, 57/58 hip markers, 59/61 thighs, 60/62 shins, and 35/36 shoes.
 * Jacky: ROB_WO2 slots 50-62 and MKAO_WO2 slot 3, same roles.
 * Change the tables (and only the tables) to tune the mannequins.
 */
#include "motion_pose.h"

#include "aim_math.h"
#include "matrix.h"
#include "motion_vectors.h"
#include "pose_data.h"
#include "pose_orchestration.h"

#include "pose_callees.h"
#include "vec_lerp21.h"

#include <fenv.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

typedef enum {
    REST_IDENTITY = 0,
    REST_TORSO,       /* local x -> world y, y -> z, z -> x (cyclic) */
    REST_HEAD,        /* local z -> world y, x -> -z (face to camera)  */
    REST_MIRROR_Y,    /* left limbs: local x -> -x, z -> -z (Ry 180)   */
    REST_LEG,         /* local x -> world -y, y -> x, z -> z (Rz -90)  */
    REST_PELVIS,      /* local x points down, y forward, z to the side */
    REST_FOOT,        /* local x -> z, z -> -x (Ry -90)                */
} motion_rest;

typedef struct {
    int8_t parent;      /* row index, -1 for the renderer root, -2 empty */
    int8_t triple;      /* 0..13 pose triple, -1 static                  */
    uint8_t rest;       /* motion_rest                                   */
    float joint[3];     /* bind joint in scene space (y up)              */
    float shift[3];     /* draw-only geometry shift, part-local          */
} motion_bone;

/* Set the knee inside the thigh's end so the two meshes overlap when bent. */
static const motion_bone MOTION_BONES_AKIRA[VF3_NATIVE_ATTACHMENT_COUNT] = {
    /* row 0: torso / actor root; its origin is the pelvis centre */
    { -1,  0, REST_TORSO,       { 0.0f,    0.72f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    /* row 1: head - MKAO slot 3 */
    {  0,  1, REST_HEAD,        { 0.0f,    1.100f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    /* row 2: measured row-0 offset (.28, 0, .12) in torso-local axes. */
    {  0,  3, REST_IDENTITY,    { 0.12f,   1.00f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    /* row 3: right upper arm - ROB slot 52 */
    {  2,  3, REST_IDENTITY,    { 0.17f,   1.07f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    /* row 4: right forearm + hand - ROB slot 53, starts 0.049 past elbow */
    {  3,  4, REST_IDENTITY,    { 0.37f,   1.07f,  0.0f }, { -0.049f, 0.0f, 0.0f } },
    /* row 5 is a real pivot: captured parent-local bind offset is +0.25 X. */
    {  4,  5, REST_IDENTITY,    { 0.62f,   1.07f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    /* row 6: measured mirrored row-0 offset; captured bind rotation is identity. */
    {  0,  6, REST_IDENTITY,    { -0.12f,  1.00f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    /* row 7: left upper arm - ROB slot 55 */
    {  6,  6, REST_MIRROR_Y,    { -0.17f,  1.07f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    /* row 8: left forearm + hand - ROB slot 56, starts 0.049 past elbow */
    {  7,  7, REST_MIRROR_Y,    { -0.37f,  1.07f,  0.0f }, { -0.049f, 0.0f, 0.0f } },
    /* row 9 is mirrored with row 8; captured parent-local bind offset is +0.25 X. */
    {  8,  8, REST_IDENTITY,    { -0.62f,  1.07f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    /* row 10: right hip pivot - ROB slot 57 marker */
    {  0,  8, REST_IDENTITY,    { 0.10f,   0.829f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    /* row 11: left hip pivot / pelvis shell - ROB slot 58 */
    {  0,  9, REST_IDENTITY,    { -0.10f,  0.829f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    /* row 12: right thigh - ROB slot 59 */
    { 10, 10, REST_LEG,         { 0.10f,   0.829f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    /* row 13: right shin + foot - ROB slot 60, starts 0.023 past knee */
    { 12, 11, REST_LEG,         { 0.10f,   0.475f, 0.0f }, { -0.023f, 0.0f, 0.0f } },
    /* Shoe origin is 0.44 units down the shin, in both captured rigs. */
    { 13, -1, REST_FOOT,        { 0.10f,   0.035f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    /* row 15: left thigh - ROB slot 61 */
    { 11, 12, REST_LEG,         { -0.10f,  0.829f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    /* row 16: left shin + foot - ROB slot 62, starts 0.023 past knee */
    { 15, 13, REST_LEG,         { -0.10f,  0.475f, 0.0f }, { -0.023f, 0.0f, 0.0f } },
    { 16, -1, REST_FOOT,        { -0.10f,  0.035f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
};

/* Jacky: hip 0.78, knee 0.448. His thigh mesh
 * begins 0.067 past the hip and his shin 0.051 past the knee, so the joints
 * sit lower than Akira's to keep the same silhouette connected. */
static const motion_bone MOTION_BONES_JACKY[VF3_NATIVE_ATTACHMENT_COUNT] = {
    { -1,  0, REST_TORSO,       { 0.0f,    0.72f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    {  0,  1, REST_HEAD,        { 0.0f,    1.160f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    {  0,  3, REST_IDENTITY,    { 0.13f,   1.02f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    {  2,  3, REST_IDENTITY,    { 0.16f,   1.10f,  0.0f }, { -0.031f, 0.0f, 0.0f } },
    {  3,  4, REST_IDENTITY,    { 0.33f,   1.10f,  0.0f }, { -0.022f, 0.0f, 0.0f } },
    {  4,  5, REST_IDENTITY,    { 0.60f,   1.10f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    {  0,  6, REST_IDENTITY,    { -0.13f,  1.02f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    {  6,  6, REST_MIRROR_Y,    { -0.16f,  1.10f,  0.0f }, { -0.031f, 0.0f, 0.0f } },
    {  7,  7, REST_MIRROR_Y,    { -0.33f,  1.10f,  0.0f }, { -0.022f, 0.0f, 0.0f } },
    {  8,  8, REST_IDENTITY,    { -0.60f,  1.10f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    {  0,  8, REST_IDENTITY,    { 0.10f,   0.78f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    {  0,  9, REST_PELVIS,      { 0.0f,    0.81f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    { 10, 10, REST_LEG,         { 0.10f,   0.78f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    { 12, 11, REST_LEG,         { 0.10f,   0.448f, 0.0f }, { -0.051f, 0.0f, 0.0f } },
    { 13, -1, REST_FOOT,        { 0.10f,   0.008f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
    { 11, 12, REST_LEG,         { -0.10f,  0.78f,  0.0f }, { 0.0f, 0.0f, 0.0f } },
    { 15, 13, REST_LEG,         { -0.10f,  0.448f, 0.0f }, { -0.051f, 0.0f, 0.0f } },
    { 16, -1, REST_FOOT,        { -0.10f,  0.008f, 0.0f }, { 0.0f, 0.0f, 0.0f } },
};

/* Build one rest orientation (the part-local -> scene rotation at bind). */
static void build_rest(uint8_t rest, float out[16])
{
    vf3_native_matrix_identity(out);
    switch (rest) {
    case REST_TORSO:
        /* columns: x->(0,1,0), y->(0,0,1), z->(1,0,0) */
        out[0] = 0.0f; out[1] = 1.0f; out[2] = 0.0f;
        out[4] = 0.0f; out[5] = 0.0f; out[6] = 1.0f;
        out[8] = 1.0f; out[9] = 0.0f; out[10] = 0.0f;
        break;
    case REST_HEAD:
        /* Face local +x toward the camera (-z), local +z up.
         * columns: x->(0,0,-1), y->(-1,0,0), z->(0,1,0) */
        out[0] = 0.0f; out[1] = 0.0f; out[2] = -1.0f;
        out[4] = -1.0f; out[5] = 0.0f; out[6] = 0.0f;
        out[8] = 0.0f; out[9] = 1.0f; out[10] = 0.0f;
        break;
    case REST_MIRROR_Y:
        /* Ry(180): x->(-1,0,0), z->(0,0,-1) */
        out[0] = -1.0f; out[10] = -1.0f;
        break;
    case REST_LEG:
        /* Rz(-90): x->(0,-1,0), y->(1,0,0) */
        out[0] = 0.0f; out[1] = -1.0f;
        out[4] = 1.0f; out[5] = 0.0f;
        break;
    case REST_PELVIS:
        out[0] = 0.0f; out[1] = -1.0f;
        out[5] = 0.0f; out[6] = -1.0f;
        out[8] = 1.0f; out[10] = 0.0f;
        break;
    case REST_FOOT:
        /* Ry(-90): x->(0,0,1), z->(-1,0,0) */
        out[0] = 0.0f; out[2] = 1.0f;
        out[8] = -1.0f; out[10] = 0.0f;
        break;
    default:
        break;
    }
}

/* Inverse of a rigid transform: R^T and -R^T t (column-major). */
static void matrix_invert_rigid(const float matrix[16], float out[16])
{
    float inverse[16];
    vf3_native_matrix_identity(inverse);
    inverse[0] = matrix[0];
    inverse[1] = matrix[4];
    inverse[2] = matrix[8];
    inverse[4] = matrix[1];
    inverse[5] = matrix[5];
    inverse[6] = matrix[9];
    inverse[8] = matrix[2];
    inverse[9] = matrix[6];
    inverse[10] = matrix[10];
    for (size_t row = 0; row < 3u; ++row)
        inverse[12u + row] = -(matrix[row * 4u + 0u] * matrix[12] +
                               matrix[row * 4u + 1u] * matrix[13] +
                               matrix[row * 4u + 2u] * matrix[14]);
    memcpy(out, inverse, sizeof inverse);
}

static void turns_for_row(const motion_bone *bone,
                          const int16_t pose_fields[VF3_NATIVE_POSE_FIELDS],
                          float anim[16])
{
    if (bone->triple < 0) {
        vf3_native_matrix_identity(anim);
        return;
    }
    const size_t field = (size_t)bone->triple * 3u;
    vf3_native_matrix_euler_z_y_x((uint16_t)pose_fields[field + 0],
                                  (uint16_t)pose_fields[field + 1],
                                  (uint16_t)pose_fields[field + 2], anim);
}

int vf3_native_motion_pose(
    const vf3_native_motion_stream *stream,
    int32_t phase,
    vf3_native_motion_rig rig,
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT][VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS])
{
    float channels[VF3_NATIVE_MOTION_CHANNELS];
    uint16_t pose_fields[VF3_NATIVE_POSE_FIELDS];
    int16_t signed_fields[VF3_NATIVE_POSE_FIELDS];
    if (!stream || !matrices)
        return -1;
    if (vf3_native_motion_eval_pose_fields(stream, phase, channels,
                                           pose_fields) != 0)
        return -2;
    for (size_t i = 0; i < VF3_NATIVE_POSE_FIELDS; ++i)
        signed_fields[i] = (int16_t)pose_fields[i];
    return vf3_native_motion_pose_fields(signed_fields, rig, matrices);
}

static int build_pose(const int16_t *pose_fields, const float (*turns)[3],
    vf3_native_motion_rig rig,
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT][VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS])
{
    const motion_bone *bones;
    float bind_world[VF3_NATIVE_ATTACHMENT_COUNT][16];
    float bind_local[VF3_NATIVE_ATTACHMENT_COUNT][16];
    float world[VF3_NATIVE_ATTACHMENT_COUNT][16];
    if ((!pose_fields && !turns) || !matrices)
        return -1;
    if (rig == VF3_NATIVE_MOTION_RIG_AKIRA)
        bones = MOTION_BONES_AKIRA;
    else if (rig == VF3_NATIVE_MOTION_RIG_JACKY)
        bones = MOTION_BONES_JACKY;
    else
        return -1;

    /* The bind pose is constant for the whole call; derive each row's local
     * transform once so the per-frame path only multiplies. */
    for (uint32_t row = 0; row < VF3_NATIVE_ATTACHMENT_COUNT; ++row) {
        const motion_bone *bone = &bones[row];
        build_rest(bone->rest, bind_world[row]);
        bind_world[row][12] = bone->joint[0];
        bind_world[row][13] = bone->joint[1];
        bind_world[row][14] = bone->joint[2];
        if (bone->parent >= 0) {
            float inverse_parent[16];
            matrix_invert_rigid(bind_world[bone->parent], inverse_parent);
            vf3_native_matrix_multiply(inverse_parent, bind_world[row],
                                       bind_local[row]);
        } else {
            memcpy(bind_local[row], bind_world[row], sizeof bind_local[row]);
        }
    }

    for (uint32_t row = 0; row < VF3_NATIVE_ATTACHMENT_COUNT; ++row) {
        const motion_bone *bone = &bones[row];
        float anim[16], posed[16];
        if (bone->parent == -2) {
            vf3_native_matrix_identity(world[row]);
            vf3_native_matrix_identity(matrices[row]);
            continue;
        }
        if (turns) {
            /* Pose controls are in the standing character's axes. Convert
             * those rotations to each part's own local coordinate system. */
            float basis[16], inverse[16], rotation[16], offset[16];
            build_rest(bone->rest, basis);
            matrix_invert_rigid(basis, inverse);
            const float turn = 65536.0f / 360.0f;
            vf3_native_matrix_euler_z_y_x((uint16_t)(int)(turns[row][2] * turn),
                (uint16_t)(int)(turns[row][1] * turn), (uint16_t)(int)(turns[row][0] * turn), rotation);
            vf3_native_matrix_multiply(rotation, basis, offset);
            vf3_native_matrix_multiply(inverse, offset, anim);
        } else {
            turns_for_row(bone, pose_fields, anim);
        }
        vf3_native_matrix_multiply(bind_local[row], anim, posed);
        if (bone->parent >= 0)
            vf3_native_matrix_multiply(world[bone->parent], posed, world[row]);
        else
            memcpy(world[row], posed, sizeof world[row]);
        vf3_native_matrix_translate_local(world[row], bone->shift,
                                          matrices[row]);
    }
    return 0;
}

int vf3_native_motion_pose_fields(const int16_t fields[VF3_NATIVE_POSE_FIELDS],
    vf3_native_motion_rig rig, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16])
{
    return build_pose(fields, NULL, rig, matrices);
}

static float pose_envelope(float frame, float peak, float end)
{
    const float weight = fmaxf(0.0f, fminf(frame / peak, (end - frame) / (end - peak)));
    return weight * weight * (3.0f - 2.0f * weight);
}

int vf3_native_preview_pose(const vf3_native_fighter *fighter,
    float clock, float *height, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16])
{
    if (!fighter || !height || !isfinite(clock)) return -1;
    const float breath = sinf(clock * 0.085f);
    const float frame = (float)fighter->pose_frame;
    float turns[VF3_NATIVE_ATTACHMENT_COUNT][3] = {
        [0] = { 1.0f, -42.0f, -3.0f }, [1] = { -6.0f, 18.0f, 2.0f },
        [3] = { 0.0f, 52.0f, -65.0f }, [4] = { 32.0f, 40.0f, 65.0f },
        [7] = { 0.0f, -25.0f, 36.0f }, [8] = { 47.0f, 2.0f, -80.0f },
        [12] = { 11.0f, 0.0f, 9.0f }, [13] = { -18.0f, 0.0f, 0.0f },
        [15] = { -15.0f, 0.0f, -8.0f }, [16] = { -9.0f, 0.0f, 0.0f }
    };
    float lift = -0.014f + breath * 0.010f;
    turns[0][2] += breath * 1.4f;
    turns[3][2] += breath * 2.0f;
    turns[7][2] -= breath * 2.0f;
    switch (fighter->pose) {
    case VF3_NATIVE_POSE_ADVANCE:
    case VF3_NATIVE_POSE_RETREAT:
    case VF3_NATIVE_POSE_STEP_FORWARD:
    case VF3_NATIVE_POSE_STEP_BACK: {
        const float stride = sinf(clock * 0.25f) * 20.0f;
        turns[12][0] += stride;
        turns[15][0] -= stride;
        turns[13][0] -= fmaxf(0.0f, stride);
        turns[16][0] += fminf(0.0f, stride);
        break;
    }
    case VF3_NATIVE_POSE_GUARD:
    case VF3_NATIVE_POSE_GUARD_ENTRY:
    case VF3_NATIVE_POSE_GUARD_HOLD:
        turns[4][2] += 24.0f;
        turns[8][2] -= 24.0f;
        turns[1][0] += 12.0f;
        lift -= 0.06f;
        break;
    case VF3_NATIVE_POSE_PUNCH: {
        const float reach = pose_envelope(frame, 9.0f, 22.0f);
        turns[0][1] -= 17.0f * reach;
        turns[3][1] += 36.0f * reach;
        turns[3][2] += 63.0f * reach;
        turns[4][1] -= 38.0f * reach;
        turns[4][2] -= 62.0f * reach;
        break;
    }
    case VF3_NATIVE_POSE_KICK: {
        const float reach = pose_envelope(frame, 16.0f, 32.0f);
        turns[0][2] += 12.0f * reach;
        turns[12][0] += 82.0f * reach;
        turns[13][0] += 12.0f * reach;
        break;
    }
    case VF3_NATIVE_POSE_THROW: {
        const float reach = pose_envelope(frame, 8.0f, 29.0f);
        turns[3][1] += 27.0f * reach;
        turns[7][1] -= 25.0f * reach;
        turns[3][2] += 52.0f * reach;
        turns[7][2] -= 39.0f * reach;
        turns[4][2] -= 44.0f * reach;
        turns[8][2] += 39.0f * reach;
        lift -= 0.06f * reach;
        break;
    }
    case VF3_NATIVE_POSE_HIT:
        turns[0][2] += 19.0f * pose_envelope(frame + 3.0f, 4.0f, 22.0f);
        break;
    case VF3_NATIVE_POSE_KNOCKOUT: {
        const float fall = fminf(1.0f, frame / 23.0f);
        turns[0][1] += 42.0f * fall;
        turns[0][2] += 85.0f * fall;
        lift -= 0.55f * fall;
        break;
    }
    default:
        break;
    }
    *height = lift;
    return build_pose(NULL, turns, fighter->fighter_kind == 7
        ? VF3_NATIVE_MOTION_RIG_JACKY : VF3_NATIVE_MOTION_RIG_AKIRA, matrices);
}

