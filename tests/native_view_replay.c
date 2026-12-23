/* Native-view replay: the option parsing and the scene render that drives
 * the checks in native_view_title.c, native_view_stage.c,
 * native_view_fighter.c and native_view_motion.c. */
#include "native_view_support.h"

int main(int argc, char **argv)
{
    if (argc >= 2 && strcmp(argv[1], "--wall-alpha") == 0)
        return check_wall_alpha();
    if (argc == 2 && strcmp(argv[1], "--st09-sky") == 0)
        return check_st09_sky() ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--st09-birds") == 0)
        return check_st09_birds(argv[2]) ? 0 : 1;
    if (argc == 4 && strcmp(argv[1], "--st05-leaves") == 0)
        return check_st05_leaves(argv[2], argv[3]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--st0f-swimmers") == 0)
        return check_st0f_swimmers(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--st06-water") == 0)
        return check_st06_water(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--st06-spray") == 0)
        return check_st06_spray(argv[2]) ? 0 : 1;
    if (argc == 4 && strcmp(argv[1], "--st0d-sand") == 0)
        return check_st0d_sand(argv[2], argv[3]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--st0d-sand-init") == 0)
        return check_st0d_sand_init(argv[2]) ? 0 : 1;
    if (argc == 4 && strcmp(argv[1], "--st0d-dust") == 0)
        return check_st0d_dust(argv[2], argv[3]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--st02-trains") == 0)
        return check_st02_trains(argv[2]) ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--st04-fire") == 0)
        return check_st04_fire(argv[2]) ? 0 : 1;
    if (argc == 2 && strcmp(argv[1], "--st0b-motion") == 0)
        return check_st0b_motion() ? 0 : 1;
    if (argc == 3 && strcmp(argv[1], "--st0b-water") == 0)
        return check_st0b_water(argv[2]) ? 0 : 1;
    if (argc >= 2 && strcmp(argv[1], "--title-camera") == 0)
        return check_title_camera(argc > 2 ? argv[2] : "build/vf3_assets.vfa");
    if (argc >= 2 && strcmp(argv[1], "--title-overlay") == 0)
        return check_title_overlay(argc > 2 ? argv[2] : "build/vf3_assets.vfa");
    if (argc >= 2 && strcmp(argv[1], "--title-placements") == 0)
        return check_title_placements(argc > 2 ? argv[2] : "build/vf3_assets.vfa");
    if (argc >= 3 && strcmp(argv[1], "--fighter-links") == 0)
        return check_fighter_links(argv[2], argc > 3 ? argv[3] : "build/vf3_assets.vfa", false);
    if (argc >= 3 && strcmp(argv[1], "--fighter-meshes") == 0)
        return check_fighter_links(argv[2], argc > 3 ? argv[3] : "build/vf3_assets.vfa", true);
    if (argc >= 4 && strcmp(argv[1], "--title-parts") == 0) {
        uint32_t body_start;
        if (parse_u32(argv[3], &body_start) != 0)
            return 1;
        return check_title_parts(argv[2], body_start, argc > 4 ? argv[4] : "build/vf3_assets.vfa");
    }
    if (argc >= 2 && strcmp(argv[1], "--normal-uv") == 0)
        return check_normal_uv();
    if (argc >= 2 && strcmp(argv[1], "--hand-matrices") == 0)
        return check_hand_matrices();
    if (argc >= 2 && strcmp(argv[1], "--hand-turns") == 0)
        return check_hand_turns();
    if (argc >= 2 && strcmp(argv[1], "--hand-event") == 0)
        return check_hand_event();
    if (argc >= 2 && strcmp(argv[1], "--fight-contacts") == 0)
        return check_fight_contacts(argc > 2 ? argv[2] : "build/vf3_assets.vfa");
    if (argc >= 3 && strcmp(argv[1], "--fight-gaze") == 0)
        return check_fight_gaze(argv[2]);
    if (argc >= 2 && strcmp(argv[1], "--fight-faces") == 0)
        return check_fight_faces(argc > 2 ? argv[2] : "build/vf3_assets.vfa");
    if (argc >= 3 && strcmp(argv[1], "--motion-clock") == 0) {
        uint32_t id;
        if (parse_u32(argv[2], &id) != 0)
            return 1;
        return check_motion_clock(argc > 3 ? argv[3] : "build/vf3_assets.vfa", id);
    }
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
    const char *st0b_actor_heights = NULL;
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
        } else if (strcmp(argv[i], "--st0b-actor-heights") == 0 && i + 1 < argc) {
            st0b_actor_heights = argv[++i];
        } else if (strcmp(argv[i], "--output") == 0 && i + 1 < argc) {
            output_path = argv[++i];
        } else if (strcmp(argv[i], "--help") == 0) {
            printf("usage: vf3nativeviewtest [--slot N ... | --aki-slot N ... --jac-slot N ... | --grid-aki | --grid-jac | --jac-bone-candidate --pose-bin FILE | --st0b-platforms FILE] [--st0b-heights FILE] [--output PNG]\n");
            printf("       vf3nativeviewtest --st0b-actor-heights FILE > audit.csv\n");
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
    if (st0b_actor_heights) {
        result = check_st0b_heights(&pack, st0b_actor_heights, true) ? 0 : 1;
        goto done;
    }
    if (st0b_heights && !check_st0b_heights(&pack, st0b_heights, false))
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
        if (!check_stage_depth(renderer)) {
            fprintf(stderr, "native_view_replay: stage occlusion depends on draw order\n");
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
            !check_camera_stage_floor() || !check_st01_sky() || !check_st07_glass() ||
            !check_st0d_stage() ||
            !check_st0b_motion())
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
