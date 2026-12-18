/* Native-view stage and camera checks: the height map, the camera filter,
 * framing/orbit/motion, the depth and wall blends, the ST0C/ST01 skies and
 * the ST0B platform replay. */
#include "native_view_support.h"

int check_st01_camera_filter(void)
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

int check_st01_heightmap(const vf3_stage_heightmap *terrain)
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

int check_live_anchors(void)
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

int check_cinematic_follow(void)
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

int check_camera_stage_floor(void)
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

int check_st01_framing(const vf3_stage_heightmap *terrain)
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

int check_st01_camera_motion(void)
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

int check_st01_reference_projection(void)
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

int check_stage_depth(SDL_Renderer *renderer)
{
    enum { WIDTH = 960, HEIGHT = 540 };
    const size_t center = (size_t)(HEIGHT / 2) * WIDTH + WIDTH / 2;
    PolMeshVertex points[] = {
        {.x = -1, .y = -1, .z = -2, .ny = 1}, {.x = 1, .y = -1, .z = -2, .ny = 1},
        {.y = 1, .z = -2, .ny = 1}, {.x = -2, .y = -2, .z = -4, .ny = 1},
        {.x = 2, .y = -2, .z = -4, .ny = 1}, {.y = 2, .z = -4, .ny = 1}
    };
    SDL_Vertex vertices[SDL_arraysize(points)];
    float depths[SDL_arraysize(points)];
    int indices[] = {0, 1, 2, 3, 4, 5};
    PolMesh meshes[] = {
        {.index_count = 3, .texture_index = 0, .slot_index = 1},
        {.first_index = 3, .index_count = 3, .texture_index = 1, .slot_index = 0}
    };
    uint32_t brick = 0xffbf7938u, hillside = 0xff486933u;
    vf3_fighter_texture textures[] = {{&brick, 1, 1}, {&hillside, 1, 1}};
    vf3_fighter_raster raster = {0};
    if (vf3_fighter_raster_init(renderer, WIDTH, HEIGHT, &raster) != 0)
        return 0;

    vf3_fighter_view stage = {
        .scene = {.vertices = points, .vertex_count = SDL_arraysize(points),
                  .meshes = meshes, .mesh_count = SDL_arraysize(meshes)},
        .vertices = vertices, .vertex_depth = depths, .indices = indices,
        .raster = &raster, .cpu_textures = textures
    };
    const vf3_stage_camera camera = {
        .view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1},
        .tracking = true, .lens_scale = 1
    };
    int passed = 1;
    for (unsigned order = 0; order < 2; ++order) {
        meshes[0].slot_index = order;
        meshes[1].slot_index = 1u - order;
        vf3_fighter_raster_clear(&raster);
        vf3_stage_view_draw(renderer, &stage, camera);
        passed = passed && raster.pixels[center] == brick &&
                 fabsf(raster.depth[center] - 2.0f) < 1e-6f;
    }
    vf3_fighter_raster_free(&raster);
    return passed;
}

static int check_wall_blending(SDL_Renderer *renderer)
{
    enum { WIDTH = 960, HEIGHT = 540 };
    const size_t center = (size_t)(HEIGHT / 2) * WIDTH + WIDTH / 2;
    PolMeshVertex points[] = {
        {.x = -1, .y = -1, .z = -2, .ny = 1}, {.x = 1, .y = -1, .z = -2, .ny = 1},
        {.y = 1, .z = -2, .ny = 1}, {.x = -2, .y = -2, .z = -4, .ny = 1},
        {.x = 2, .y = -2, .z = -4, .ny = 1}, {.y = 2, .z = -4, .ny = 1}
    };
    SDL_Vertex vertices[6];
    float depths[6];
    uint32_t scene_indices[] = {0, 1, 2, 3, 4, 5};
    int indices[] = {0, 1, 2, 3, 4, 5};
    PolMesh meshes[] = {{.index_count = 3, .texture_index = 0},
                        {.first_index = 3, .index_count = 3, .texture_index = 1}};
    PolModel models[34] = {0};
    for (unsigned i = 0; i < 34; ++i) models[i].slot_index = i;
    models[0].mesh_count = 1;
    uint32_t white = 0xffffffffu, black = 0xff000000u;
    vf3_fighter_texture textures[] = {{&white, 1, 1}, {&black, 1, 1}};
    vf3_fighter_raster raster = {0};
    if (vf3_fighter_raster_init(renderer, WIDTH, HEIGHT, &raster) != 0)
        return 0;
    vf3_fighter_view view = {
        .scene = {.vertices = points, .vertex_count = 6, .indices = scene_indices,
                  .meshes = meshes, .mesh_count = 2, .models = models, .model_count = 34},
        .vertices = vertices, .vertex_depth = depths, .indices = indices,
        .raster = &raster, .cpu_textures = textures
    };
    vf3_stage_camera camera = {
        .view = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1},
        .tracking = true, .lens_scale = 1
    };
    const float alpha[] = {0.5f, 1.0f};
    vf3_fighter_raster_clear(&raster);
    int passed = vf3_stage_view_draw_flags(renderer, &view, &camera, 277, alpha);
    /* Submit the opaque background after the wall: the translucent list must
     * wait for it, depth-test against it, and blend without writing depth. */
    view.scene.meshes = &meshes[1];
    view.scene.mesh_count = 1;
    vf3_stage_view_draw(renderer, &view, camera);
    passed = passed && vf3_fighter_raster_present(renderer, &raster) &&
             raster.pixels[center] == 0xff7f7f7fu && fabsf(raster.depth[center] - 4.0f) < 1e-6f;
    vf3_fighter_raster_free(&raster);
    return passed;
}

int check_st0c_stage(vf3_asset_pack *pack)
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

int check_st01_sky(void)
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

bool draw_st0b_platforms(SDL_Renderer *renderer, vf3_fighter_view *view,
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

static bool check_platform_response_preview(vf3_stage_heightmap terrain)
{
    vf3_st0b_platform base[VF3_ST0B_PLATFORM_COUNT] = {{0}};
    vf3_st0b_platform active[VF3_ST0B_PLATFORM_COUNT];
    float offsets[VF3_ST0B_PLATFORM_COUNT] = {0};
    const float separate[2][2] = {{-7.0f, 0.0f}, {-5.0f, 0.0f}};
    const float together[2][2] = {{-7.0f, 0.0f}, {-7.0f, 0.0f}};
    for (unsigned slot = 0; slot < VF3_ST0B_PLATFORM_COUNT; ++slot) {
        base[slot].matrix[0] = base[slot].matrix[5] = base[slot].matrix[10] = base[slot].matrix[15] = 1.0f;
        base[slot].origin[0] = -7.0f + 2.0f * slot;
        base[slot].size_xz[0] = base[slot].size_xz[1] = 1.5f;
    }
    terrain.platforms = base;
    const float rest = vf3_stage_height(&terrain, -7.0f, 0.0f);
    vf3_platform_response_preview(active, base, offsets, separate, 2);
    terrain.platforms = active;
    const float loaded = vf3_stage_height(&terrain, -7.0f, 0.0f);
    if (fabsf(loaded - rest + 0.012f) > 0.000001f ||
        fabsf(active[1].matrix[13] + 0.012f) > 0.000001f || active[2].matrix[13] != 0.0f)
        return false;
    vf3_platform_response_preview(active, base, offsets, together, 2);
    if (fabsf(active[0].matrix[13] + 0.0342f) > 0.000001f ||
        fabsf(active[1].matrix[13] + 0.0102f) > 0.000001f)
        return false;
    vf3_platform_response_preview(active, base, offsets, NULL, 0);
    return fabsf(active[0].matrix[13] + 0.02907f) <= 0.000001f && base[0].matrix[13] == 0.0f;
}

bool check_st0b_heights(vf3_asset_pack *pack, const char *input_path, bool actor_audit)
{
    enum { REGION_WORDS = 21, CASE_WORDS = 3 + VF3_ST0B_PLATFORM_COUNT * REGION_WORDS };
    size_t size = 0;
    uint32_t *words = SDL_LoadFile(input_path, &size);
    blob collision = {0};
    vf3_stage_heightmap terrain;
    bool ok = false;
    const size_t prefix_words = actor_audit ? 2 : 0;
    const size_t record_words = prefix_words + CASE_WORDS;
    const size_t record_bytes = record_words * sizeof *words;
    if (!words || !size || size % record_bytes ||
        load(pack, "ST0B.CLI", &collision) != 0 ||
        !vf3_stage_heightmap_open(&terrain, 11, collision.data, collision.size))
        goto done;

    if (!check_platform_response_preview(terrain)) {
        fprintf(stderr, "native_view_replay: platform response preview failed\n");
        goto done;
    }
    if (actor_audit)
        puts("game_frame,actor,x,z,flycast_actor_y,sdl_ground_y");
    else
        printf("native_view_replay: platform response preview loads and releases the floor\n");

    size_t failed = 0;
    vf3_st0b_platform platforms[VF3_ST0B_PLATFORM_COUNT];
    terrain.platforms = platforms;
    for (size_t c = 0; c < size / record_bytes; ++c) {
        const uint32_t *record = words + c * record_words;
        float values[CASE_WORDS];
        for (size_t i = 0; i < CASE_WORDS; ++i) {
            const uint32_t bits = SDL_Swap32LE(record[prefix_words + i]);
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
        if (actor_audit) {
            const uint32_t frame = SDL_Swap32LE(record[0]), actor = SDL_Swap32LE(record[1]);
            if (actor > 1 || printf("%u,%u,%.9g,%.9g,%.9g,%.9g\n",
                    (unsigned)frame, (unsigned)actor, values[0], values[1], values[2], got) < 0)
                goto done;
        } else if (memcmp(&got, &values[2], sizeof got) != 0) {
            fprintf(stderr, "ST0B case %zu (%g, %g): got %.9g, Flycast %.9g\n",
                    c + 1, values[0], values[1], got, values[2]);
            ++failed;
        }
    }
    if (!actor_audit)
        printf("native_view_replay: ST0B height %zu/%zu match Flycast\n",
               size / record_bytes - failed, size / record_bytes);
    ok = !failed;
done:
    release(&collision);
    SDL_free(words);
    return ok;
}

int check_wall_alpha(void)
{
    /* TA 150 capture: the camera is outside wall 1, which was drawn at
     * 0.8, then updated to 0.64 and 0.512 over the following two draws. */
    float alpha[2] = {1.0f, 0x1.999998p-1f};
    uint32_t bits;
    vf3_st0c_wall_alpha_step(alpha, -23.184f);
    memcpy(&bits, &alpha[1], sizeof bits);
    if (alpha[0] != 1.0f || bits != 0x3f23d708u)
        return 1;
    vf3_st0c_wall_alpha_step(alpha, -23.184f);
    memcpy(&bits, &alpha[1], sizeof bits);
    if (alpha[0] != 1.0f || bits != 0x3f03126cu)
        return 1;
    for (unsigned i = 0; i < 5; ++i)
        vf3_st0c_wall_alpha_step(alpha, -23.184f);
    memcpy(&bits, &alpha[1], sizeof bits);
    if (bits != 0x3e2bcc6eu) /* captured at TA 173 */
        return 1;
    const float old = alpha[1];
    vf3_st0c_wall_alpha_step(alpha, 0.0f);
    if (fabsf(alpha[1] - old * 0x1.333332p+0f) > 0.000001f)
        return 1;
    vf3_st0c_wall_alpha_step(alpha, 7.0f);
    if (!(alpha[0] < 1.0f && alpha[1] > old))
        return 1;
    SDL_Surface *surface = SDL_CreateSurface(960, 540, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer *renderer = surface ? SDL_CreateSoftwareRenderer(surface) : NULL;
    const int blended = renderer && check_wall_blending(renderer);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
    if (!blended)
        return 1;
    puts("ST0C walls: captured fade, recovery and translucent depth agree");
    return 0;
}

int check_normal_uv(void)
{
    float model_view[16] = {0}, scale;
    unsigned count;
    if (scanf("%f %u", &scale, &count) != 2 || !(scale > 0.0f) || !count)
        return 1;
    for (unsigned i = 0; i < 16; ++i) {
        if (scanf("%f", &model_view[i]) != 1)
            return 1;
    }
    for (unsigned i = 0; i < count; ++i) {
        PolMeshVertex vertex = {0};
        unsigned expected;
        if (scanf("%f %f %f %x", &vertex.nx, &vertex.ny, &vertex.nz, &expected) != 4)
            return 1;
        float uv[2];
        uint32_t words[2];
        pol_normal_texcoord(&vertex, model_view, scale, uv);
        memcpy(words, uv, sizeof words);
        const uint32_t packed = (words[0] & 0xffff0000u) | (words[1] >> 16);
        if (packed != expected) {
            fprintf(stderr, "normal UV %u: got %08x, expected %08x\n", i, packed, expected);
            return 1;
        }
    }
    printf("normal UV: %u bitwise matches\n", count);
    return 0;
}
