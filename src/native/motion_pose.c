/* Retail pose construction, postprocessing and motion playback. */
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
 * The orchestration reads the actor byte at +0x1FBF and indexes the u32 table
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

/* The basic standing strikes, guard entry and two reaction clips were observed
 * in Normal Mode. Locomotion and transitions still include preview behavior. */
static const vf3_native_fight_clip akira_clips[VF3_NATIVE_POSE_COUNT] = {
    [VF3_NATIVE_POSE_IDLE]         = {0x41a, 60, 0},
    [VF3_NATIVE_POSE_ADVANCE]      = {0x6f1, 28, 0},
    [VF3_NATIVE_POSE_STEP_FORWARD] = {0x921, 32, 0},
    [VF3_NATIVE_POSE_STEP_BACK]    = {0x922, 32, 0},
    [VF3_NATIVE_POSE_GUARD]       = {0x93, 0, 10},
    [VF3_NATIVE_POSE_GUARD_ENTRY] = {0x6c6, 0, 2},
    [VF3_NATIVE_POSE_GUARD_HOLD]  = {0x6c7, 0, 0},
    [VF3_NATIVE_POSE_PUNCH]       = {0x62f, 0, 9},
    [VF3_NATIVE_POSE_KICK]        = {0x1b3, 0, 14},
    [VF3_NATIVE_POSE_THROW]       = {0x52b, 35, 9},
    [VF3_NATIVE_POSE_HIT]         = {0x783, 41, 12},
    [VF3_NATIVE_POSE_KNOCKOUT]    = {0x56a, 75, 0},
    [VF3_NATIVE_POSE_LAUNCHED]    = {0x87b, VF3_NATIVE_PREVIEW_LAUNCH_CYCLE, 0},
    [VF3_NATIVE_POSE_COUNTER_STAGGER] = {0x0a3, VF3_NATIVE_COUNTER_STAGGER_CYCLE, 0},
    [VF3_NATIVE_POSE_COUNTER_FALL] = {0x60f, VF3_NATIVE_COUNTER_FALL_CYCLE, 0},
    [VF3_NATIVE_POSE_COUNTER_LOW_FALL] = {0x1a3, VF3_NATIVE_COUNTER_LOW_FALL_CYCLE, 0},
    /* One of the six win motions the retail game draws at random (0x8c0a93f8,
     * rows at 0x8c102d7c): the one whose MOTHEAD stream closes the eyes. */
    [VF3_NATIVE_POSE_WIN]          = {0x8e2, 0, 0},
};

static const vf3_native_fight_clip wolf_clips[VF3_NATIVE_POSE_COUNT] = {
    [VF3_NATIVE_POSE_IDLE]         = {0x5c8, 48, 0},
    [VF3_NATIVE_POSE_ADVANCE]      = {0x753, 28, 0},
    [VF3_NATIVE_POSE_STEP_FORWARD] = {0x921, 32, 0},
    [VF3_NATIVE_POSE_STEP_BACK]    = {0x922, 32, 0},
    [VF3_NATIVE_POSE_GUARD]       = {0x93, 0, 10},
    [VF3_NATIVE_POSE_GUARD_ENTRY] = {0x6cc, 0, 2},
    [VF3_NATIVE_POSE_GUARD_HOLD]  = {0x6cd, 0, 0},
    [VF3_NATIVE_POSE_PUNCH]       = {0x611, 0, 12},
    [VF3_NATIVE_POSE_KICK]        = {0x220, 0, 16},
    [VF3_NATIVE_POSE_THROW]       = {0x52b, 35, 9},
    [VF3_NATIVE_POSE_HIT]         = {0x7b5, 30, 8},
    [VF3_NATIVE_POSE_KNOCKOUT]    = {0x7c6, 62, 0},
    [VF3_NATIVE_POSE_LAUNCHED]    = {0x87b, VF3_NATIVE_PREVIEW_LAUNCH_CYCLE, 0},
    [VF3_NATIVE_POSE_COUNTER_STAGGER] = {0x0a3, VF3_NATIVE_COUNTER_STAGGER_CYCLE, 0},
    [VF3_NATIVE_POSE_COUNTER_FALL] = {0x60f, VF3_NATIVE_COUNTER_FALL_CYCLE, 0},
    [VF3_NATIVE_POSE_COUNTER_LOW_FALL] = {0x1a3, VF3_NATIVE_COUNTER_LOW_FALL_CYCLE, 0},
    [VF3_NATIVE_POSE_WIN]          = {0x9fb, 0, 0},
};

int vf3_native_motion_bank_load(vf3_native_motion_bank *bank, const MtFile *file,
                                uint8_t kind)
{
    if (kind != 0 && kind != 7)
        return -1;
    return vf3_native_motion_bank_load_clips(bank, file, kind == 7 ? wolf_clips : akira_clips);
}

int vf3_native_motion_bank_load_clips(vf3_native_motion_bank *bank, const MtFile *file,
    const vf3_native_fight_clip clips[VF3_NATIVE_POSE_COUNT])
{
    if (!bank || !file || !clips || !clips[VF3_NATIVE_POSE_IDLE].id)
        return -1;
    *bank = (vf3_native_motion_bank){0};
    for (unsigned pose = 0; pose < VF3_NATIVE_POSE_COUNT; ++pose) {
        const vf3_native_fight_clip clip = clips[pose];
        if (!clip.id)
            continue;
        if (vf3_native_motion_load(file, clip.id, clip.cycle,
                &bank->views[pose], &bank->streams[pose]) != 0)
            return -2;
        if (!clip.cycle)
            bank->streams[pose].cycle = bank->views[pose].initial_cycle;
        bank->strike_keys[pose] = clip.strike_key;
    }
    return 0;
}

int vf3_native_move_motion_load(vf3_native_move_motion *motion, const MtFile *file,
                                uint16_t id, uint16_t impact_frame)
{
    if (!motion || !file || !id || !impact_frame)
        return -1;
    if (vf3_native_motion_load(file, id, 0, &motion->view, &motion->stream) != 0)
        return -2;
    const uint16_t cycle = motion->view.initial_cycle;
    if (cycle < 2 || impact_frame > cycle)
        return -2;
    motion->stream.cycle = cycle;
    motion->impact_frame = impact_frame;
    return 0;
}

static bool load_strike(vf3_native_strike *out, const void *data, size_t size,
                        unsigned id, unsigned cycle)
{
    MtHeadStrike strike;
    if (!data || !mt_head_strike(data, size, id, &strike) || strike.end > cycle)
        return false;
    /* Motion records start at frame one. Action ticks start at zero. */
    *out = (vf3_native_strike){
        .first = strike.first - 1u,
        .end = strike.end - 1u,
        .duration = cycle,
        .damage = strike.damage,
        .counter_vulnerable = strike.counter_vulnerable,
        .hit_flags = strike.hit_flags
    };
    return true;
}

int vf3_native_move_motion_load_authored(vf3_native_move_motion *motion, vf3_native_strike *strike,
    const MtFile *file, uint16_t id, const void *events, size_t events_size)
{
    if (!strike || vf3_native_move_motion_load(motion, file, id, 1) != 0 ||
        !load_strike(strike, events, events_size, id, motion->stream.cycle))
        return -1;
    motion->impact_frame = 0;
    return 0;
}

int vf3_native_motion_bank_load_events(vf3_native_motion_bank *bank, const void *data, size_t size)
{
    if (!bank)
        return -1;
    static const vf3_native_pose_state poses[VF3_NATIVE_BASIC_STRIKES] = {
        VF3_NATIVE_POSE_PUNCH, VF3_NATIVE_POSE_KICK
    };
    vf3_native_strike strikes[VF3_NATIVE_BASIC_STRIKES];
    for (unsigned i = 0; i < VF3_NATIVE_BASIC_STRIKES; ++i) {
        const vf3_native_pose_state pose = poses[i];
        if (!load_strike(&strikes[i], data, size, bank->views[pose].motion_id, bank->streams[pose].cycle))
            return -1;
    }
    memcpy(bank->strikes, strikes, sizeof strikes);
    bank->mothead = data;
    bank->mothead_size = size;
    return 0;
}

int vf3_native_motion_bank_load_punch_events(vf3_native_motion_bank *bank, const void *data, size_t size)
{
    const vf3_native_pose_state punch = VF3_NATIVE_POSE_PUNCH;
    if (!bank || !load_strike(&bank->strikes[0], data, size,
            bank->views[punch].motion_id, bank->streams[punch].cycle))
        return -1;
    bank->mothead = data;
    bank->mothead_size = size;
    return 0;
}

float vf3_native_motion_step_distance(const vf3_native_motion_bank *bank,
    vf3_native_pose_state pose, uint32_t frame, unsigned *period)
{
    *period = 0;
    if (!bank || pose < VF3_NATIVE_POSE_ADVANCE || pose > VF3_NATIVE_POSE_STEP_BACK)
        return 0.0f;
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
    const bool custom = fighter->active_preview_strike || fighter->active_preview_motion;
    const vf3_native_strike *strike = fighter->active_preview_strike
        ? fighter->active_preview_strike : vf3_native_fight_strike(fighter);
    if (!custom && strike)
        return fminf((float)cycle, 1.0f + (float)frame);
    unsigned impact, duration;
    if (strike) {
        impact = strike->first;
        duration = strike->duration;
    }
    if ((strike || vf3_native_fight_action_timing(fighter->action, &impact, &duration) == 0) &&
        (custom ? strike_key > 0u : strike_key > 1u)) {
        if (frame < impact)
            return 1.0f + (float)(strike_key - 1u) * (float)frame / (float)impact;
        const float recover = fminf(1.0f, (float)(frame - impact) /
                                          (float)(duration - impact));
        return (float)strike_key + (float)(cycle - strike_key) * recover;
    }
    switch (fighter->pose) {
    case VF3_NATIVE_POSE_GUARD:
    case VF3_NATIVE_POSE_GUARD_ENTRY:
        return fminf((float)strike_key, 1.0f + (float)frame);
    case VF3_NATIVE_POSE_GUARD_HOLD:
        return 1.0f + (float)(frame % (unsigned)cycle);
    case VF3_NATIVE_POSE_KNOCKOUT:
    case VF3_NATIVE_POSE_LAUNCHED:
    case VF3_NATIVE_POSE_COUNTER_STAGGER:
    case VF3_NATIVE_POSE_COUNTER_FALL:
    case VF3_NATIVE_POSE_COUNTER_LOW_FALL:
    case VF3_NATIVE_POSE_WIN:
        return fminf((float)cycle, 1.0f + (float)frame);
    case VF3_NATIVE_POSE_RETREAT:
        return (float)(cycle - frame % (cycle - 1u));
    default:
        return 1.0f + (float)(frame % (cycle - 1u));
    }
}

static float clip_frame(const vf3_native_fighter *fighter,
                        const vf3_native_motion_stream *stream, unsigned strike_key)
{
    return fighter->active_preview_motion && !strike_key
        ? fminf((float)stream->cycle, 1.0f + (float)(fighter->pose_frame > fighter->clip_start
                                                     ? fighter->pose_frame - fighter->clip_start : 0u))
        : animation_frame(fighter, stream->cycle, strike_key);
}

float vf3_native_motion_attack_travel(const vf3_native_motion_bank *bank,
    const vf3_native_fighter *fighter)
{
    if (!bank || !fighter || fighter->action_frame <= 0 ||
        (!fighter->reaction_travels && fighter->action != VF3_NATIVE_ACTION_PUNCH &&
         fighter->action != VF3_NATIVE_ACTION_KICK))
        return 0.0f;
    vf3_native_fighter sample = *fighter;
    sample.pose = fighter->action == VF3_NATIVE_ACTION_PUNCH
        ? VF3_NATIVE_POSE_PUNCH : VF3_NATIVE_POSE_KICK;
    const vf3_native_move_motion *custom = fighter->active_preview_motion;
    const vf3_native_motion_stream *stream = custom ? &custom->stream : &bank->streams[sample.pose];
    const unsigned strike_key = custom ? custom->impact_frame : bank->strike_keys[sample.pose];
    float previous[VF3_NATIVE_MOTION_CHANNELS], current[VF3_NATIVE_MOTION_CHANNELS];
    if (stream->cycle < 2u)
        return 0.0f;
    sample.pose_frame = (uint32_t)fighter->action_frame - 1u;
    if (vf3_native_motion_eval(stream, (int32_t)(clip_frame(&sample, stream, strike_key) * 256.0f), previous) != 0)
        return 0.0f;
    sample.pose_frame = (uint32_t)fighter->action_frame;
    if (vf3_native_motion_eval(stream, (int32_t)(clip_frame(&sample, stream, strike_key) * 256.0f), current) != 0)
        return 0.0f;
    const float travel = previous[2] - current[2]; /* the clip advances on -Z */
    return isfinite(travel) ? travel : 0.0f;
}

void vf3_native_motion_blend_channels(const float from[VF3_NATIVE_MOTION_CHANNELS],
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

static void step_fight_motion_events(vf3_native_motion_player *player,
    const vf3_native_motion_bank *bank, uint8_t kind, uint16_t motion, uint16_t frame)
{
    if (!player->initialized)
        vf3_native_title_hands_init(kind, player->hands);
    if (!bank->mothead)
        return;
    if (!player->initialized || motion != player->motion_id || frame < player->face_frame) {
        player->face_events = (MtHeadCursor){0};
        mt_head_open(bank->mothead, bank->mothead_size, motion, &player->face_events);
        player->hand_events = player->face_events;
    }
    vf3_native_title_hands_step(kind, player->hands, &player->hand_events, frame, false);
    player->face_frame = frame;
    MtHeadCommand command;
    while (mt_head_next(&player->face_events, frame, &command) == MT_HEAD_COMMAND) {
        if (command.data[0] != 0x11u)
            continue;
        /* 0x0c0aea5c selects from the costume descriptor. The Akira and Wolf
         * rows resolve to the same POL slots in their respective packages. */
        const unsigned mode = command.data[3];
        player->face_slot = mode == 8u ? 14u : mode >= 10u && mode <= 13u ? mode - 6u : 1u;
    }
}

void vf3_native_motion_player_events(vf3_native_motion_player *player,
    const vf3_native_motion_bank *bank, uint8_t kind, uint16_t motion, uint16_t frame)
{
    step_fight_motion_events(player, bank, kind, motion, frame);
    player->motion_id = motion;
    player->initialized = 1;
}

uint8_t vf3_native_fight_face_slot(const vf3_native_motion_player *player,
                                   unsigned round_tick, unsigned actor, bool active)
{
    (void)round_tick;
    (void)actor;
    (void)active;
    /* The two recorded eyelid sequences are opening-director commands, not
     * periodic fight events. Only MOTHEAD's authored events change a fight
     * face; no retail idle-blink interval has been observed. */
    return player->face_slot ? player->face_slot : 1;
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
    else if (clip == VF3_NATIVE_POSE_WIN && bank->streams[clip].cycle < 2u)
        clip = VF3_NATIVE_POSE_IDLE;  /* fighters whose win motion is not chosen yet */
    const vf3_native_move_motion *custom = fighter->active_preview_motion;
    const vf3_native_motion_stream *stream = custom ? &custom->stream : &bank->streams[clip];
    if (stream->cycle < 2u)
        return -2;
    const unsigned strike_key = custom ? custom->impact_frame : bank->strike_keys[clip];
    const float frame = clip_frame(fighter, stream, strike_key);
    float target[VF3_NATIVE_MOTION_CHANNELS];
    if (vf3_native_motion_eval(stream, (int32_t)(frame * 256.0f), target) != 0)
        return -2;
    for (unsigned i = 0; i < VF3_NATIVE_MOTION_CHANNELS; ++i)
        if (!isfinite(target[i]))
            return -2;
    const uint16_t motion = (uint16_t)(custom ? custom->view.motion_id : bank->views[clip].motion_id);
    const bool motion_changed = motion != player->motion_id;
    step_fight_motion_events(player, bank, fighter->fighter_kind, motion, (uint16_t)frame);
    player->motion_id = motion;

    /* The simulation already moves the fighter around the ring for steps and
     * strikes. Other clips keep a small amount of their root travel. */
    const bool locomotion = fighter->pose >= VF3_NATIVE_POSE_ADVANCE &&
                            fighter->pose <= VF3_NATIVE_POSE_STEP_BACK;
    const bool strike = fighter->pose == VF3_NATIVE_POSE_PUNCH ||
                        fighter->pose == VF3_NATIVE_POSE_KICK;
    /* A catch moves the fighter too (throw_path). */
    const float travel = locomotion || strike || fighter->throw_path || fighter->reaction_travels ? 0.0f : fighter->pose == VF3_NATIVE_POSE_KNOCKOUT ? 0.30f : 0.07f;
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
    if (fighter->pose != player->pose || fighter->pose_frame < player->pose_frame ||
        (custom && motion_changed)) {
        memcpy(player->transition_from, player->current, sizeof player->current);
        player->pose = fighter->pose;
        player->blend_tick = 0;
    }
    player->pose_frame = fighter->pose_frame;
    if (player->blend_tick < blend_ticks) {
        const float t = (float)++player->blend_tick / (float)blend_ticks;
        const float eased = t * t * (3.0f - 2.0f * t);
        vf3_native_motion_blend_channels(player->transition_from, target, eased, player->current);
    } else {
        memcpy(player->current, target, sizeof target);
    }
    return 0;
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

static void load_pose_kind(vf3_native_aim *aim, uint8_t kind, const float *record,
                           const float *bones)
{
    const size_t kind_bytes = VF3_NATIVE_POSE_KIND_WORDS * sizeof(float);
    memcpy(vf3_aim_p(aim, POSE_KIND_TABLE + kind * kind_bytes), record, kind_bytes);
    memcpy(vf3_aim_p(aim, POSE_ACTOR + 0xc0), bones, VF3_NATIVE_TITLE_BONE_WORDS * sizeof(float));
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
    load_pose_kind(&aim, kind, record, bones);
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
        !matrices || !isfinite(fraction))
        return -1;
    const uint8_t kind = fighter->fighter_kind;
    const float *record = vf3_native_title_pose_kind_words(kind);
    const float *bones = vf3_native_title_bone_words(kind);
    if (!record || !bones)
        return -1;
    fraction = fmaxf(0.0f, fminf(1.0f, fraction));
    float channels[VF3_NATIVE_MOTION_CHANNELS];
    uint16_t fields[VF3_NATIVE_POSE_FIELDS];
    vf3_native_motion_blend_channels(player->previous, player->current, fraction, channels);
    if (vf3_native_motion_pack_pose_fields(channels + 21, fields) != 0)
        return -2;

    /* Use the look anchor from this motion frame with zero dynamic offsets.
     * The preview has no separate tracked head target. */
    vf3_native_aim aim = prepare_pose(workspace, kind, (uint16_t)-10923, channels, fields);
    load_pose_kind(&aim, kind, record, bones);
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
    *height = matrices[0][13];
    return 0;
}

int vf3_native_fight_motion_body(vf3_native_pose_workspace *workspace,
    const vf3_native_fighter *fighter, const vf3_native_motion_player *player,
    const float origin[3], float points[28][3], float center[3])
{
    float joints[VF3_NATIVE_ATTACHMENT_COUNT][16], height;
    if (!origin || !points || !center ||
        vf3_native_fight_motion_pose(workspace, fighter, player, 1.0f, &height, joints, NULL) != 0)
        return -1;
    vf3_native_aim aim = { .ram = workspace->memory, .ram_base = POSE_RAM_BASE,
                           .ram_bytes = POSE_RAM_BYTES };
    const float *local = vf3_aim_p(&aim, POSE_ARGUMENT);
    /* The other side is turned half way round, as retail turns it. */
    for (unsigned i = 0; i < 28; ++i) {
        points[i][0] = origin[0] + (float)fighter->facing * local[3 * i];
        points[i][1] = origin[1] + local[3 * i + 1];
        points[i][2] = origin[2] + (float)fighter->facing * local[3 * i + 2];
    }
    center[0] = origin[0] + (float)fighter->facing * joints[0][12];
    center[1] = origin[1] + joints[0][13];
    center[2] = origin[2] + (float)fighter->facing * joints[0][14];
    return 0;
}

int vf3_native_fight_motion_capsules(vf3_native_pose_workspace *workspace,
    const vf3_native_fighter *fighter, const vf3_native_motion_bank *bank,
    const vf3_native_motion_player *player, const float origin[3], vf3_native_action strike,
    vf3_native_capsule capsules[VF3_NATIVE_CAPSULE_LIMIT], float attachment_10[3])
{
    vf3_native_motion_player sample = *player;
    float joints[VF3_NATIVE_ATTACHMENT_COUNT][16], height;
    if (vf3_native_motion_player_step(&sample, bank, fighter) != 0 ||
        vf3_native_fight_motion_pose(workspace, fighter, &sample, 1.0f, &height, joints, NULL) != 0)
        return -1;
    vf3_native_pose_capsules(capsules, fighter, origin, joints, strike);
    if (attachment_10) {
        attachment_10[0] = origin[0] + (float)fighter->facing * joints[10][12];
        attachment_10[1] = origin[1] + joints[10][13];
        attachment_10[2] = origin[2] + joints[10][14];
    }
    return 0;
}
