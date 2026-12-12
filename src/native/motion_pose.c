/* Native MT pose playback and diagnostic bind rig.
 *
 * The SDL fight uses vf3_native_fight_motion_pose at the end of this file.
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

/* ---- the recovered row 0 (0x8C09EAF2) ----
 *
 * The guest builds the actor's root row as:
 *   R_root = Ry(yaw) * Rz(f0) * Ry(f1) * Rx(f2)      (root_orientation)
 *   t      = seven_pass point 0                      (matrix_set_translation)
 *   R_half = R_root * Rz(hw0) * Ry(arg + hw1) * Rx(hw2)
 *   d      = R_half^T * (point1 + offset - t)        (pass_prep's inverse)
 *   R_row0 = R_half * Rz(heading(d)) * Ry(pitch(d))  (unit_triple)
 * with f0..f2 the first pose triple (zero-extended), hw0..hw2 the second
 * (zero-extended), arg the actor halfword at +0x22E4 (sign-extended), and
 * offset the three floats at +0x208C/+0x2090/+0x2094.  The row's translation
 * is t: the frame's +0xA4 object carries it because the xf_store to frame+0xD4
 * lands on the object's translation field (+0xA4 + 48). */

static const float motion_row0_identity[16] = {
    1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1
};

static int motion_row0_from_points(
    const int16_t fields[VF3_NATIVE_POSE_FIELDS],
    const vf3_native_motion_actor *actor,
    const float points[VF3_NATIVE_MOTION_POINT_COUNT]
                       [VF3_NATIVE_MOTION_POINT_FLOATS],
    float out[16])
{
    float root[16], half[16], hw[16];
    const uint16_t angles[3] = { (uint16_t)fields[0], (uint16_t)fields[1],
                                 (uint16_t)fields[2] };
    const float *t = points[0];
    const float src[3] = { points[1][0] + actor->offset[0],
                           points[1][1] + actor->offset[1],
                           points[1][2] + actor->offset[2] };
    const float diff[3] = { src[0] - t[0], src[1] - t[1], src[2] - t[2] };
    float d[3], xz_length, inverse_length;

    if (vf3_native_matrix_pose_angles(motion_row0_identity, (int16_t)actor->yaw,
                                      0, angles, root) != 0)
        return -4;
    root[12] = t[0];
    root[13] = t[1];
    root[14] = t[2];

    if (vf3_native_matrix_euler_z_y_x(
            (uint16_t)fields[3],
            (uint16_t)((uint32_t)actor->arg + (uint32_t)(uint16_t)fields[4]),
            (uint16_t)fields[5], hw) != 0)
        return -4;
    vf3_native_matrix_multiply(root, hw, half);

    for (size_t i = 0; i < 3; ++i)
        d[i] = half[i * 4u + 0u] * diff[0] + half[i * 4u + 1u] * diff[1] +
               half[i * 4u + 2u] * diff[2];

    if (vf3_native_matrix_unit_triple(half, d, out, &xz_length,
                                      &inverse_length) != 0)
        return -4;
    return 0;
}

int vf3_native_motion_row0(const int16_t fields[VF3_NATIVE_POSE_FIELDS],
                           const vf3_native_motion_actor *actor,
                           const float channels[21], float out[16])
{
    float world[16];
    float points[VF3_NATIVE_MOTION_POINT_COUNT]
                [VF3_NATIVE_MOTION_POINT_FLOATS];
    if (!fields || !actor || !channels || !out)
        return -1;
    if (vf3_native_motion_actor_transform(actor->yaw, actor->position,
                                          actor->mode, actor->flags,
                                          world) != 0)
        return -2;
    {
        const uint8_t zero_y = vf3_native_motion_zero_y_mask(
            actor->flags, actor->pose_flags, actor->global_flags);
        const int use_origin = (actor->flags & 0x20000000u) != 0;
        if (vf3_native_motion_points(channels, use_origin, zero_y, world,
                                    points) != 0)
            return -3;
    }
    return motion_row0_from_points(fields, actor, points, out);
}

/* ---- the aim-record table (0x8C09EAF2's kind != 12 branch) ----
 *
 * The orchestration reads the actor byte at +0x420B and indexes the u32 table
 * at 0x0C10DABC (r11 = *(u32 *)(table + byte * 4)); the aim_frame builders then
 * read their endpoints and ratios from the record r11 points at.  The table
 * and its five records are 1ST_READ constants, so they are carried here as
 * data.  The twelve floats are the record's leading span: two three-float
 * endpoints and the two ratio triples that follow. */

static const float motion_aim_records[5][12] = {
    { 0.389999986f, 0.279999971f, 0.119999997f, 0.119999997f, 0.25999999f, 0.209999993f,
      0.279999971f, -0.119999997f, -0.119999997f, 0.25999999f, 0.209999993f, 0.189999998f },
    { 0.309999973f, 0.25f, 0.0899999961f, 0.0799999982f, 0.229999989f, 0.229999989f,
      0.25f, -0.0899999961f, -0.0799999982f, 0.229999989f, 0.229999989f, 0.189999998f },
    { 0.50999999f, 0.409999996f, 0.179999992f, 0.169999987f, 0.299999982f, 0.309999973f,
      0.409999996f, -0.179999992f, -0.169999987f, 0.299999982f, 0.309999973f, 0.189999998f },
    { 0.299999982f, 0.229999989f, 0.0799999982f, 0.0699999928f, 0.219999999f, 0.219999999f,
      0.229999989f, -0.0799999982f, -0.0699999928f, 0.219999999f, 0.219999999f, 0.189999998f },
    { 0.299999982f, 0.239999995f, 0.109999999f, 0.099999994f, 0.219999999f, 0.219999999f,
      0.239999995f, -0.109999999f, -0.099999994f, 0.219999999f, 0.219999999f, 0.189999998f },
};

int vf3_native_motion_aim_record(uint8_t kind, float out[12])
{
    if (kind >= 5u || !out)
        return -1;
    for (int i = 0; i < 12; ++i)
        out[i] = motion_aim_records[kind][i];
    return 0;
}

int vf3_native_motion_pose_actor(
    const vf3_native_motion_stream *stream, int32_t phase,
    vf3_native_motion_rig rig, const vf3_native_motion_actor *actor,
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                  [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS])
{
    float channels[VF3_NATIVE_MOTION_CHANNELS];
    uint16_t pose_fields[VF3_NATIVE_POSE_FIELDS];
    int16_t signed_fields[VF3_NATIVE_POSE_FIELDS];
    if (!stream || !actor || !matrices)
        return -1;
    if (vf3_native_motion_eval_pose_fields(stream, phase, channels,
                                           pose_fields) != 0)
        return -2;
    for (size_t i = 0; i < VF3_NATIVE_POSE_FIELDS; ++i)
        signed_fields[i] = (int16_t)pose_fields[i];
    if (vf3_native_motion_pose_fields(signed_fields, rig, matrices) != 0)
        return -3;
    if (vf3_native_motion_row0(signed_fields, actor, channels,
                              matrices[0]) != 0)
        return -4;
    return 0;
}

/* Isolated work area for the C pose orchestrator. The recovered helpers use
 * fixed addresses for their constants and scratch addresses for actor inputs.
 * Only the pose data below is populated. */
enum {
    POSE_RAM_BASE = 0x0c09d000,
    POSE_RAM_BYTES = 0x00200000,
    POSE_ACTOR = 0x0c1f0000,
    POSE_ARGUMENT = 0x0c1f5000,
    POSE_STACK = 0x0c1f6000,
    POSE_KIND_TABLE = 0x0c10d3c4,
    POSE_AIM_TABLE = 0x0c10dabc,
    POSE_AIM_RECORD = 0x0c10d940,
    POSE_ATAN_TABLE = 0x0c0eaf60
};

struct vf3_native_pose_workspace {
    float memory[POSE_RAM_BYTES / sizeof(float)];
};

static void pose_store_float(vf3_native_aim *a, uint32_t addr, float value)
{
    vf3_aim_set_u32(a, addr, vf3_aim_ubits(value));
}

vf3_native_pose_workspace *vf3_native_pose_workspace_create(void)
{
    vf3_native_pose_workspace *workspace = calloc(1, sizeof *workspace);
    if (!workspace)
        return NULL;
    vf3_native_aim a = { .ram = workspace->memory, .ram_base = POSE_RAM_BASE,
                         .ram_bytes = POSE_RAM_BYTES };
    for (unsigned i = 0; i <= 15000; ++i) {
        const double angle = atan((double)i / 15000.0);
        vf3_aim_set_u16(&a, POSE_ATAN_TABLE + 2u * i,
                        (uint16_t)lround(angle * (32768.0 / 3.141592653589793)));
    }
    pose_store_float(&a, 0x0c09dec4, 0.25f);
    pose_store_float(&a, 0x0c09dec8, 3.0f);
    pose_store_float(&a, 0x0c09df90, 1.0e-7f);
    /* Consecutive retail tables at 0x0c10dad0 and 0x0c10daea. The second
     * table rotates the lower-body basis before the two leg aim passes. */
    static const uint16_t facing_bias[] = {
        1024, 1024, 2048, 4096, 3072, 2048, 2048, 3072, 4608, 2048, 2048, 0, 1024,
    };
    static const uint16_t leg_basis_bias[] = {0, 0, 1820, 2275, 0, 0, 910, 0, 0, 0, 0, 0, 0};
    for (unsigned kind = 0; kind < sizeof facing_bias / sizeof *facing_bias; ++kind) {
        vf3_aim_set_u16(&a, 0x0c10dad0 + kind * 2u, facing_bias[kind]);
        vf3_aim_set_u16(&a, 0x0c10daea + kind * 2u, leg_basis_bias[kind]);
    }
    vf3_aim_set_u32(&a, POSE_AIM_TABLE, POSE_AIM_RECORD);
    vf3_native_motion_aim_record(0, vf3_aim_p(&a, POSE_AIM_RECORD));
    static const float ankle_aim[] = { 0.09f, 0.39f, 0.44f, 0.19f, -0.09f, 0.39f, 0.44f };
    memcpy(vf3_aim_p(&a, POSE_AIM_RECORD + 12 * sizeof(float)),
           ankle_aim, sizeof ankle_aim);
    /* Kind 12 selects table entry 2 regardless of the actor aim byte. */
    enum { RIKIMARU_AIM_RECORD = 0x0c10d9d8 };
    static const float rikimaru_aim[] = {
        0.50999999f, 0.409999996f, 0.179999992f, 0.169999987f, 0.299999982f,
        0.309999973f, 0.409999996f, -0.179999992f, -0.169999987f, 0.299999982f,
        0.309999973f, 0.189999998f, 0.129999995f, 0.389999986f, 0.439999998f,
        0.189999998f, -0.129999995f, 0.389999986f, 0.439999998f
    };
    vf3_aim_set_u32(&a, POSE_AIM_TABLE + 2 * sizeof(uint32_t), RIKIMARU_AIM_RECORD);
    memcpy(vf3_aim_p(&a, RIKIMARU_AIM_RECORD), rikimaru_aim, sizeof rikimaru_aim);
    const size_t kind_bytes = VF3_NATIVE_POSE_KIND_WORDS * sizeof(float);
    memcpy(vf3_aim_p(&a, POSE_KIND_TABLE), vf3_native_pose_kind_words(0), kind_bytes);
    memcpy(vf3_aim_p(&a, POSE_KIND_TABLE + 7 * kind_bytes),
           vf3_native_pose_kind_words(7), kind_bytes);
    return workspace;
}

void vf3_native_pose_workspace_destroy(vf3_native_pose_workspace *workspace)
{
    free(workspace);
}

int vf3_native_motion_postprocess(vf3_native_pose_workspace *workspace,
    vf3_native_motion_post_state *state, float channels[VF3_NATIVE_MOTION_CHANNELS])
{
    const uint32_t stage_flags = 0x0c29b864u;
    const uint32_t channel_block = POSE_ACTOR + 0x1d04u;
    const uint32_t turn_cache = POSE_ACTOR + 0x233cu;
    if (!workspace || !state || !channels)
        return -1;
    for (size_t i = 0; i < VF3_NATIVE_MOTION_CHANNELS; ++i) {
        if (!isfinite(channels[i]) || channels[i] < -0x1p31f || channels[i] >= 0x1p31f)
            return -2;
    }

    const int previous_rounding = fegetround();
    if (previous_rounding < 0 || fesetround(FE_TOWARDZERO) != 0)
        return -1;

    vf3_native_aim aim = {.ram = workspace->memory, .ram_base = POSE_RAM_BASE,
                          .ram_bytes = POSE_RAM_BYTES};
    const uint32_t previous_flags = vf3_aim_u32(&aim, stage_flags);
    vf3_aim_set_u32(&aim, stage_flags, state->stage_flags);
    vf3_aim_set_u16(&aim, POSE_ACTOR + 0x3eu, state->frame);
    vf3_aim_set_u16(&aim, POSE_ACTOR + 0x1a00u, state->cycle);
    vf3_aim_set_u16(&aim, POSE_ACTOR + 0x1fb0u, state->band_high);
    vf3_aim_set_u16(&aim, POSE_ACTOR + 0x1facu, state->band_middle);
    vf3_aim_set_u8(&aim, POSE_ACTOR + 0x61u, state->fighter_kind);
    memcpy(vf3_aim_p(&aim, channel_block), channels, VF3_NATIVE_MOTION_CHANNELS * sizeof(float));
    for (unsigned i = 0; i < 6; ++i)
        vf3_aim_set_u16(&aim, turn_cache + 2u * i, state->quantized[i]);

    vf3_native_pose_post(&aim, POSE_STACK, POSE_ACTOR);

    for (unsigned i = 0; i < 6; ++i)
        state->quantized[i] = vf3_aim_h16(&aim, turn_cache + 2u * i);
    memcpy(channels, vf3_aim_p(&aim, channel_block), VF3_NATIVE_MOTION_CHANNELS * sizeof(float));
    vf3_aim_set_u32(&aim, stage_flags, previous_flags);
    fesetround(previous_rounding);
    return 0;
}

int vf3_native_motion_reflect(float channels[VF3_NATIVE_MOTION_CHANNELS])
{
    /* Channel order in the reflection helper at 0x8c09fcf4. */
    static const uint8_t sign_channels[] = {0, 3, 6, 21, 22, 24, 26, 48, 50};
    static const uint8_t turn_channels[] = {25, 28, 49};
    static const uint8_t swap_channels[][2] = {
        {13, 10}, {14, 11}, {19, 16}, {20, 17}, {39, 30},
        {42, 33}, {45, 36}, {57, 51}, {62, 56}
    };
    static const uint8_t negate_swap_channels[][2] = {
        {12, 9}, {18, 15}, {41, 32}, {40, 31}, {44, 35}, {43, 34},
        {47, 38}, {46, 37}, {59, 53}, {58, 52}, {61, 55}, {60, 54}
    };
    if (!channels)
        return -1;
    const int previous_rounding = fegetround();
    if (previous_rounding < 0 || fesetround(FE_TOWARDZERO) != 0)
        return -1;

    for (size_t i = 0; i < sizeof sign_channels; ++i) {
        const unsigned index = sign_channels[i];
        channels[index] = -channels[index];
    }
    for (size_t i = 0; i < sizeof turn_channels; ++i) {
        const unsigned index = turn_channels[i];
        volatile float offset = channels[index] - 16384.0f;
        channels[index] = -offset + 16384.0f;
    }
    for (size_t i = 0; i < sizeof swap_channels / sizeof swap_channels[0]; ++i) {
        const unsigned a = swap_channels[i][0], b = swap_channels[i][1];
        const float value = channels[a];
        channels[a] = channels[b];
        channels[b] = value;
    }
    for (size_t i = 0; i < sizeof negate_swap_channels / sizeof negate_swap_channels[0]; ++i) {
        const unsigned a = negate_swap_channels[i][0], b = negate_swap_channels[i][1];
        const float value = channels[a];
        channels[a] = -channels[b];
        channels[b] = -value;
    }
    fesetround(previous_rounding);
    return 0;
}

static int blend_pose(vf3_native_pose_workspace *workspace, int32_t elapsed, int32_t span,
    bool loop, const float source[VF3_NATIVE_MOTION_CHANNELS],
    float channels[VF3_NATIVE_MOTION_CHANNELS])
{
    if (!workspace || !source || !channels || span == 0)
        return -1;
    const int previous_rounding = fegetround();
    if (previous_rounding < 0 || fesetround(FE_TOWARDZERO) != 0)
        return -1;

    const uint32_t destination = POSE_ACTOR + 0x1d04u;
    const uint32_t history = POSE_ACTOR + 0x1e00u;
    const size_t bytes = VF3_NATIVE_MOTION_CHANNELS * sizeof(float);
    vf3_native_aim aim = {.ram = workspace->memory, .ram_base = POSE_RAM_BASE,
                          .ram_bytes = POSE_RAM_BYTES, .fpscr = 0x00040001u};
    aim.r[4] = destination;
    aim.r[5] = history;
    aim.r[15] = POSE_STACK;
    volatile float ratio = (float)elapsed / (float)span;
    aim.fr[4] = loop ? fmaf(0.5f, ratio, 0.5f) : ratio;
    memcpy(vf3_aim_p(&aim, destination), channels, bytes);
    memcpy(vf3_aim_p(&aim, history), source, bytes);
    vf3_native_vec_lerp21(&aim);
    memcpy(channels, vf3_aim_p(&aim, destination), bytes);
    fesetround(previous_rounding);
    return 1;
}

int vf3_native_motion_blend_transition(vf3_native_pose_workspace *workspace,
    uint16_t frame, uint16_t fraction, uint16_t start_frame, int16_t end_frame,
    const float previous[VF3_NATIVE_MOTION_CHANNELS], float channels[VF3_NATIVE_MOTION_CHANNELS])
{
    /* 0x8c09f984 shifts the two frame words to Q8 and masks to 24 bits. */
    const int32_t phase = ((int32_t)frame << 8) | (fraction >> 8);
    const int32_t end = (int32_t)end_frame * 256;
    if (phase > end)
        return 0;
    const int32_t start = (int32_t)start_frame << 8;
    return blend_pose(workspace, phase - start, end - start, false, previous, channels);
}

int vf3_native_motion_blend_loop(vf3_native_pose_workspace *workspace,
    uint32_t phase_q8, uint16_t start_frame, uint16_t cycle,
    const float end_pose[VF3_NATIVE_MOTION_CHANNELS], float channels[VF3_NATIVE_MOTION_CHANNELS])
{
    /* 0x8c09f9f4 blends once the phase reaches the start of its closing band. */
    const uint32_t start = (uint32_t)start_frame << 8;
    const uint32_t end = (uint32_t)cycle << 8;
    if (phase_q8 < start)
        return 0;
    if (phase_q8 > end || start >= end)
        return -1;
    return blend_pose(workspace, (int32_t)(end - phase_q8), (int32_t)(end - start),
                      true, end_pose, channels);
}

static float unwrap_loop_turn(float current, float reference)
{
    /* 0x8c09f6fc makes the cached turn adjacent to the sampled turn. The
     * switch near a full turn uses 65536, while the half-turn uses 65535. */
    for (;;) {
        volatile float delta = current - reference;
        const float distance = fabsf(delta);
        if (distance < 32768.0f)
            return reference;
        if (!(distance < 655360.0f))
            return 0.0f;
        const float turn = distance < 65530.0f ? 65535.0f : 65536.0f;
        volatile float adjacent = reference + copysignf(turn, delta);
        if (adjacent == reference)
            return 0.0f;
        reference = adjacent;
    }
}

int vf3_native_motion_align_reference(const float anchor[VF3_NATIVE_MOTION_CHANNELS],
    const float current[VF3_NATIVE_MOTION_CHANNELS], float reference[VF3_NATIVE_MOTION_CHANNELS])
{
    if (!anchor || !current || !reference)
        return -1;
    const int previous_rounding = fegetround();
    if (previous_rounding < 0 || fesetround(FE_TOWARDZERO) != 0)
        return -1;

    /* 0x8c09f890 aligns the horizontal root and shifts the seven following
     * triples. 0x8c09f6d0 makes the cached turns adjacent to the live pose. */
    volatile float dx = reference[0] - anchor[0];
    volatile float dz = reference[2] - anchor[2];
    reference[0] = anchor[0];
    reference[2] = anchor[2];
    for (unsigned i = 3; i <= 21; i += 3) {
        reference[i] -= dx;
        reference[i + 2] -= dz;
    }
    for (unsigned i = 21; i < VF3_NATIVE_MOTION_CHANNELS; ++i)
        reference[i] = unwrap_loop_turn(current[i], reference[i]);

    fesetround(previous_rounding);
    return 0;
}

int vf3_native_motion_prepare_loop(const vf3_native_motion_stream *stream, bool reflect_terminal,
    const float current[VF3_NATIVE_MOTION_CHANNELS], const float cached[VF3_NATIVE_MOTION_CHANNELS],
    float end_pose[VF3_NATIVE_MOTION_CHANNELS])
{
    if (!stream || !current || !cached || !end_pose || stream->cycle == 0)
        return -1;
    float terminal[VF3_NATIVE_MOTION_CHANNELS];
    if (vf3_native_motion_eval(stream, (int32_t)stream->cycle << 8, terminal) != 0 ||
        (reflect_terminal && vf3_native_motion_reflect(terminal) != 0))
        return -1;
    float result[VF3_NATIVE_MOTION_CHANNELS];
    memcpy(result, cached, sizeof result);
    if (vf3_native_motion_align_reference(terminal, current, result) != 0)
        return -1;
    memcpy(end_pose, result, sizeof result);
    return 0;
}

int vf3_native_motion_seed_cache_init(const MtFile *file, const void *mothead, size_t mothead_size,
    const void *descriptor, size_t descriptor_size, uint16_t cycle, vf3_native_motion_seed_cache *out)
{
    /* 0x8c09f070 writes five poses in order, beginning at cache block +0x244. */
    static const uint8_t offsets[VF3_NATIVE_MOTION_SEED_COUNT] = {2, 24, 28, 82, 0};
    const uint8_t *bytes = descriptor;
    if (!file || !mothead || !bytes || !out || descriptor_size < VF3_NATIVE_MOTION_SEED_DESCRIPTOR_SIZE)
        return -1;

    vf3_native_motion_seed_cache cache;
    for (unsigned i = 0; i < VF3_NATIVE_MOTION_SEED_COUNT; ++i) {
        const unsigned at = offsets[i];
        uint16_t motion = (uint16_t)(bytes[at] | ((uint16_t)bytes[at + 1] << 8));
        if ((i == 1 || i == 2) &&
            mt_head_initial_link(mothead, mothead_size, motion, &motion) != MT_HEAD_COMMAND)
            return -2;
        MtMotionView view;
        vf3_native_motion_stream stream;
        if (vf3_native_motion_load(file, motion, cycle, &view, &stream) != 0 ||
            vf3_native_motion_eval(&stream, 0x100, cache.channels[i]) != 0)
            return -2;
    }
    *out = cache;
    return 0;
}

const float *vf3_native_motion_seed_for_kind(const vf3_native_motion_seed_cache *cache, uint16_t kind)
{
    if (!cache)
        return NULL;
    switch (kind) {
    case 0x80: return cache->channels[0];
    case 3: return cache->channels[1];
    case 0x83: return cache->channels[2];
    case 0: return cache->channels[4];
    default: return NULL;
    }
}

int vf3_native_motion_finish_frame(vf3_native_pose_workspace *workspace,
    const vf3_native_motion_blend_state *state, float channels[VF3_NATIVE_MOTION_CHANNELS],
    uint16_t fields[VF3_NATIVE_POSE_FIELDS])
{
    /* The sampler wrapper tests these flags in this order at 0x8c09ef90. */
    if (!workspace || !state || !channels || !fields)
        return -1;
    float result[VF3_NATIVE_MOTION_CHANNELS];
    memcpy(result, channels, sizeof result);
    if ((state->flags & 0x80u) && vf3_native_motion_reflect(result) < 0)
        return -1;
    if ((state->flags & 1u) && vf3_native_motion_blend_transition(workspace,
        state->frame, state->fraction, state->transition_start, state->transition_end,
        state->previous, result) < 0)
        return -1;
    if ((state->flags & 2u) && state->phase_q8 >= (uint32_t)state->loop_start * 256u) {
        float prepared[VF3_NATIVE_MOTION_CHANNELS];
        const float *endpoint = state->prepared_end;
        if (!endpoint) {
            if (!state->loop_stream || state->loop_stream->cycle != state->cycle ||
                vf3_native_motion_prepare_loop(state->loop_stream, (state->flags & 0x80u) != 0,
                                               result, state->loop_seed, prepared) != 0)
                return -1;
            endpoint = prepared;
        }
        if (vf3_native_motion_blend_loop(workspace,
            state->phase_q8, state->loop_start, state->cycle, endpoint, result) < 0)
            return -1;
    }
    if (vf3_native_motion_pack_pose_fields(result + 21, fields) != 0)
        return -1;
    memcpy(channels, result, sizeof result);
    return 0;
}

static void pose_bone_parameters(vf3_native_aim *a, uint8_t kind)
{
    const int wolf = kind == 7;
    pose_store_float(a, POSE_ACTOR + 0xc0, wolf ? 0.39f : 0.37f);
    for (unsigned side = 0; side < 2; ++side) {
        const float sign = side ? 1.0f : -1.0f;
        const uint32_t arm = POSE_ACTOR + 0xcc + 0x30 * side;
        const uint32_t leg = POSE_ACTOR + 0x138 + 0x24 * side;
        pose_store_float(a, arm, wolf ? 0.30f : 0.28f);
        pose_store_float(a, arm + 0x08, sign * (wolf ? 0.13f : 0.12f));
        pose_store_float(a, arm + 0x14, sign * (wolf ? 0.13f : 0.12f));
        pose_store_float(a, arm + 0x18, wolf ? 0.26f : 0.25f);
        pose_store_float(a, arm + 0x24, wolf ? 0.27f : 0.25f);
        pose_store_float(a, leg, 0.19f);
        pose_store_float(a, leg + 0x08, sign * (wolf ? 0.10f : 0.09f));
        pose_store_float(a, leg + 0x0c, 0.39f);
        pose_store_float(a, leg + 0x18, 0.44f);
    }
}

/* The preview chooses these clips by their decoded motion paths. Their
 * IDs are not a claim about which clip the retail action dispatcher selects. */
typedef struct {
    uint16_t id;
    uint8_t cycle;
    uint8_t strike_key;
} fight_clip;

static const fight_clip akira_clips[VF3_NATIVE_POSE_COUNT] = {
    [VF3_NATIVE_POSE_IDLE]         = {0x41a, 60, 0},
    [VF3_NATIVE_POSE_ADVANCE]      = {0x6f1, 28, 0},
    [VF3_NATIVE_POSE_STEP_FORWARD] = {0x921, 32, 0},
    [VF3_NATIVE_POSE_STEP_BACK]    = {0x922, 32, 0},
    [VF3_NATIVE_POSE_GUARD]       = {0x6c9, 20, 6},
    [VF3_NATIVE_POSE_PUNCH]       = {0x62e, 30, 10},
    [VF3_NATIVE_POSE_KICK]        = {0x8f5, 57, 18},
    [VF3_NATIVE_POSE_THROW]       = {0x52b, 35, 9},
    [VF3_NATIVE_POSE_HIT]         = {0x783, 41, 12},
    [VF3_NATIVE_POSE_KNOCKOUT]    = {0x56a, 75, 0},
    [VF3_NATIVE_POSE_LAUNCHED]    = {0x87b, VF3_NATIVE_PREVIEW_LAUNCH_CYCLE, 0},
};

static const fight_clip wolf_clips[VF3_NATIVE_POSE_COUNT] = {
    [VF3_NATIVE_POSE_IDLE]         = {0x5c8, 48, 0},
    [VF3_NATIVE_POSE_ADVANCE]      = {0x753, 28, 0},
    [VF3_NATIVE_POSE_STEP_FORWARD] = {0x921, 32, 0},
    [VF3_NATIVE_POSE_STEP_BACK]    = {0x922, 32, 0},
    [VF3_NATIVE_POSE_GUARD]       = {0x6c9, 20, 6},
    [VF3_NATIVE_POSE_PUNCH]       = {0x610, 30, 14},
    [VF3_NATIVE_POSE_KICK]        = {0x1b4, 49, 16},
    [VF3_NATIVE_POSE_THROW]       = {0x52b, 35, 9},
    [VF3_NATIVE_POSE_HIT]         = {0x7b5, 30, 8},
    [VF3_NATIVE_POSE_KNOCKOUT]    = {0x7c6, 62, 0},
    [VF3_NATIVE_POSE_LAUNCHED]    = {0x87b, VF3_NATIVE_PREVIEW_LAUNCH_CYCLE, 0},
};

int vf3_native_motion_bank_load(vf3_native_motion_bank *bank, const MtFile *file,
                                uint8_t kind)
{
    if (!bank || !file || (kind != 0 && kind != 7))
        return -1;
    *bank = (vf3_native_motion_bank){0};
    const fight_clip *clips = kind == 7 ? wolf_clips : akira_clips;
    for (unsigned pose = 0; pose < VF3_NATIVE_POSE_COUNT; ++pose) {
        const fight_clip clip = clips[pose];
        if (!clip.id)
            continue;
        if (vf3_native_motion_load(file, clip.id, clip.cycle,
                &bank->views[pose], &bank->streams[pose]) != 0)
            return -2;
        bank->strike_keys[pose] = clip.strike_key;
    }
    return 0;
}

float vf3_native_motion_step_distance(const void *banks, uint8_t kind,
    vf3_native_pose_state pose, uint32_t frame, unsigned *period)
{
    *period = 0;
    if (!banks || (kind != 0 && kind != 7) ||
        pose < VF3_NATIVE_POSE_ADVANCE || pose > VF3_NATIVE_POSE_STEP_BACK)
        return 0.0f;
    const vf3_native_motion_bank *bank = banks;
    bank += kind == 7;
    const int retreat = pose == VF3_NATIVE_POSE_RETREAT;
    const int lateral = pose == VF3_NATIVE_POSE_STEP_FORWARD || pose == VF3_NATIVE_POSE_STEP_BACK;
    const vf3_native_motion_stream *stream = &bank->streams[retreat ? VF3_NATIVE_POSE_ADVANCE : pose];
    const unsigned cycle = stream->cycle;
    if (cycle < 2u)
        return 0.0f;
    *period = cycle - 1u;
    if (!frame)
        return 0.0f;
    /* Traverse the terminal sample before starting the next stride. */
    const unsigned offset = (frame - 1u) % *period;
    const unsigned from = retreat ? cycle - offset : 1u + offset;
    const unsigned to = retreat ? from - 1u : from + 1u;
    float previous[VF3_NATIVE_MOTION_CHANNELS], next[VF3_NATIVE_MOTION_CHANNELS];
    if (vf3_native_motion_eval(stream, (int32_t)(from << 8), previous) != 0 ||
        vf3_native_motion_eval(stream, (int32_t)(to << 8), next) != 0)
        return 0.0f;
    /* The decoded pose travels on local -Z for advance and -X for a sidestep
     * toward the front of the arena. The caller applies the world direction. */
    const unsigned axis = lateral ? 0 : 2;
    const float distance = next[axis] - previous[axis];
    return retreat || pose == VF3_NATIVE_POSE_STEP_BACK ? distance : -distance;
}

static float animation_frame(const vf3_native_fighter *fighter,
                             unsigned cycle, unsigned strike_key)
{
    const uint32_t frame = fighter->pose_frame;
    unsigned impact, duration;
    if (vf3_native_fight_action_timing(fighter->action, &impact, &duration) == 0 &&
        strike_key > 1u) {
        if (frame < impact)
            return 1.0f + (float)(strike_key - 1u) * (float)frame / (float)impact;
        const float recover = fminf(1.0f, (float)(frame - impact) /
                                          (float)(duration - impact));
        return (float)strike_key + (float)(cycle - strike_key) * recover;
    }
    switch (fighter->pose) {
    case VF3_NATIVE_POSE_GUARD:
        return fminf((float)strike_key, 1.0f + (float)frame);
    case VF3_NATIVE_POSE_KNOCKOUT:
    case VF3_NATIVE_POSE_LAUNCHED:
        return fminf((float)cycle, 1.0f + (float)frame);
    case VF3_NATIVE_POSE_RETREAT:
        return (float)(cycle - frame % (cycle - 1u));
    default:
        return 1.0f + (float)(frame % (cycle - 1u));
    }
}

static void blend_motion_channels(const float from[VF3_NATIVE_MOTION_CHANNELS],
                                   const float to[VF3_NATIVE_MOTION_CHANNELS],
                                   float fraction, float out[VF3_NATIVE_MOTION_CHANNELS])
{
    for (unsigned i = 0; i < VF3_NATIVE_MOTION_CHANNELS; ++i) {
        float delta = to[i] - from[i];
        if (i >= 21)
            delta = remainderf(delta, 65536.0f);
        out[i] = from[i] + fraction * delta;
    }
}

int vf3_native_motion_player_step(vf3_native_motion_player *player,
    const vf3_native_motion_bank *bank, const vf3_native_fighter *fighter)
{
    if (!player || !bank || !fighter || (unsigned)fighter->pose >= VF3_NATIVE_POSE_COUNT)
        return -1;
    vf3_native_pose_state clip = fighter->pose;
    if (clip == VF3_NATIVE_POSE_RETREAT)
        clip = VF3_NATIVE_POSE_ADVANCE;
    else if (clip == VF3_NATIVE_POSE_RECOVERY)
        clip = VF3_NATIVE_POSE_IDLE;
    const vf3_native_motion_stream *stream = &bank->streams[clip];
    if (stream->cycle < 2u)
        return -2;
    const float frame = animation_frame(fighter, stream->cycle, bank->strike_keys[clip]);
    float target[VF3_NATIVE_MOTION_CHANNELS];
    if (vf3_native_motion_eval(stream, (int32_t)(frame * 256.0f), target) != 0)
        return -2;
    for (unsigned i = 0; i < VF3_NATIVE_MOTION_CHANNELS; ++i)
        if (!isfinite(target[i]))
            return -2;
    player->motion_id = (uint16_t)bank->views[clip].motion_id;

    /* The simulation already moves the fighter around the ring. Keep the
     * clip's local joint motion and only a small amount of its root travel. */
    const bool locomotion = fighter->pose >= VF3_NATIVE_POSE_ADVANCE &&
                            fighter->pose <= VF3_NATIVE_POSE_STEP_BACK;
    const float travel = locomotion ? 0.0f : fighter->pose == VF3_NATIVE_POSE_KNOCKOUT ? 0.30f : 0.07f;
    const float shift_x = target[0] * (1.0f - travel);
    const float shift_z = target[2] * (1.0f - travel);
    for (unsigned anchor = 0; anchor < 21; anchor += 3) {
        target[anchor] -= shift_x;
        target[anchor + 2] -= shift_z;
    }

    const unsigned blend_ticks = 5u;
    if (!player->initialized) {
        memcpy(player->previous, target, sizeof target);
        memcpy(player->current, target, sizeof target);
        player->initialized = 1;
        player->pose = fighter->pose;
        player->pose_frame = fighter->pose_frame;
        player->blend_tick = blend_ticks;
        return 0;
    }
    memcpy(player->previous, player->current, sizeof player->previous);
    if (fighter->pose != player->pose || fighter->pose_frame < player->pose_frame) {
        memcpy(player->transition_from, player->current, sizeof player->current);
        player->pose = fighter->pose;
        player->blend_tick = 0;
    }
    player->pose_frame = fighter->pose_frame;
    if (player->blend_tick < blend_ticks) {
        const float t = (float)++player->blend_tick / (float)blend_ticks;
        const float eased = t * t * (3.0f - 2.0f * t);
        blend_motion_channels(player->transition_from, target, eased, player->current);
    } else {
        memcpy(player->current, target, sizeof target);
    }
    return 0;
}

/* Fit the visible mesh to the intervals the pose builder leaves between
 * attachment origins. The X axis runs along each of these segmented pieces.
 * Keep the untouched endpoint in place while moving the seam under its
 * neighbor. This adjustment is applied only after the joints are solved. */
static void fit_piece(float matrix[16], float from_start, float from_end,
                      float to_start, float to_end)
{
    const float scale = (to_end - to_start) / (from_end - from_start);
    const float shift = to_start - from_start * scale;
    for (unsigned axis = 0; axis < 3; ++axis) {
        matrix[12 + axis] += matrix[axis] * shift;
        matrix[axis] *= scale;
    }
}

static void fit_fighter_pieces(uint8_t kind, float matrices[][16])
{
    if (kind == 7) {
        /* Retain the existing hem adjustment for the preview poses. The
         * indexed strips now supply the joins along the arms and legs. */
        fit_piece(matrices[0], 0.062f, 0.468f, -0.115f, 0.468f);
        return;
    }
    for (unsigned side = 0; side < 2; ++side) {
        const unsigned arm = 3 + 4 * side;
        const unsigned leg = 12 + 3 * side;
        fit_piece(matrices[arm], -0.031f, 0.206f, -0.046f, 0.272f);
        fit_piece(matrices[arm + 1], 0.049f, 0.279f,
                  -0.040f, 0.279f);
        fit_piece(matrices[leg], -0.020f, 0.374f, -0.113f, 0.421f);
        fit_piece(matrices[leg + 1], 0.023f, 0.460f, -0.054f, 0.460f);
    }
}

static vf3_native_aim prepare_pose(vf3_native_pose_workspace *workspace,
    uint8_t kind, uint16_t yaw, const float channels[VF3_NATIVE_MOTION_CHANNELS],
    const uint16_t fields[VF3_NATIVE_POSE_FIELDS])
{
    vf3_native_aim aim = { .ram = workspace->memory, .ram_base = POSE_RAM_BASE,
                           .ram_bytes = POSE_RAM_BYTES };
    memset(vf3_aim_p(&aim, POSE_ACTOR), 0, POSE_ARGUMENT - POSE_ACTOR);
    memset(vf3_aim_p(&aim, POSE_ARGUMENT), 0, POSE_STACK - POSE_ARGUMENT + 32u);
    vf3_aim_set_u16(&aim, POSE_ACTOR + 0x1e, yaw);
    *(uint8_t *)vf3_aim_p(&aim, POSE_ACTOR + 0x61) = kind;
    vf3_aim_set_u32(&aim, POSE_ACTOR + 0x48, 0x80000000u);
    memcpy(vf3_aim_p(&aim, POSE_ACTOR + 0x1d04), channels,
           VF3_NATIVE_MOTION_CHANNELS * sizeof(float));
    for (unsigned i = 0; i < VF3_NATIVE_POSE_FIELDS; ++i)
        vf3_aim_set_u16(&aim, POSE_ACTOR + 0x1f50 + 2u * i, fields[i]);
    return aim;
}

static int solve_pose(vf3_native_aim *aim, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16])
{
    vf3_native_pose_orchestration(aim, POSE_STACK, POSE_ACTOR, POSE_ARGUMENT);
    memcpy(matrices, vf3_aim_p(aim, POSE_ACTOR + 0x180),
           VF3_NATIVE_ATTACHMENT_COUNT * 16u * sizeof(float));
    for (unsigned row = 0; row < VF3_NATIVE_ATTACHMENT_COUNT; ++row)
        for (unsigned word = 0; word < 16; ++word)
            if (!isfinite(matrices[row][word]))
                return -3;
    return 0;
}

int vf3_native_title_motion_pose(vf3_native_pose_workspace *workspace,
    const float channels[VF3_NATIVE_MOTION_CHANNELS], uint8_t kind,
    const float position[3], uint16_t yaw, uint32_t actor_flags,
    const vf3_title_pose_adjustments *adjustments,
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16])
{
    const float *bones = vf3_native_title_bone_words(kind);
    const float *record = vf3_native_title_pose_kind_words(kind);
    uint16_t fields[VF3_NATIVE_POSE_FIELDS];
    if (!workspace || !bones || !record || !channels || !position || !matrices ||
        vf3_native_motion_pack_pose_fields(channels + 21, fields) != 0)
        return -1;
    vf3_native_aim aim = prepare_pose(workspace, kind, yaw, channels, fields);
    vf3_aim_set_u32(&aim, POSE_ACTOR, actor_flags);
    const size_t kind_bytes = VF3_NATIVE_POSE_KIND_WORDS * sizeof(float);
    memcpy(vf3_aim_p(&aim, POSE_KIND_TABLE + kind * kind_bytes), record, kind_bytes);
    memcpy(vf3_aim_p(&aim, POSE_ACTOR + 0xc0), bones, VF3_NATIVE_TITLE_BONE_WORDS * sizeof(float));
    memcpy(vf3_aim_p(&aim, POSE_ACTOR + 0x10), position, 3 * sizeof(float));
    if (adjustments) {
        memcpy(vf3_aim_p(&aim, POSE_ACTOR + 0x208c), adjustments->offsets, sizeof adjustments->offsets);
        vf3_aim_set_u16(&aim, POSE_ACTOR + 0x22e4, adjustments->corrections[0]);
        vf3_aim_set_u16(&aim, POSE_ACTOR + 0x22e8, adjustments->corrections[1]);
        vf3_aim_set_u16(&aim, POSE_ACTOR + 0x22ea, adjustments->corrections[2]);
        if (adjustments->has_context) {
            vf3_aim_set_u32(&aim, POSE_ACTOR + 0x48, adjustments->support_flags);
            vf3_aim_set_u16(&aim, POSE_ACTOR + 0x22bc, adjustments->basis_turns[0]);
            vf3_aim_set_u16(&aim, POSE_ACTOR + 0x22be, adjustments->basis_turns[1]);
            aim.recorded_facing = adjustments->facing;
        }
    }
    return solve_pose(&aim, matrices);
}

int vf3_native_fight_motion_pose(vf3_native_pose_workspace *workspace,
    const vf3_native_fighter *fighter, const vf3_native_motion_player *player,
    float fraction, float *height, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    vf3_camera_actor *camera_actor)
{
    if (!workspace || !fighter || !player || !player->initialized || !height ||
        !matrices || !vf3_native_pose_kind_words(fighter->fighter_kind) ||
        !isfinite(fraction))
        return -1;
    fraction = fmaxf(0.0f, fminf(1.0f, fraction));
    float channels[VF3_NATIVE_MOTION_CHANNELS];
    uint16_t fields[VF3_NATIVE_POSE_FIELDS];
    blend_motion_channels(player->previous, player->current, fraction, channels);
    if (vf3_native_motion_pack_pose_fields(channels + 21, fields) != 0)
        return -2;

    /* Use the look anchor from this motion frame with zero dynamic offsets.
     * The preview has no separate tracked head target. */
    vf3_native_aim aim = prepare_pose(workspace, fighter->fighter_kind, (uint16_t)-10923,
                                       channels, fields);
    const size_t kind_bytes = VF3_NATIVE_POSE_KIND_WORDS * sizeof(float);
    memcpy(vf3_aim_p(&aim, POSE_KIND_TABLE + fighter->fighter_kind * kind_bytes),
           vf3_native_pose_kind_words(fighter->fighter_kind), kind_bytes);
    pose_bone_parameters(&aim, fighter->fighter_kind);
    if (solve_pose(&aim, matrices) != 0)
        return -3;
    if (camera_actor) {
        *camera_actor = (vf3_camera_actor){
            .flags = vf3_aim_u32(&aim, POSE_ACTOR + 0x48u),
            .traits = vf3_aim_u32(&aim, POSE_ACTOR + 0x18c4u),
            .state = vf3_aim_u32(&aim, POSE_ACTOR + 0x4cu),
            .correction_angle = (int16_t)vf3_aim_h16(&aim, POSE_ACTOR + 0x1494u),
        };
        memcpy(camera_actor->attachment_1, &matrices[1][12], sizeof camera_actor->attachment_1);
        memcpy(camera_actor->attachment_10, &matrices[10][12], sizeof camera_actor->attachment_10);
    }
    /* The scene projection places this height above the arena floor. */
    fit_fighter_pieces(fighter->fighter_kind, matrices);
    *height = matrices[0][13];
    return 0;
}

int vf3_native_fight_motion_capsules(vf3_native_pose_workspace *workspace,
    const vf3_native_fighter *fighter, const vf3_native_motion_bank *bank,
    const vf3_native_motion_player *player, const float origin[3], vf3_native_action strike,
    vf3_native_capsule capsules[VF3_NATIVE_CAPSULE_LIMIT])
{
    vf3_native_motion_player sample = *player;
    float joints[VF3_NATIVE_ATTACHMENT_COUNT][16], height;
    if (vf3_native_motion_player_step(&sample, bank, fighter) != 0 ||
        vf3_native_fight_motion_pose(workspace, fighter, &sample, 1.0f, &height, joints, NULL) != 0)
        return -1;
    vf3_native_pose_capsules(capsules, fighter, origin, joints, strike);
    return 0;
}
