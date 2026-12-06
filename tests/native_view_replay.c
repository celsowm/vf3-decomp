/* Render the extracted fighters and their real POL textures offscreen. */
#include "fighter_view.h"
#include "fight_camera.h"
#include "asset_pack.h"
#include "akira_parts.h"
#include "wolf_parts.h"
#include "matrix.h"
#include "motion_pose.h"

#include <errno.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct {
    uint8_t *data;
    size_t size;
} blob;

#define MAX_PREVIEW_SLOTS 64u

static int load(vf3_asset_pack *pack, const char *name, blob *out)
{
    size_t size = 0;
    if (vf3_asset_pack_read(pack, name, NULL, 0, &size) != -2 || !size)
        return -1;
    out->data = (uint8_t *)malloc(size);
    if (!out->data || vf3_asset_pack_read(pack, name, out->data, size, NULL) != 0) {
        free(out->data);
        out->data = NULL;
        return -1;
    }
    out->size = size;
    return 0;
}

static void release(blob *b)
{
    free(b->data);
    b->data = NULL;
    b->size = 0;
}

static int load_view(SDL_Renderer *renderer, vf3_asset_pack *pack,
                     const char *stem,
                     vf3_fighter_raster *raster,
                     vf3_fighter_view *view)
{
    char pol_name[128], tex_name[128];
    blob pol = {0}, tex = {0};
    int rc = -1;
    snprintf(pol_name, sizeof pol_name, "%s.POL", stem);
    snprintf(tex_name, sizeof tex_name, "%s.TEX", stem);
    if (load(pack, pol_name, &pol) != 0 || load(pack, tex_name, &tex) != 0 ||
        pol.size > UINT32_MAX)
        goto done;
    if (strcmp(stem, "ROB_AKI") == 0)
        rc = vf3_native_akira_body_init(renderer, pol.data, (uint32_t)pol.size,
                                       tex.data, tex.size, raster, view);
    else if (strcmp(stem, "ROB_WO2") == 0)
        rc = vf3_native_wolf_body_init(renderer, pol.data, (uint32_t)pol.size,
                                      tex.data, tex.size, raster, view);
    else
        rc = vf3_fighter_view_init_raster(renderer, pol.data, (uint32_t)pol.size,
                                          tex.data, tex.size, raster, view);
done:
    release(&tex);
    release(&pol);
    return rc;
}

static int parse_u32(const char *text, uint32_t *out)
{
    char *end = NULL;
    unsigned long value;
    if (!text || !*text || !out)
        return -1;
    errno = 0;
    value = strtoul(text, &end, 0);
    if (errno == ERANGE || end == text || *end || value > UINT32_MAX)
        return -1;
    *out = (uint32_t)value;
    return 0;
}

static int read_pose_matrices(const char *path,
                             float matrices[VF3_NATIVE_BONE_COUNT]
                                            [VF3_NATIVE_BONE_MATRIX_FLOATS])
{
    uint8_t bytes[VF3_NATIVE_BONE_COUNT * VF3_NATIVE_BONE_MATRIX_FLOATS * 4u];
    FILE *file = fopen(path, "rb");
    if (!file)
        return -1;
    const size_t expected = sizeof bytes;
    const size_t count = fread(bytes, 1, expected, file);
    const int extra = fgetc(file);
    const int failed = ferror(file);
    fclose(file);
    if (count != expected || extra != EOF || failed)
        return -1;
    for (size_t word = 0; word < expected / 4u; ++word) {
        const uint8_t *p = bytes + word * 4u;
        const uint32_t bits = (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
                              ((uint32_t)p[2] << 16) |
                              ((uint32_t)p[3] << 24);
        float *matrix_words = (float *)matrices;
        memcpy(&matrix_words[word], &bits, sizeof bits);
        if (!isfinite(matrix_words[word]))
            return -1;
    }
    return 0;
}

static int has_model_slot(const vf3_fighter_view *view, uint32_t slot)
{
    for (uint32_t i = 0; i < view->scene.model_count; ++i)
        if (view->scene.models[i].slot_index == slot)
            return 1;
    return 0;
}

static void draw_slots(SDL_Renderer *renderer, vf3_fighter_view *view,
                       const vf3_native_fighter *fighter,
                       const uint32_t *slots, size_t slot_count,
                       float center_x, float ground_y, float scale)
{
    for (size_t i = 0; i < slot_count; ++i)
        vf3_fighter_view_draw_model_slot(renderer, view, fighter, slots[i],
                                         center_x, ground_y, scale);
}

static size_t collect_model_slots(const vf3_fighter_view *view,
                                  uint32_t *slots, size_t capacity)
{
    size_t count = 0;
    for (uint32_t i = 0; i < view->scene.model_count; ++i) {
        const uint32_t slot = view->scene.models[i].slot_index;
        size_t at = 0;
        while (at < count && slots[at] < slot)
            ++at;
        if (at < count && slots[at] == slot)
            continue;
        if (count == capacity)
            return 0;
        memmove(&slots[at + 1], &slots[at], (count - at) * sizeof *slots);
        slots[at] = slot;
        ++count;
    }
    return count;
}

static int check_st01_camera_filter(void)
{
    /* Input and output of 0x8C08F11C, captured on ST01 from states
     * 28, dense 20 and dense 33. */
    static const struct {
        vf3_camera_filter before, after;
        float desired_eye[3], desired_target[3];
    } samples[] = {
        {
            {{7.6504421f, 7.1383858f, -3.8254113f}, {3.7117469f, 6.1181273f, 0.5461227f}, -1790, 7649, 8530, 31},
            {{7.5528789f, 7.0092249f, -3.7228665f}, {3.7107208f, 6.1166153f, 0.5456736f}, -1608, 7644, 8531, 30},
            {6.4309034f, 5.5238776f, -2.5436020f}, {3.7052870f, 6.1086087f, 0.5432950f}
        },
        {
            {{6.8435211f, 6.3119793f, -3.0013421f}, {3.7062218f, 6.1098723f, 0.5436998f}, -445, 7556, 8531, 20},
            {{6.7960272f, 6.2774491f, -2.9548573f}, {3.7060676f, 6.1096377f, 0.5436320f}, -375, 7546, 8531, 19},
            {6.2498474f, 5.8803563f, -2.4202847f}, {3.7052574f, 6.1084051f, 0.5432757f}
        },
        {
            {{6.5931520f, 6.0421333f, -2.2611864f}, {4.1975470f, 5.9486022f, 0.7777742f}, -252, 6963, 8538, 0},
            {{6.6215711f, 6.0448155f, -2.2363183f}, {4.2347426f, 5.9448519f, 0.7991327f}, -270, 6950, 8538, 0},
            {6.8736529f, 6.0686088f, -2.0157402f}, {4.4933052f, 5.9187851f, 0.9476033f}
        }
    };
    static const float expected_view[] = {
        0.7429438f, -0.1143076f, 0.6595213f, 0.0f,
        0.0f, 0.9853104f, 0.1707730f, 0.0f,
        -0.6693538f, -0.1268747f, 0.7320302f, 0.0f,
        -3.1232944f, -5.6736741f, -9.0649891f, 1.0f
    };
    float view[16];
    vf3_native_camera_view(&samples[0].before, view);
    for (unsigned i = 0; i < 16; ++i)
        if (fabsf(view[i] - expected_view[i]) > 0.000004f)
            return 0;

    for (unsigned i = 0; i < SDL_arraysize(samples); ++i) {
        vf3_camera_filter camera = samples[i].before;
        vf3_camera_goal goal = {
            .eye_gain = {-0.049999997f, 0.119999997f, 0.079999998f},
            .target_gain = {-0.099999994f, 0.159999996f, 0.119999997f},
            .lens_floor = 28.0f, .lens_limit = 200.0f, .lens_offset = 0.61746573f,
            .lens_width = 21.956041f, .lens_distance = 50.0f
        };
        memcpy(goal.eye, samples[i].desired_eye, sizeof goal.eye);
        memcpy(goal.target, samples[i].desired_target, sizeof goal.target);
        vf3_native_camera_filter(&camera, &goal);
        const vf3_camera_filter *expected = &samples[i].after;
        for (unsigned j = 0; j < 3; ++j)
            if (fabsf(camera.eye[j] - expected->eye[j]) > 0.000002f ||
                fabsf(camera.target[j] - expected->target[j]) > 0.000002f)
                return 0;
        if (camera.pitch != expected->pitch || camera.yaw != expected->yaw ||
            camera.lens != expected->lens || camera.lens_ticks != expected->lens_ticks)
            return 0;
    }
    return 1;
}

static int check_st01_heightmap(const vf3_stage_heightmap *terrain)
{
    /* FR4 and FR5 at 0x8C068E0E entry, and FR0 on return. */
    static const float samples[][3] = {
        {2.99651003f, .0886093527f, 4.73403025f},
        {3.10205197f, .0634320304f, 4.72996283f},
        {3.11243081f, .208904579f, 4.73826551f},
        {3.29170036f, .0524898283f, 4.72523928f}
    };
    for (size_t i = 0; i < SDL_arraysize(samples); ++i)
        if (fabsf(vf3_stage_height(terrain, samples[i][0], samples[i][1]) -
                  samples[i][2]) > 0.000003f)
            return 0;
    return vf3_stage_height(terrain, -13.0f, 13.0f) ==
           vf3_stage_height(terrain, -12.0f, 12.0f);
}

static int check_live_anchors(void)
{
    /* ST01 dense state 33, at 0x8C08E68C. Both contact words have bit 2.
     * The first actor uses row 10 and the second uses row 1. */
    const vf3_camera_actor actors[2] = {
        {.position = {2.10765672f, 4.73512983f, .602737725f},
         .attachment_1 = {4.16521168f, 6.05852270f, -.892523527f},
         .attachment_10 = {4.11959791f, 5.75946140f, -.679494023f},
         .flags = 0xa4000000u, .traits = 0x10004u, .correction_angle = -10281},
        {.position = {4.94870043f, 6.04606676f, -1.27719259f},
         .attachment_1 = {5.23147297f, 6.23853302f, -1.46453166f},
         .attachment_10 = {4.94870043f, 6.04606676f, -1.27719259f},
         .flags = 0x8c020000u, .traits = 0x8004u, .correction_angle = 24320}
    };
    const float expected[2][3] = {
        {4.11959791f, 5.75946140f, .679494023f},
        {5.23147297f, 6.23853302f, 1.46453166f}
    };
    float anchors[2][3];
    vf3_native_camera_anchors(actors, 0, anchors);
    return memcmp(expected, anchors, sizeof expected) == 0;
}

static int check_cinematic_follow(void)
{
    /* Mode 7, ST01 states 26 and 27. See flycast_camera_state.py --mode7-trace. */
    static const struct {
        unsigned phase;
        uint32_t flags;
        vf3_camera_filter before, after;
        vf3_cinematic_actor actors[2];
        float motion_eye[3], second_attachment_1[3];
    } samples[] = {
        {1, 0x150001u,
         {.eye = {.695244014f, 6.53235483f, -.0302917212f},
          .target = {-.798756301f, 6.33818579f, .074493438f}, .lens = 10522},
         {.eye = {.695105612f, 6.53238392f, -.0297250319f},
          .target = {-.754672348f, 6.32504177f, .105485678f},
          .pitch = -1475, .yaw = 15415, .lens = 10698},
         {{.attachment_10 = {.963571131f, 6.02862597f, 0.0f},
           .flags = 0x400000u, .motion_flags = 0x400000u, .motion_phase = 1,
           .heading = 16367, .side = 1},
          {.attachment_10 = {-.857993543f, 5.99358225f, -.00304490258f}}},
         {.695013344f, 6.53240395f, .0293472391f},
         {-.725283086f, 6.31627941f, -.126147181f}},
        {3, 0x120001u,
         {.eye = {5.25555182f, 14.6930752f, -3.44130325f},
          .target = {1.97532153f, 5.65441561f, -.60712409f}, .lens = 6603},
         {.eye = {5.28050089f, 14.8194160f, -3.57156444f},
          .target = {1.99132907f, 5.63809347f, -.605499506f},
          .pitch = -11696, .yaw = 8730, .lens = 6558},
         {{.attachment_10 = {3.19006658f, 4.79876804f, .149438173f},
           .flags = 0x86020000u, .motion_flags = 0x8e020000u,
           .heading = 20831, .side = 1},
          {.attachment_10 = {1.29416227f, 5.96600389f, 1.01065731f}}},
         {2.80442071f, 4.95332289f, -.217662141f},
         {1.47754169f, 6.28706980f, .996924281f}}
    };
    for (size_t i = 0; i < SDL_arraysize(samples); ++i) {
        vf3_camera_filter camera = samples[i].before;
        vf3_cinematic_camera director = {samples[i].flags, 7, (uint8_t)samples[i].phase};
        vf3_native_camera_mode7(&camera, &director, 0, true, samples[i].actors,
            samples[i].motion_eye, samples[i].second_attachment_1);
        const vf3_camera_filter *expected = &samples[i].after;
        if (camera.lens != expected->lens || camera.pitch != expected->pitch ||
            camera.yaw != expected->yaw || samples[i].flags != director.flags ||
            director.mode != 7 || director.phase != samples[i].phase)
            return 0;
        for (unsigned axis = 0; axis < 3; ++axis) {
            if (fabsf(camera.eye[axis] - expected->eye[axis]) > .000002f ||
                fabsf(camera.target[axis] - expected->target[axis]) > .000002f)
                return 0;
        }
    }
    return 1;
}

static float framing_ground(const void *terrain, float x, float z)
{
    return vf3_stage_height(terrain, x, z);
}

static float framing_flat_ground(const void *terrain, float x, float z)
{
    (void)terrain;
    (void)x;
    (void)z;
    return 5.0f;
}

static int check_camera_stage_floor(void)
{
    /* Exercise the 0x0C116128 floor clamp with identical framing inputs.
     * Use a profile whose minimum distance dominates the projection. */
    vf3_camera_framing framing = {
        .anchor = {{-.5f, 6.5f, 0.0f}, {.5f, 6.5f, 0.0f}},
        .filtered_anchor = {{-.5f, 6.5f, 0.0f}, {.5f, 6.5f, 0.0f}},
        .follow_both = true, .reset = true,
    };
    const vf3_camera_filter camera = {.lens = 8538};
    vf3_camera_profile profile = vf3_native_camera_normal_profile();
    profile.minimum_distance = 8.0f;
    const uint8_t stages[] = {1, 12};
    const float expected_target[] = {6.6f, 9.7f};
    for (unsigned i = 0; i < SDL_arraysize(stages); ++i) {
        float eye[3], target[3];
        framing.stage = stages[i];
        vf3_native_camera_frame(&framing, &camera, &profile, framing_flat_ground,
                                NULL, eye, target);
        if (fabsf(target[1] - expected_target[i]) > .00001f ||
            fabsf(eye[1] - expected_target[i] - profile.eye_height_offset) > .00001f) {
            fprintf(stderr, "ST%02X camera heights %.6f %.6f differ from the retail floor clamp\n",
                    (unsigned)stages[i], eye[1], target[1]);
            return 0;
        }
    }
    return 1;
}

static int check_st01_framing(const vf3_stage_heightmap *terrain)
{
    /* State 28 and dense states 20 and 33, 0x8C08FFD0 input and output. */
    static const struct {
        vf3_camera_framing framing;
        vf3_camera_filter camera;
        float eye[3], target[3], edge_bias;
        float previous_yaw;
        float orbit_eye[3], orbit_target[3];
    } samples[] = {
        {
            {.anchor = {{2.98992038f, 5.57200146f, -.020464832f},
                        {4.39872837f, 5.69707251f, .912855923f}},
             .filtered_anchor = {{2.96735978f, 4.99914742f, .0374636203f},
                                 {4.29674101f, 5.55956459f, .961912811f}},
             .yaw = .725470901f, .actor_kind = {4, 7}, .follow_both = true},
            {.eye = {7.65044212f, 7.13838577f, -3.82541132f},
             .target = {3.71174693f, 6.11812735f, .54612273f}, .lens = 8530},
            {6.21532249f, 6.08799982f, -2.39714265f}, {3.69432425f, 5.92799950f, .446195543f}, 0,
            .725566804f, {6.47462988f, 5.45765114f, -2.58725834f}, {3.70529842f, 6.10868931f, .543302536f}
        },
        {
            {.anchor = {{3.37449932f, 5.77091074f, .229599819f},
                        {4.17240334f, 5.53096485f, .762911439f}},
             .filtered_anchor = {{3.13933897f, 5.61161852f, .0822033435f},
                                 {4.30731487f, 5.57016277f, .962762654f}},
             .yaw = .724416316f, .actor_kind = {4, 7}, .follow_both = true},
            {.eye = {6.84352112f, 6.31197929f, -3.00134206f},
             .target = {3.70622182f, 6.10987234f, .543699801f}, .lens = 8531},
            {6.29144955f, 6.08799982f, -2.34973860f}, {3.77345133f, 5.92799950f, .496255606f}, 0,
            .724512160f, {6.25638151f, 5.86629391f, -2.42373848f}, {3.70525789f, 6.10840750f, .543275952f}
        },
        {
            {.anchor = {{4.11959791f, 5.75946140f, .679494023f},
                        {5.23147297f, 6.23853302f, 1.46453166f}},
             .filtered_anchor = {{3.98279166f, 5.66889143f, .594644308f},
                                 {4.90591288f, 6.22096062f, 1.25023353f}},
             .yaw = .722115338f, .actor_kind = {4, 7}, .follow_both = true},
            {.eye = {6.59315205f, 6.04213333f, -2.26118636f},
             .target = {4.19754696f, 5.94860220f, .777774215f}, .lens = 8538},
            {7.23418856f, 6.10147524f, -1.85551858f}, {4.70756960f, 5.94147539f, 1.09463048f}, .0576220974f,
            .722211242f, {6.59315205f, 6.04213333f, -2.26118636f}, {4.19754696f, 5.94860220f, .777774215f}
        }
    };
    const vf3_camera_profile profile = vf3_native_camera_normal_profile();
    for (size_t i = 0; i < SDL_arraysize(samples); ++i) {
        vf3_camera_framing framing = samples[i].framing;
        framing.stage = 1;
        vf3_camera_orbit orbit = { .yaw = samples[i].previous_yaw };
        vf3_native_camera_orbit(&orbit, framing.anchor, samples[i].orbit_eye,
                                     samples[i].orbit_target, false, &profile);
        if (orbit.yaw != framing.yaw || orbit.velocity != 0.0f || orbit.reverse) {
            fprintf(stderr, "camera orbit %zu yaw %.9g expected %.9g\n",
                    i, orbit.yaw, framing.yaw);
            return 0;
        }
        framing.yaw = orbit.yaw;
        float eye[3], target[3];
        vf3_native_camera_frame(&framing, &samples[i].camera, &profile, framing_ground,
                                    terrain, eye, target);
        if (fabsf(framing.edge_bias - samples[i].edge_bias) > .000004f) {
            fprintf(stderr, "camera framing %zu bias %.9g expected %.9g\n",
                    i, framing.edge_bias, samples[i].edge_bias);
            return 0;
        }
        for (unsigned axis = 0; axis < 3; ++axis) {
            if (fabsf(eye[axis] - samples[i].eye[axis]) > .000025f ||
                fabsf(target[axis] - samples[i].target[axis]) > .000025f) {
                fprintf(stderr, "camera framing %zu axis %u eye %.9g expected %.9g target %.9g expected %.9g\n",
                        i, axis, eye[axis], samples[i].eye[axis], target[axis], samples[i].target[axis]);
                return 0;
            }
        }
    }
    return 1;
}

static int check_st01_camera_motion(void)
{
    /* 0x8C08EBE8 and 0x8C08EBD0 entry/exit at ST01 state 28 and dense state 20. */
    static const struct {
        vf3_camera_motion_parameters parameters;
        vf3_camera_motion before, after;
        float input[3];
    } samples[] = {
        {{.4f, .32f, .88f, .128f, .24f, .96f},
         {{6.47462988f, 5.45765114f, -2.58725834f}, {-.0519285053f, .0698682666f, .0543871261f}},
         {{6.43090343f, 5.52387762f, -2.54360199f}, {-.0437262841f, .0662269071f, .0436562002f}},
         {6.21532249f, 6.08799982f, -2.39714265f}},
        {{.4f, .32f, .88f, .128f, .24f, .96f},
         {{6.25638151f, 5.86629391f, -2.42373848f}, {-.00742502278f, .0159803778f, .00392454211f}},
         {{6.24984741f, 5.88035631f, -2.42028475f}, {-.00653401995f, .0140627315f, .00345359696f}},
         {6.29144955f, 6.08799982f, -2.34973860f}},
        {{.24f, .32f, .72f, .128f, .24f, .96f},
         {{3.70529842f, 6.10868931f, .543302536f}, {-1.58523326e-5f, -.00011148426f, -1.04890059e-5f}},
         {{3.70528698f, 6.10860872f, .543294966f}, {-1.14136792e-5f, -8.026867e-5f, -7.5520843e-6f}},
         {3.69432425f, 5.92799950f, .446195543f}},
        {{.32f, .32f, .8f, .128f, .24f, .96f},
         {{2.96081328f, 4.91539860f, .0472560972f}, {.00782723352f, .0907455534f, -.0109100332f}},
         {{2.96735978f, 4.99914742f, .0374636203f}, {.00654566614f, .0837488398f, -.00979247596f}},
         {2.98992038f, 5.57200146f, -.0204648320f}}
    };
    for (size_t i = 0; i < SDL_arraysize(samples); ++i) {
        vf3_camera_motion motion = samples[i].before;
        vf3_native_camera_motion(&motion, samples[i].input, &samples[i].parameters, 0);
        for (unsigned axis = 0; axis < 3; ++axis) {
            if (fabsf(motion.position[axis] - samples[i].after.position[axis]) > .000002f ||
                fabsf(motion.velocity[axis] - samples[i].after.velocity[axis]) > .000002f) {
                fprintf(stderr, "camera motion %zu axis %u pos %.9g speed %.9g\n",
                        i, axis, motion.position[axis], motion.velocity[axis]);
                return 0;
            }
        }
    }
    return 1;
}

static int check_st01_reference_projection(void)
{
    /* Actor midpoint and clip-space W from Flycast on ST01 at frame 8400.
     * The expected screen points come from the full matrix at 0x0C19D4D8. */
    const vf3_stage_camera camera = { .x = 3.7331674f, .y = 4.7264934f,
        .z = -0.4719293f, .depth = 6.1411948f };
    vf3_stage_camera tracked = {
        .filter = {.eye = {7.6504421f, 7.1383858f, -3.8254113f},
                   .pitch = -1790, .yaw = 7649, .lens = 8530},
        .lens_scale = 1.0f,
        .tracking = true
    };
    vf3_native_camera_view(&tracked.filter, tracked.view);
    static const float landmarks[][6] = {
        {2.9698882f, 4.7290626f,  0.0337364f, 355.57267f, 444.22811f, 6.27399f},
        {4.4964466f, 4.7239242f, -0.9775950f, 600.55773f, 458.79608f, 6.00840f},
        {3.8581135f, 4.7242851f, -0.7999894f, 516.74520f, 443.58638f, 6.29932f},
        {2.9365213f, 4.7216301f,  0.6664261f, 282.33866f, 468.92506f, 5.83412f},
        {5.0297341f, 4.7184582f, -2.2126434f, 745.26315f, 431.79103f, 6.56171f},
    };
    const vf3_stage_camera *cameras[] = {&camera, &tracked};
    for (size_t c = 0; c < SDL_arraysize(cameras); ++c) {
        for (size_t i = 0; i < SDL_arraysize(landmarks); ++i) {
            const float *point = landmarks[i];
            const vf3_stage_projection result =
                vf3_stage_project(cameras[c], point[0], point[1], point[2]);
            if (fabsf(result.x - point[3]) > 0.002f ||
                fabsf(result.y - point[4]) > 0.002f ||
                fabsf(result.depth - point[5]) > 0.00001f)
                return 0;
        }
    }
    return 1;
}

static int check_st0c_stage(vf3_asset_pack *pack)
{
    blob collision = {0};
    vf3_stage_heightmap terrain;
    const int opened = load(pack, "ST0C.CLI", &collision) == 0 &&
        vf3_stage_heightmap_open(&terrain, 0x0c, collision.data, collision.size);
    /* The two cells written by the retail stage loader and an unpatched cell. */
    const int height_ok = opened &&
        fabsf(vf3_stage_height(&terrain, -5.8f, -8.8f) - 8.68574905f) < .00001f &&
        fabsf(vf3_stage_height(&terrain, -5.8f, 8.0f) - 9.70499992f) < .00001f &&
        fabsf(vf3_stage_height(&terrain, -1.0f, 0.0f) - 8.33600044f) < .00001f;
    release(&collision);
    if (!height_ok)
        return 0;

    /* ST0C Flycast state 12, seeded with its published camera and lens. */
    const vf3_stage_camera seed = {
        .filter = {.eye = {1.37405324f, 9.96202660f, 1.12413716f},
                   .pitch = 97, .yaw = 9688, .lens = 8192},
        .tracking = true
    };
    const vf3_stage_camera camera = vf3_stage_camera_blend(seed, seed, 1.0f);
    /* The four packets at 0x8C03F830 for CP_SKY09.BIN in state 12. */
    static const vf3_stage_sky_sprite expected[] = {
        {0.0f, 0.0f, 1279.68f, 20.0f, .96875f, .99609375f, .9921875f},
        {0.0f, 408.0f, 1279.68f, 90.0f, .96875f, .6953125f, .6875f},
        {-522.449951f, 14.25f, 1279.68f, 400.0f, .96875f, .99609375f, .6875f},
        {755.939941f, 14.25f, 1279.68f, 400.0f, .96484375f, .99609375f, .6875f}
    };
    vf3_stage_sky_sprite sprites[4];
    if (vf3_stage_st0c_sky(&camera.filter, sprites) != SDL_arraysize(expected))
        return 0;
    for (size_t i = 0; i < SDL_arraysize(expected); ++i) {
        const vf3_stage_sky_sprite want = expected[i], got = sprites[i];
        if (fabsf(want.x - got.x) > .001f || want.y != got.y ||
            fabsf(want.width - got.width) > .001f || want.height != got.height ||
            want.u_end != got.u_end || want.v_start != got.v_start || want.v_end != got.v_end) {
            fprintf(stderr, "ST0C sky sprite %zu differs from Flycast\n", i);
            return 0;
        }
    }
    static const float landmarks[][6] = {
        {-.578830004f, 10.2586222f, -3.49967670f, 693.204967f, 194.283723f, 2.98914061f},
        {-2.43308496f, 8.98548317f, -3.30488443f, 373.398744f, 467.038071f, 4.34570943f},
    };
    for (size_t i = 0; i < SDL_arraysize(landmarks); ++i) {
        const float *point = landmarks[i];
        const vf3_stage_projection result = vf3_stage_project(&camera, point[0], point[1], point[2]);
        if (fabsf(result.x - point[3]) > .002f ||
            fabsf(result.y - point[4]) > .002f ||
            fabsf(result.depth - point[5]) > .00001f) {
            fprintf(stderr, "ST0C landmark %zu: %.9g %.9g depth %.9g\n",
                    i, result.x, result.y, result.depth);
            return 0;
        }
    }
    return 1;
}

static int check_st01_sky(void)
{
    /* Camera terms in the integer scroll bins for frame 35: X=1468,
     * Y=-29. Compare the resulting TA rectangles and atlas endpoints. */
    const vf3_camera_filter camera = {.yaw = 6986, .pitch = -230, .lens = 8530};
    static const vf3_stage_sky_sprite expected[] = {
        {0.0f, 318.0f, 1320.96f, 180.0f, 1.0f, .859375f, .8515625f, 0, false},
        {-1893.72f, -28.25f, 1320.96f, 350.0f, 1.0f, .99609375f, .7265625f, 0, true},
        {-574.05f, -28.25f, 1320.96f, 350.0f, 1.0f, .7265625f, .453125f, 0, true}
    };
    vf3_stage_sky_sprite sprites[VF3_STAGE_SKY_MAX_SPRITES];
    if (vf3_stage_st01_sky(&camera, 0.0f, 640.0f, sprites) != SDL_arraysize(expected)) {
        fprintf(stderr, "ST01 sky sprite count differs from Flycast\n");
        return 0;
    }
    for (unsigned i = 0; i < SDL_arraysize(expected); ++i) {
        const vf3_stage_sky_sprite got = sprites[i], want = expected[i];
        if (fabsf(got.x - want.x) > .002f || got.y != want.y ||
            fabsf(got.width - want.width) > .002f || got.height != want.height ||
            got.u_end != want.u_end || got.v_start != want.v_start || got.v_end != want.v_end ||
            got.texture_page != want.texture_page || got.nearest != want.nearest) {
            fprintf(stderr, "ST01 sky sprite %u differs from Flycast\n", i);
            return 0;
        }
    }
    return 1;
}

static int check_attachment_projection(SDL_Renderer *renderer)
{
    PolMeshVertex points[3] = { { .z = -0.6f }, { .x = 0.25f }, { .y = 0.3f, .z = 0.5f } };
    uint32_t indices[] = { 0, 1, 2 };
    PolMesh mesh = { .texture_index = POL_TEXTURE_NONE, .index_count = 3 };
    SDL_Vertex vertices[3];
    float depths[3];
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16] = {0};
    uint32_t texel = 0x00ff0000u;
    vf3_fighter_texture texture = { .pixels = &texel, .width = 1, .height = 1 };
    vf3_fighter_raster raster = {0};
    vf3_fighter_view view = { .scene = { .vertices = points, .vertex_count = 3,
        .indices = indices, .index_count = 3, .meshes = &mesh, .mesh_count = 1 },
        .vertices = vertices, .vertex_depth = depths, .raster = &raster };
    const vf3_stage_camera camera = { .x = -1.0f, .y = 6.6f, .z = 3.0f, .depth = 20.0f };
    const vf3_stage_projection root = vf3_stage_project(&camera, 2.0f, 7.0f, 1.0f);
    const vf3_native_fighter fighter = { .facing = -1, .action = VF3_NATIVE_IDLE };
    const float model_scale = 1.0f;
    int passed = 0;

    if (vf3_fighter_raster_init(renderer, 960, 540, &raster) != 0)
        return 0;
    vf3_fighter_raster_clear(&raster);
    raster.actor_scale = model_scale;
    raster.actor_depth = root.depth;
    vf3_native_matrix_identity(matrices[0]);
    if (vf3_fighter_view_draw_attachment_mesh(renderer, &view, &fighter, 0,
            matrices, NULL, 0, NULL, root.x, root.y, root.scale * model_scale) != 0)
        goto done;
    for (size_t i = 0; i < 3; ++i) {
        const vf3_stage_projection expected = vf3_stage_project(&camera,
            2.0f - points[i].x * model_scale, 7.0f + points[i].y * model_scale,
            1.0f + points[i].z * model_scale);
        if (fabsf(vertices[i].position.x - expected.x) > 0.001f ||
            fabsf(vertices[i].position.y - expected.y) > 0.001f ||
            fabsf(depths[i] - expected.depth) > 0.001f)
            goto done;
    }
    const int x = (int)((vertices[0].position.x + vertices[1].position.x +
                         vertices[2].position.x) / 3.0f);
    const int y = (int)((vertices[0].position.y + vertices[1].position.y +
                         vertices[2].position.y) / 3.0f);
    const size_t pixel = (size_t)y * raster.width + x;
    mesh.texture_index = 0;
    view.texture_count = 1;
    view.cpu_textures = &texture;
    vf3_fighter_raster_clear(&raster);
    if (vf3_fighter_view_draw_attachment_mesh(renderer, &view, &fighter, 0,
            matrices, NULL, 0, NULL, root.x, root.y, root.scale * model_scale) != 0 ||
        raster.pixels[pixel] != 0 || !isinf(raster.depth[pixel]))
        goto done;
    mesh.flags = 1u << 19;
    if (vf3_fighter_view_draw_attachment_mesh(renderer, &view, &fighter, 0,
            matrices, NULL, 0, NULL, root.x, root.y, root.scale * model_scale) != 0 ||
        (raster.pixels[pixel] & 0xffff0000u) != 0xffb20000u ||
        !isfinite(raster.depth[pixel]))
        goto done;
    texel = 0x800000ffu;
    mesh.flags = 0;
    raster.actor_depth -= 1.0f;
    if (vf3_fighter_view_draw_attachment_mesh(renderer, &view, &fighter, 0,
            matrices, NULL, 0, NULL, root.x, root.y, root.scale * model_scale) != 0 ||
        raster.pixels[pixel] != 0xff590059u)
        goto done;
    passed = 1;
done:
    vf3_fighter_raster_free(&raster);
    return passed;
}

static int slot_was_projected(const vf3_fighter_view *view, uint32_t slot)
{
    size_t visited = 0;
    for (uint32_t i = 0; i < view->scene.mesh_count; ++i) {
        const PolMesh *mesh = &view->scene.meshes[i];
        if (mesh->slot_index != slot)
            continue;
        for (uint32_t j = 0; j < mesh->index_count; ++j) {
            const uint32_t vertex = view->scene.indices[mesh->first_index + j];
            if (!isfinite(view->vertex_depth[vertex]))
                return 0;
            ++visited;
        }
    }
    return visited > 0;
}

static uint32_t vertex_at(const vf3_fighter_view *view, uint32_t slot,
                          const float point[3])
{
    for (uint32_t i = 0; i < view->scene.mesh_count; ++i) {
        const PolMesh *mesh = &view->scene.meshes[i];
        if (mesh->slot_index != slot)
            continue;
        for (uint32_t j = 0; j < mesh->index_count; ++j) {
            const uint32_t index = view->scene.indices[mesh->first_index + j];
            const PolMeshVertex *vertex = &view->scene.vertices[index];
            if (fabsf(vertex->x - point[0]) < 0.00005f &&
                fabsf(vertex->y - point[1]) < 0.00005f &&
                fabsf(vertex->z - point[2]) < 0.00005f)
                return index;
        }
    }
    return UINT32_MAX;
}

static int akira_shoulders_meet_torso(const vf3_fighter_view *view)
{
    const float sleeve[3] = {0.03150f, -0.09320f, -0.00480f};
    for (unsigned side = 0; side < 2; ++side) {
        const float sign = side ? -1.0f : 1.0f;
        const float arm[3] = {sleeve[0], sleeve[1], sign * sleeve[2]};
        const float torso[3] = {0.29931f, 0.11334f, sign * 0.18850f};
        const uint32_t a = vertex_at(view, 52u + 3u * side, arm);
        const uint32_t b = vertex_at(view, 50u, torso);
        if (a == UINT32_MAX || b == UINT32_MAX ||
            !isfinite(view->vertex_depth[a]) || !isfinite(view->vertex_depth[b]) ||
            fabsf(view->vertex_depth[a] - view->vertex_depth[b]) > 0.001f ||
            fabsf(view->vertices[a].position.x - view->vertices[b].position.x) > 0.015f ||
            fabsf(view->vertices[a].position.y - view->vertices[b].position.y) > 0.015f)
            return 0;
    }
    return 1;
}

static bool wolf_links_projected(const vf3_fighter_view *body)
{
    /* First-pass strips in ROB_WO2, confirmed in Flycast states 47 and 48. */
    static const struct {
        unsigned triangles, sources;
    } expected[VF3_NATIVE_ATTACHMENT_COUNT] = {
        [0] = {60, 1u << 0},
        [2] = {16, (1u << 0) | (1u << 2)},
        [3] = {88, (1u << 2) | (1u << 3)},
        [4] = {16, (1u << 3) | (1u << 4)},
        [6] = {16, (1u << 0) | (1u << 6)},
        [7] = {88, (1u << 6) | (1u << 7)},
        [8] = {16, (1u << 7) | (1u << 8)},
        [10] = {28, (1u << 0) | (1u << 10)},
        [11] = {60, (1u << 10) | (1u << 11)},
        [12] = {32, (1u << 11) | (1u << 12)},
        [13] = {16, (1u << 12) | (1u << 13)},
        [15] = {32, (1u << 11) | (1u << 15)},
        [16] = {16, (1u << 15) | (1u << 16)},
    };
    unsigned triangles[VF3_NATIVE_ATTACHMENT_COUNT] = {0};
    unsigned sources[VF3_NATIVE_ATTACHMENT_COUNT] = {0};
    for (uint32_t i = 0; i < body->scene.mesh_count; ++i) {
        const PolMesh *mesh = &body->scene.meshes[i];
        if (!mesh->linked)
            continue;
        if (mesh->attachment >= VF3_NATIVE_ATTACHMENT_COUNT)
            return false;
        triangles[mesh->attachment] += mesh->index_count / 3u;
        for (uint32_t offset = 0; offset < mesh->index_count; ++offset) {
            const uint32_t index = body->scene.indices[mesh->first_index + offset];
            const unsigned row = body->scene.vertices[index].attachment;
            if (row >= VF3_NATIVE_ATTACHMENT_COUNT || !isfinite(body->vertex_depth[index]))
                return false;
            sources[mesh->attachment] |= 1u << row;
        }
    }
    for (unsigned row = 0; row < VF3_NATIVE_ATTACHMENT_COUNT; ++row)
        if (triangles[row] != expected[row].triangles || sources[row] != expected[row].sources)
            return false;
    return true;
}

static bool akira_waist_projected(const vf3_fighter_view *body)
{
    static const uint8_t akira_textures[] = {13, 14, 13, 14, 6, 5};
    static const uint8_t akira_rows[] = {0, 0, 10, 10, 11, 11};
    const size_t batches = SDL_arraysize(akira_textures);
    uint32_t triangles = 0;
    size_t links = 0;
    unsigned seen_rows = 0;
    const unsigned expected_rows = (1u << 0) | (1u << 10) | (1u << 11);
    for (uint32_t i = 0; i < body->scene.mesh_count; ++i) {
        const PolMesh *mesh = &body->scene.meshes[i];
        if (!mesh->linked)
            continue;
        if (links >= batches || mesh->texture_index != akira_textures[links] ||
            mesh->attachment != akira_rows[links])
            return false;
        ++links;
        triangles += mesh->index_count / 3u;
        for (uint32_t offset = 0; offset < mesh->index_count; ++offset) {
            const uint32_t index = body->scene.indices[mesh->first_index + offset];
            const uint8_t row = body->scene.vertices[index].attachment;
            if (row >= VF3_NATIVE_ATTACHMENT_COUNT || !isfinite(body->vertex_depth[index]))
                return false;
            seen_rows |= 1u << row;
        }
    }
    return links == batches && triangles == 168u && seen_rows == expected_rows;
}

static int check_fighter_assembly(SDL_Renderer *renderer, vf3_asset_pack *pack)
{
    vf3_fighter_view head = {0}, body = {0};
    vf3_fighter_raster raster = {0};
    blob motion_asset = {0};
    MtFile motions;
    vf3_native_pose_workspace *workspace;
    int passed = 0;
    if (vf3_fighter_raster_init(renderer, 960, 540, &raster) != 0)
        return 0;
    workspace = vf3_native_pose_workspace_create();
    if (!workspace || load(pack, "MTAKIWOL.BIN", &motion_asset) != 0 ||
        motion_asset.size > UINT32_MAX ||
        mt_parse(motion_asset.data, (uint32_t)motion_asset.size, &motions) != 0)
        goto done;

    raster.actor_scale = 4.2f;
    raster.actor_depth = 22.0f;
    for (int wolf = 0; wolf <= 1; ++wolf) {
        if (load_view(renderer, pack, wolf ? "MKAO_WO2" : "MKAO_AKI", &raster, &head) != 0 ||
            load_view(renderer, pack, wolf ? "ROB_WO2" : "ROB_AKI", &raster, &body) != 0)
            goto done;

        vf3_native_fighter fighter = { .fighter_kind = wolf ? 7 : 0,
            .facing = wolf ? -1 : 1 };
        float matrices[VF3_NATIVE_ATTACHMENT_COUNT][VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS];
        float height;
        vf3_native_motion_bank bank;
        vf3_native_motion_player animation = {0};
        if (vf3_native_motion_bank_load(&bank, &motions, fighter.fighter_kind) != 0)
            goto done;
        const vf3_native_action actions[VF3_NATIVE_POSE_COUNT] = {
            [VF3_NATIVE_POSE_PUNCH] = VF3_NATIVE_ACTION_PUNCH,
            [VF3_NATIVE_POSE_KICK] = VF3_NATIVE_ACTION_KICK,
            [VF3_NATIVE_POSE_THROW] = VF3_NATIVE_ACTION_THROW,
            [VF3_NATIVE_POSE_HIT] = VF3_NATIVE_HIT,
            [VF3_NATIVE_POSE_KNOCKOUT] = VF3_NATIVE_KNOCKOUT,
        };
        for (unsigned pose = 0; pose < VF3_NATIVE_POSE_COUNT; ++pose) {
            fighter.pose = (vf3_native_pose_state)pose;
            fighter.action = actions[pose];
            for (uint32_t tick = 0; tick < 96; ++tick) {
                fighter.pose_frame = tick;
                if (vf3_native_motion_player_step(&animation, &bank, &fighter) != 0 ||
                    vf3_native_fight_motion_pose(workspace, &fighter, &animation, 0.5f,
                                                &height, matrices, NULL) != 0 || !isfinite(height)) {
                    fprintf(stderr, "motion failed for kind %u pose %u at tick %u\n",
                            fighter.fighter_kind, pose, tick);
                    goto done;
                }
                for (unsigned axis = 0; axis < 21; ++axis) {
                    const float jump = animation.current[axis] - animation.previous[axis];
                    if (fabsf(jump) > 0.65f) {
                        fprintf(stderr, "motion jump %g for kind %u pose %u at tick %u, channel %u\n",
                                jump, fighter.fighter_kind, pose, tick, axis);
                        goto done;
                    }
                }
                for (size_t forearm = 4; forearm <= 8; forearm += 4) {
                    const float *arm = matrices[forearm];
                    const float *hand = matrices[forearm + 1];
                    const float arm_length2 = arm[0]*arm[0] + arm[1]*arm[1] + arm[2]*arm[2];
                    float wrist[3], along = 0.0f;
                    for (size_t axis = 0; axis < 3; ++axis) {
                        wrist[axis] = hand[12 + axis] - arm[12 + axis];
                        along += wrist[axis] * arm[axis];
                    }
                    along /= arm_length2;
                    if (along < 0.15f || along > 0.40f)
                        goto done;
                    for (size_t axis = 0; axis < 3; ++axis)
                        if (fabsf(wrist[axis] - along * arm[axis]) > 0.0001f)
                            goto done;
                }
                if ((pose == VF3_NATIVE_POSE_GUARD || pose == VF3_NATIVE_POSE_PUNCH) &&
                    tick == 8u) {
                    vf3_fighter_raster_clear(&raster);
                    for (uint32_t i = 0; i < head.scene.vertex_count; ++i)
                        head.vertex_depth[i] = NAN;
                    for (uint32_t i = 0; i < body.scene.vertex_count; ++i)
                        body.vertex_depth[i] = NAN;
                    const int result = wolf
                        ? vf3_native_wolf_draw(renderer, &head, &body, &fighter, matrices,
                                                NULL, 480.0f, 310.0f, 180.0f)
                        : vf3_native_akira_draw(renderer, &head, &body, &fighter, matrices,
                                                NULL, 480.0f, 310.0f, 180.0f);
                    if (result != 0 || (!wolf && !akira_shoulders_meet_torso(&body))) {
                        fprintf(stderr, "shoulder seam opened for kind %u pose %u\n",
                                fighter.fighter_kind, pose);
                        goto done;
                    }
                    if (!(wolf ? wolf_links_projected(&body) : akira_waist_projected(&body))) {
                        fprintf(stderr, "linked geometry missing for kind %u in pose %u\n",
                                fighter.fighter_kind, pose);
                        goto done;
                    }
                }
            }
        }
        if (!slot_was_projected(&head, 1u) ||
            !slot_was_projected(&body, wolf ? 33u : 34u))
            goto done;
        vf3_fighter_view_free(&body);
        vf3_fighter_view_free(&head);
    }
    passed = 1;
done:
    vf3_native_pose_workspace_destroy(workspace);
    release(&motion_asset);
    vf3_fighter_view_free(&body);
    vf3_fighter_view_free(&head);
    vf3_fighter_raster_free(&raster);
    return passed;
}

static bool draw_st0b_platforms(SDL_Renderer *renderer, vf3_fighter_view *view,
                               const char *input_path)
{
    enum { FIRST_PLATFORM = 0xf20, PLATFORM_COUNT = 8, RECORD_WORDS = 33 };
    size_t size = 0;
    uint32_t *inputs = SDL_LoadFile(input_path, &size);
    bool ok = false;
    if (!inputs || size != PLATFORM_COUNT * RECORD_WORDS * sizeof *inputs)
        goto done;
    /* Diagnostic camera shared across the native and reference projections. */
    const vf3_stage_camera camera = {.y = 3.0f, .depth = 24.0f};
    size_t checked = 0;
    for (uint32_t slot = 0; slot < PLATFORM_COUNT; ++slot) {
        const uint32_t *record = inputs + slot * RECORD_WORDS;
        float region[16], reference[16];
        if (SDL_Swap32LE(record[0]) != FIRST_PLATFORM + slot)
            goto done;
        for (unsigned i = 0; i < 16; ++i) {
            const uint32_t a = SDL_Swap32LE(record[1 + i]);
            const uint32_t b = SDL_Swap32LE(record[17 + i]);
            memcpy(&region[i], &a, sizeof a);
            memcpy(&reference[i], &b, sizeof b);
            if (!isfinite(region[i]) || !isfinite(reference[i]))
                goto done;
        }
        if (!vf3_stage_view_draw_model(renderer, view, &camera, slot, region))
            goto done;
        for (uint32_t i = 0; i < view->scene.mesh_count; ++i) {
            const PolMesh *mesh = &view->scene.meshes[i];
            if (mesh->slot_index != slot)
                continue;
            for (uint32_t j = 0; j < mesh->index_count; ++j) {
                const uint32_t index = view->scene.indices[mesh->first_index + j];
                const PolMeshVertex *vertex = &view->scene.vertices[index];
                const float point[3] = {vertex->x, vertex->y, vertex->z};
                float world[3];
                vf3_native_matrix_transform_point(reference, point, world);
                const vf3_stage_projection expected = vf3_stage_project(&camera,
                    world[0], world[1], world[2]);
                if (!(fabsf(view->vertices[index].position.x - expected.x) <= 0.001f &&
                      fabsf(view->vertices[index].position.y - expected.y) <= 0.001f &&
                      fabsf(view->vertex_depth[index] - expected.depth) <= 0.001f))
                    goto done;
                ++checked;
            }
        }
    }
    printf("native_view_replay: ST0B compared %zu index projections with Flycast draw matrices\n",
           checked);
    ok = checked > 0;
done:
    SDL_free(inputs);
    return ok;
}

static bool check_st0b_heights(vf3_asset_pack *pack, const char *input_path)
{
    enum { REGION_WORDS = 21, CASE_WORDS = 3 + VF3_ST0B_PLATFORM_COUNT * REGION_WORDS };
    size_t size = 0;
    uint32_t *words = SDL_LoadFile(input_path, &size);
    blob collision = {0};
    vf3_stage_heightmap terrain;
    bool ok = false;
    const size_t record_bytes = CASE_WORDS * sizeof *words;
    if (!words || !size || size % record_bytes ||
        load(pack, "ST0B.CLI", &collision) != 0 ||
        !vf3_stage_heightmap_open(&terrain, 11, collision.data, collision.size))
        goto done;

    size_t failed = 0;
    vf3_st0b_platform platforms[VF3_ST0B_PLATFORM_COUNT];
    terrain.platforms = platforms;
    for (size_t c = 0; c < size / record_bytes; ++c) {
        float values[CASE_WORDS];
        for (size_t i = 0; i < CASE_WORDS; ++i) {
            const uint32_t bits = SDL_Swap32LE(words[c * CASE_WORDS + i]);
            memcpy(values + i, &bits, sizeof bits);
            if (!isfinite(values[i]))
                goto done;
        }
        for (unsigned i = 0; i < VF3_ST0B_PLATFORM_COUNT; ++i) {
            const float *region = values + 3 + i * REGION_WORDS;
            memcpy(platforms[i].matrix, region, sizeof platforms[i].matrix);
            memcpy(platforms[i].origin, region + 16, sizeof platforms[i].origin);
            memcpy(platforms[i].size_xz, region + 19, sizeof platforms[i].size_xz);
        }
        const float got = vf3_stage_height(&terrain, values[0], values[1]);
        if (memcmp(&got, &values[2], sizeof got) != 0) {
            fprintf(stderr, "ST0B case %zu (%g, %g): got %.9g, Flycast %.9g\n",
                    c + 1, values[0], values[1], got, values[2]);
            ++failed;
        }
    }
    printf("native_view_replay: ST0B height %zu/%zu match Flycast\n",
           size / record_bytes - failed, size / record_bytes);
    ok = !failed;
done:
    release(&collision);
    SDL_free(words);
    return ok;
}

int main(int argc, char **argv)
{
    SDL_Surface *surface = NULL;
    SDL_Renderer *renderer = NULL;
    vf3_asset_pack pack;
    int pack_open = 0;
    blob collision = {0};
    vf3_stage_heightmap terrain;
    vf3_fighter_view akira = {0}, jacky = {0}, stage = {0};
    vf3_native_fighter left = {0}, right = {0};
    const uint8_t bg_r = 13, bg_g = 24, bg_b = 43, bg_a = 255;
    uint32_t shared_slots[MAX_PREVIEW_SLOTS];
    uint32_t akira_slots[MAX_PREVIEW_SLOTS];
    uint32_t jacky_slots[MAX_PREVIEW_SLOTS];
    size_t shared_slot_count = 0, akira_slot_count = 0, jacky_slot_count = 0;
    size_t grid_slot_count = 0;
    int character_specific = 0;
    int grid_mode = 0, grid_jacky = 0;
    int jac_bone_candidate = 0, pose_loaded = 0;
    const char *pose_path = NULL;
    const char *st0b_inputs = NULL;
    const char *st0b_heights = NULL;
    float pose_matrices[VF3_NATIVE_BONE_COUNT][VF3_NATIVE_BONE_MATRIX_FLOATS];
    const char *output_path = "build/vf3_native_preview.png";
    uint32_t bg_pixel;
    size_t changed = 0;
    int result = 1;

    for (int i = 1; i < argc; ++i) {
        if (strcmp(argv[i], "--slot") == 0 && i + 1 < argc) {
            if (shared_slot_count == MAX_PREVIEW_SLOTS ||
                parse_u32(argv[++i], &shared_slots[shared_slot_count]) != 0) {
                fprintf(stderr, "native_view_replay: invalid --slot value\n");
                return 2;
            }
            ++shared_slot_count;
        } else if (strcmp(argv[i], "--aki-slot") == 0 && i + 1 < argc) {
            character_specific = 1;
            if (akira_slot_count == MAX_PREVIEW_SLOTS ||
                parse_u32(argv[++i], &akira_slots[akira_slot_count]) != 0) {
                fprintf(stderr, "native_view_replay: invalid --aki-slot value\n");
                return 2;
            }
            ++akira_slot_count;
        } else if (strcmp(argv[i], "--jac-slot") == 0 && i + 1 < argc) {
            character_specific = 1;
            if (jacky_slot_count == MAX_PREVIEW_SLOTS ||
                parse_u32(argv[++i], &jacky_slots[jacky_slot_count]) != 0) {
                fprintf(stderr, "native_view_replay: invalid --jac-slot value\n");
                return 2;
            }
            ++jacky_slot_count;
        } else if (strcmp(argv[i], "--grid-aki") == 0) {
            grid_mode = 1;
        } else if (strcmp(argv[i], "--grid-jac") == 0) {
            grid_mode = 1;
            grid_jacky = 1;
        } else if (strcmp(argv[i], "--jac-bone-candidate") == 0) {
            jac_bone_candidate = 1;
        } else if (strcmp(argv[i], "--pose-bin") == 0 && i + 1 < argc) {
            pose_path = argv[++i];
        } else if (strcmp(argv[i], "--st0b-platforms") == 0 && i + 1 < argc) {
            st0b_inputs = argv[++i];
        } else if (strcmp(argv[i], "--st0b-heights") == 0 && i + 1 < argc) {
            st0b_heights = argv[++i];
        } else if (strcmp(argv[i], "--output") == 0 && i + 1 < argc) {
            output_path = argv[++i];
        } else if (strcmp(argv[i], "--help") == 0) {
            printf("usage: vf3nativeviewtest [--slot N ... | --aki-slot N ... --jac-slot N ... | --grid-aki | --grid-jac | --jac-bone-candidate --pose-bin FILE | --st0b-platforms FILE] [--st0b-heights FILE] [--output PNG]\n");
            return 0;
        } else {
            fprintf(stderr, "native_view_replay: unknown or incomplete argument: %s\n",
                    argv[i]);
            fprintf(stderr, "Run vf3nativeviewtest --help for the supported options.\n");
            return 2;
        }
    }
    if (st0b_inputs && (character_specific || shared_slot_count || grid_mode ||
                        jac_bone_candidate || pose_path)) {
        fprintf(stderr, "native_view_replay: --st0b-platforms uses its own models and matrices\n");
        return 2;
    }
    if ((character_specific && shared_slot_count) ||
        (grid_mode && (character_specific || shared_slot_count))) {
        fprintf(stderr, "native_view_replay: use one slot-selection mode at a time\n");
        return 2;
    }
    if ((jac_bone_candidate != 0) != (pose_path != NULL)) {
        fprintf(stderr, "native_view_replay: --jac-bone-candidate and --pose-bin must be used together\n");
        return 2;
    }
    if (!character_specific) {
        if (shared_slot_count == 0) {
            shared_slots[0] = 3u;
            shared_slot_count = 1;
        }
        memcpy(akira_slots, shared_slots, shared_slot_count * sizeof *shared_slots);
        memcpy(jacky_slots, shared_slots, shared_slot_count * sizeof *shared_slots);
        akira_slot_count = jacky_slot_count = shared_slot_count;
    }
    if (jac_bone_candidate) {
        if (grid_mode || character_specific || shared_slot_count != 1u ||
            shared_slots[0] != 3u || read_pose_matrices(pose_path, pose_matrices) != 0) {
            fprintf(stderr, "native_view_replay: candidate mode needs default slot 3 and a valid 1472-byte finite pose dump\n");
            goto done;
        }
        pose_loaded = 1;
    }

    if (vf3_asset_pack_open(&pack, "build/vf3_assets.vfa") != 0) {
        fprintf(stderr, "native_view_replay: cannot open build/vf3_assets.vfa\n");
        goto done;
    }
    pack_open = 1;
    if (st0b_heights && !check_st0b_heights(&pack, st0b_heights))
        goto done;
    if (!st0b_inputs && (load(&pack, "ST01.CLI", &collision) != 0 ||
        !vf3_stage_heightmap_open(&terrain, 1, collision.data, collision.size) ||
        !check_st01_heightmap(&terrain))) {
        fprintf(stderr, "native_view_replay: ST01 height map differs from Flycast\n");
        goto done;
    }
    surface = SDL_CreateSurface(960, grid_mode ? 840 : 540,
                                SDL_PIXELFORMAT_ARGB8888);
    if (!surface || !(renderer = SDL_CreateSoftwareRenderer(surface))) {
        fprintf(stderr, "native_view_replay: software renderer failed: %s\n",
                SDL_GetError());
        goto done;
    }
    SDL_SetRenderTextureAddressMode(renderer, SDL_TEXTURE_ADDRESS_WRAP,
                                    SDL_TEXTURE_ADDRESS_WRAP);
    if (st0b_inputs) {
        SDL_SetRenderDrawColor(renderer, bg_r, bg_g, bg_b, bg_a);
        SDL_RenderClear(renderer);
        if (load_view(renderer, &pack, "ST0B_E", NULL, &stage) != 0 ||
            !draw_st0b_platforms(renderer, &stage, st0b_inputs)) {
            fprintf(stderr, "native_view_replay: ST0B platform replay failed: %s\n", SDL_GetError());
            goto done;
        }
        goto present;
    }
    if (load_view(renderer, &pack, "ST01", NULL, &stage) != 0 ||
        load_view(renderer, &pack, "MKAO_AKI", NULL, &akira) != 0 ||
        load_view(renderer, &pack, "MKAO_JAC", NULL, &jacky) != 0) {
        fprintf(stderr, "native_view_replay: could not load stage/fighter scenes: %s\n",
                SDL_GetError());
        goto done;
    }
    for (size_t i = 0; i < akira_slot_count; ++i) {
        if (!has_model_slot(&akira, akira_slots[i])) {
            fprintf(stderr, "native_view_replay: Akira slot %u is not present in MKAO_AKI.POL\n",
                    akira_slots[i]);
            goto done;
        }
    }
    for (size_t i = 0; i < jacky_slot_count; ++i) {
        if (!has_model_slot(&jacky, jacky_slots[i])) {
            fprintf(stderr, "native_view_replay: Jacky slot %u is not present in MKAO_JAC.POL\n",
                    jacky_slots[i]);
            goto done;
        }
    }
    left.x = 0.30f;
    left.facing = 1;
    left.depth = 0.58f;
    left.action = VF3_NATIVE_IDLE;
    right.x = 0.70f;
    right.facing = -1;
    right.depth = 0.42f;
    right.action = VF3_NATIVE_IDLE;
    SDL_SetRenderDrawColor(renderer, bg_r, bg_g, bg_b, bg_a);
    SDL_RenderClear(renderer);
    if (grid_mode) {
        uint32_t grid_slots[MAX_PREVIEW_SLOTS];
        vf3_fighter_view *view = grid_jacky ? &jacky : &akira;
        const vf3_native_fighter *fighter = grid_jacky ? &right : &left;
        const size_t count = collect_model_slots(view, grid_slots,
                                                 MAX_PREVIEW_SLOTS);
        if (!count) {
            fprintf(stderr, "native_view_replay: model slot grid exceeds capacity\n");
            goto done;
        }
        SDL_SetRenderDrawColor(renderer, bg_r, bg_g, bg_b, bg_a);
        SDL_RenderClear(renderer);
        for (size_t i = 0; i < count; ++i) {
            const int column = (int)(i % 6u);
            const int row = (int)(i / 6u);
            printf("grid cell %zu: slot %u\n", i, grid_slots[i]);
            draw_slots(renderer, view, fighter, &grid_slots[i], 1,
                       (float)(column * 160 + 80),
                       (float)(row * 140 + 124), 600.0f);
        }
        grid_slot_count = count;
    } else {
        const uint8_t kinds[] = {0, 7};
        float anchors[2][3];
        vf3_stage_fighter_position(&terrain, &left, anchors[0]);
        vf3_stage_fighter_position(&terrain, &right, anchors[1]);
        anchors[0][2] = -anchors[0][2];
        anchors[1][2] = -anchors[1][2];
        const vf3_stage_camera camera = vf3_stage_camera_track((vf3_stage_camera){0},
                                                              &terrain, anchors, kinds, true);
        const vf3_stage_projection near = vf3_stage_project(&camera,
            anchors[0][0], anchors[0][1], -anchors[0][2]);
        const vf3_stage_projection far = vf3_stage_project(&camera,
            anchors[1][0], anchors[1][1], -anchors[1][2]);
        anchors[0][0] += 1.0f;
        anchors[1][0] += 1.0f;
        const vf3_stage_camera follow = vf3_stage_camera_track(camera, &terrain, anchors, kinds, false);
        if (!(near.x < 480.0f && far.x > 480.0f && near.depth > 0 && far.depth > 0 &&
              follow.anchors[0].position[0] > camera.anchors[0].position[0] &&
              follow.filter.target[0] > camera.filter.target[0])) {
            fprintf(stderr, "native_view_replay: invalid camera or arena floor contact\n");
            goto done;
        }
        if (!check_attachment_projection(renderer)) {
            fprintf(stderr, "native_view_replay: fighter projection or material check failed\n");
            goto done;
        }
        if (!check_st01_reference_projection()) {
            fprintf(stderr, "native_view_replay: ST01 projection differs from Flycast\n");
            goto done;
        }
        if (!check_st0c_stage(&pack)) {
            fprintf(stderr, "native_view_replay: ST0C terrain, projection or sky differs from Flycast\n");
            goto done;
        }
        if (!check_st01_camera_filter()) {
            fprintf(stderr, "native_view_replay: ST01 camera filter differs from Flycast\n");
            goto done;
        }
        if (!check_live_anchors()) {
            fprintf(stderr, "live camera anchors differ from ST01 state 33\n");
            return 1;
        }
        if (!check_cinematic_follow()) {
            fprintf(stderr, "native_view_replay: mode-7 interpolation differs from Flycast\n");
            goto done;
        }
        if (!check_st01_camera_motion() || !check_st01_framing(&terrain) ||
            !check_camera_stage_floor() || !check_st01_sky())
            goto done;
        if (!check_fighter_assembly(renderer, &pack)) {
            fprintf(stderr, "native_view_replay: fighter assembly or clip playback failed\n");
            goto done;
        }
        vf3_stage_view_draw(renderer, &stage, camera);
        if (left.depth > right.depth) {
            draw_slots(renderer, &jacky, &right, jacky_slots, jacky_slot_count,
                       614.0f, 351.0f, 389.0f);
            draw_slots(renderer, &akira, &left, akira_slots, akira_slot_count,
                       346.0f, 370.0f, 406.0f);
        } else {
            draw_slots(renderer, &akira, &left, akira_slots, akira_slot_count,
                       346.0f, 370.0f, 406.0f);
            draw_slots(renderer, &jacky, &right, jacky_slots, jacky_slot_count,
                       614.0f, 351.0f, 389.0f);
        }
        if (pose_loaded) {
            for (uint32_t bone = 0; bone < VF3_NATIVE_BONE_COUNT; ++bone) {
                vf3_fighter_view_draw_model_bone(
                    renderer, &jacky, &right, 17u + bone, pose_matrices, bone,
                    614.0f, 351.0f, 389.0f);
            }
        }
    }
present:
    SDL_RenderPresent(renderer);
    if (!vf3_save_preview_png(surface, output_path)) {
        fprintf(stderr, "native_view_replay: could not save %s: %s\n",
                output_path, SDL_GetError());
        goto done;
    }
    bg_pixel = SDL_MapSurfaceRGBA(surface, bg_r, bg_g, bg_b, bg_a);
    if (!SDL_LockSurface(surface)) {
        fprintf(stderr, "native_view_replay: surface lock failed: %s\n",
                SDL_GetError());
        goto done;
    }
    for (int y = 0; y < surface->h; ++y) {
        const uint32_t *row = (const uint32_t *)((const uint8_t *)surface->pixels +
                                                 y * surface->pitch);
        for (int x = 0; x < surface->w; ++x)
            changed += row[x] != bg_pixel;
    }
    SDL_UnlockSurface(surface);
    if (!grid_mode && changed < 5000u) {
        fprintf(stderr, "native_view_replay: too few non-background pixels rendered (%zu)\n",
                changed);
        goto done;
    }
    if (st0b_inputs)
        printf("native_view_replay: rendered eight ST0B platforms (%zu pixels; %s)\n",
               changed, output_path);
    else if (grid_mode)
        printf("native_view_replay: rendered %zu %s model slots in a grid (%zu textured pixels; %s)\n",
               grid_slot_count, grid_jacky ? "Jacky" : "Akira", changed,
               output_path);
    else
        printf("native_view_replay: rendered ST01 and %zu Akira / %zu Jacky slot(s)%s (%zu textured pixels; %s)\n",
               akira_slot_count, jacky_slot_count,
               pose_loaded ? " plus Jacky candidate bone mapping 17..39 -> 0..22" : "",
               changed, output_path);
    result = 0;
done:
    release(&collision);
    vf3_fighter_view_free(&stage);
    vf3_fighter_view_free(&jacky);
    vf3_fighter_view_free(&akira);
    if (renderer) SDL_DestroyRenderer(renderer);
    if (surface) SDL_DestroySurface(surface);
    if (pack_open) vf3_asset_pack_close(&pack);
    return result;
}
