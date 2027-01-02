/* Native-view fighter checks: attachment projection, assembly and clip
 * playback, the linked-mesh rows and the capsule contacts. */
#include "native_view_support.h"

int check_attachment_projection(SDL_Renderer *renderer)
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
        const unsigned mesh_slot = mesh->linked && mesh->chain < VF3_FACE_SLOT_COUNT &&
            view->face_slot_by_chain[mesh->chain] ? view->face_slot_by_chain[mesh->chain] : mesh->slot_index;
        if (mesh_slot != slot)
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

int check_fighter_assembly(SDL_Renderer *renderer, vf3_asset_pack *pack)
{
    vf3_fighter_view head = {0}, body = {0};
    vf3_fighter_raster raster = {0};
    blob motion_asset = {0}, motion_events = {0};
    MtFile motions;
    vf3_native_pose_workspace *workspace;
    int passed = 0;
    if (vf3_fighter_raster_init(renderer, 960, 540, &raster) != 0)
        return 0;
    workspace = vf3_native_pose_workspace_create();
    if (!workspace || load(pack, "MTAKIWOL.BIN", &motion_asset) != 0 ||
        load(pack, "MOTHEAD.BIN", &motion_events) != 0 ||
        motion_asset.size > UINT32_MAX ||
        mt_parse(motion_asset.data, (uint32_t)motion_asset.size, &motions) != 0)
        goto done;

    raster.actor_scale = 4.2f;
    raster.actor_depth = 22.0f;
    for (int wolf = 0; wolf <= 1; ++wolf) {
        blob pol = {0}, tex = {0};
        const bool head_ready = load(pack, wolf ? "MKAO_WO2.POL" : "MKAO_AKI.POL", &pol) == 0 &&
            load(pack, wolf ? "MKAO_WO2.TEX" : "MKAO_AKI.TEX", &tex) == 0 &&
            pol.size <= UINT32_MAX && vf3_fighter_view_init_faces(renderer, pol.data,
                (uint32_t)pol.size, tex.data, tex.size, &raster, 0x0fu << 4, &head) == 0;
        release(&tex);
        release(&pol);
        if (!head_ready ||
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
        if (vf3_native_motion_bank_load_events(&bank, motion_events.data, motion_events.size) != 0)
            goto done;
        fighter.strikes = bank.strikes;
        const vf3_native_action actions[VF3_NATIVE_POSE_COUNT] = {
            [VF3_NATIVE_POSE_PUNCH] = VF3_NATIVE_ACTION_PUNCH,
            [VF3_NATIVE_POSE_KICK] = VF3_NATIVE_ACTION_KICK,
            [VF3_NATIVE_POSE_THROW] = VF3_NATIVE_ACTION_THROW,
            [VF3_NATIVE_POSE_HIT] = VF3_NATIVE_HIT,
            [VF3_NATIVE_POSE_KNOCKOUT] = VF3_NATIVE_KNOCKOUT,
        };
        for (unsigned pose = 0; pose < VF3_NATIVE_POSE_COUNT; ++pose) {
            const bool reaction = pose == VF3_NATIVE_POSE_COUNTER_STAGGER ||
                                  pose == VF3_NATIVE_POSE_COUNTER_FALL ||
                                  pose == VF3_NATIVE_POSE_COUNTER_LOW_FALL;
            if (reaction)
                animation = (vf3_native_motion_player){0};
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
                if (reaction) {
                    const vf3_native_motion_stream *stream = &bank.streams[pose];
                    const unsigned frame = tick < stream->cycle ? tick + 1 : stream->cycle;
                    float authored[VF3_NATIVE_MOTION_CHANNELS];
                    if (animation.face_frame != frame ||
                        vf3_native_motion_eval(stream, (int32_t)(frame << 8), authored) != 0)
                        goto done;
                    for (unsigned channel = 0; channel < VF3_NATIVE_MOTION_CHANNELS; ++channel) {
                        float delta = animation.current[channel] - authored[channel];
                        const unsigned axis = channel % 3;
                        /* Preview root travel shifts the seven points only in X and Z. */
                        if (channel < 21 && axis != 1)
                            delta -= animation.current[axis] - authored[axis];
                        if (fabsf(delta) > 0.00001f) {
                            fprintf(stderr, "reaction pose %u frame %u channel %u delta %g\n",
                                    pose, frame, channel, delta);
                            goto done;
                        }
                    }
                }
                for (unsigned axis = 0; !reaction && axis < 21; ++axis) {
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
                const bool knockout = pose == VF3_NATIVE_POSE_KNOCKOUT;
                const bool blink = pose == VF3_NATIVE_POSE_IDLE && tick >= 8u && tick < 12u;
                if (blink || ((knockout || pose == VF3_NATIVE_POSE_GUARD ||
                                pose == VF3_NATIVE_POSE_PUNCH) && tick == 8u)) {
                    vf3_fighter_raster_clear(&raster);
                    for (uint32_t i = 0; i < head.scene.vertex_count; ++i)
                        head.vertex_depth[i] = NAN;
                    for (uint32_t i = 0; i < body.scene.vertex_count; ++i)
                        body.vertex_depth[i] = NAN;
                    const unsigned face = blink ? tick - 4u : knockout ? 14u : 1u;
                    head.face_slot = (uint8_t)face;
                    const int result = wolf
                        ? vf3_native_wolf_draw(renderer, &head, &body, &fighter, matrices,
                                                NULL, 480.0f, 310.0f, 180.0f)
                        : vf3_native_akira_draw(renderer, &head, &body, &fighter, matrices,
                                                NULL, 480.0f, 310.0f, 180.0f);
                    const uint16_t eye_turns[2][2] = {{2048, 1024}, {1024, 2048}};
                    const int eyes = vf3_fighter_view_draw_eyes(renderer, &head, &fighter, matrices,
                        NULL, wolf ? 20u : 0u, eye_turns, 480.0f, 310.0f, 180.0f);
                    if (result != 0 || eyes != 0 || (!wolf && !akira_shoulders_meet_torso(&body)) ||
                        !slot_was_projected(&head, face) || !slot_was_projected(&head, 16u)) {
                        fprintf(stderr, "face or shoulder projection failed for kind %u pose %u\n",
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
        if (!slot_was_projected(&body, wolf ? 33u : 34u))
            goto done;
        vf3_fighter_view_free(&body);
        vf3_fighter_view_free(&head);
    }
    passed = 1;
done:
    vf3_native_pose_workspace_destroy(workspace);
    release(&motion_asset);
    release(&motion_events);
    vf3_fighter_view_free(&body);
    vf3_fighter_view_free(&head);
    vf3_fighter_raster_free(&raster);
    return passed;
}

int check_fighter_links(const char *asset, const char *archive, bool parse_meshes)
{
    vf3_asset_pack pack;
    if (vf3_asset_pack_open(&pack, archive) != 0)
        return 1;
    blob model = {0};
    const int loaded = load(&pack, asset, &model);
    blob texture = {0};
    if (parse_meshes && loaded == 0) {
        char tex_name[64];
        const char *extension = strrchr(asset, '.');
        if (extension && (size_t)(extension - asset) + sizeof ".TEX" <= sizeof tex_name) {
            const size_t stem = (size_t)(extension - asset);
            memcpy(tex_name, asset, stem);
            memcpy(tex_name + stem, ".TEX", sizeof ".TEX");
            load(&pack, tex_name, &texture);
        }
    }
    vf3_asset_pack_close(&pack);
    PolLinkNode links[POL_FIGHTER_LINK_COUNT];
    if (loaded != 0 || model.size > UINT32_MAX ||
        pol_fighter_links(model.data, (uint32_t)model.size, 0, links) != 0) {
        fprintf(stderr, "%s: invalid indexed fighter links\n", asset);
        release(&texture);
        release(&model);
        return 1;
    }
    for (unsigned i = 0; i < POL_FIGHTER_LINK_COUNT; ++i)
        printf("row=%u offset=0x%x queue=0x%x\n", links[i].attachment,
               links[i].node_offset, links[i].queue_flags);
    if (!parse_meshes) {
        release(&model);
        return 0;
    }

    SDL_Surface *surface = SDL_CreateSurface(64, 64, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer *renderer = surface ? SDL_CreateSoftwareRenderer(surface) : NULL;
    vf3_fighter_view view = {0};
    const int rc = vf3_fighter_view_init_linked(renderer, model.data, (uint32_t)model.size,
                                              texture.data, texture.size, NULL,
                                              links, POL_FIGHTER_LINK_COUNT, &view);
    release(&texture);
    release(&model);
    if (rc != 0) {
        fprintf(stderr, "%s: fighter mesh and texture load failed (%d)\n", asset, rc);
        SDL_DestroyRenderer(renderer);
        SDL_DestroySurface(surface);
        return 1;
    }
    uint32_t meshes = 0, triangles = 0, normal_uv_triangles = 0;
    uint32_t loaded_textures = 0;
    for (uint32_t i = 0; i < view.texture_count; ++i)
        loaded_textures += view.textures[i] != NULL;
    for (uint32_t i = 0; i < view.scene.mesh_count; ++i) {
        const PolMesh *mesh = &view.scene.meshes[i];
        if (mesh->linked) {
            ++meshes;
            triangles += mesh->index_count / 3u;
            if (mesh->normal_texcoord)
                normal_uv_triangles += mesh->index_count / 3u;
        }
    }
    printf("%s: %u linked meshes, %u triangles, %u with projected normal UVs, %u/%u textures used\n",
           asset, meshes, triangles, normal_uv_triangles, loaded_textures, view.texture_count);
    vf3_fighter_view_free(&view);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
    return triangles == 0;
}

int check_fight_contacts(const char *archive)
{
    vf3_asset_pack pack;
    if (vf3_asset_pack_open(&pack, archive) != 0)
        return 1;
    blob data = {0}, events = {0};
    const int loaded = load(&pack, "MTAKIWOL.BIN", &data);
    const int loaded_events = load(&pack, "MOTHEAD.BIN", &events);
    vf3_asset_pack_close(&pack);
    vf3_native_pose_workspace *workspace = vf3_native_pose_workspace_create();
    vf3_native_motion_bank banks[2];
    MtFile motions;
    int status = 1;
    if (loaded != 0 || loaded_events != 0 || !workspace ||
        mt_parse(data.data, (uint32_t)data.size, &motions) != 0 ||
        vf3_native_motion_bank_load(&banks[0], &motions, 0) != 0 ||
        vf3_native_motion_bank_load(&banks[1], &motions, 7) != 0 ||
        vf3_native_motion_bank_load_events(&banks[0], events.data, events.size) != 0 ||
        vf3_native_motion_bank_load_events(&banks[1], events.data, events.size) != 0)
        goto done;

    static const vf3_native_strike expected[2][VF3_NATIVE_BASIC_STRIKES] = {
        {{8, 10, 32, 12, true, 0x80000000u}, {13, 15, 49, 25, true, 0x44000001u}},
        {{11, 13, 34, 14, true, 0x80000000u}, {15, 17, 51, 30, true, 0x44000001u}}
    };
    for (unsigned i = 0; i < 2; ++i) {
        for (unsigned j = 0; j < VF3_NATIVE_BASIC_STRIKES; ++j) {
            const vf3_native_strike *strike = &banks[i].strikes[j], *want = &expected[i][j];
            if (strike->first != want->first || strike->end != want->end ||
                strike->duration != want->duration || strike->damage != want->damage ||
                strike->counter_vulnerable != want->counter_vulnerable || strike->hit_flags != want->hit_flags) {
                fprintf(stderr, "fight contacts: wrong MT/MOTHEAD strike record %u:%u\n", i, j);
                goto done;
            }
        }
    }

    const vf3_native_motion_player player = {0};
    vf3_native_fighter attacker = {.facing = 1, .action = VF3_NATIVE_ACTION_PUNCH,
                                   .pose = VF3_NATIVE_POSE_PUNCH, .pose_frame = 8,
                                   .strikes = banks[0].strikes};
    vf3_native_fighter defender = {.facing = -1, .fighter_kind = 7};
    const float center[3] = {0}, close[3] = {0.45f, 0, 0}, sidestep[3] = {0.45f, 0, 1.5f};
    vf3_native_capsule strike[VF3_NATIVE_CAPSULE_LIMIT], body[VF3_NATIVE_CAPSULE_LIMIT];
    vf3_native_collision_result result;
    if (vf3_native_fight_motion_capsules(workspace, &attacker, &banks[0], &player,
                                        center, attacker.action, strike, NULL) != 0 ||
        vf3_native_fight_motion_capsules(workspace, &defender, &banks[1], &player,
                                        close, VF3_NATIVE_IDLE, body, NULL) != 0 ||
        vf3_native_capsule_collide(strike, VF3_NATIVE_CAPSULE_LIMIT,
                                   body, VF3_NATIVE_CAPSULE_LIMIT, &result) != 0)
        goto done;
    const float close_gap = result.minimum_surface_gap;
    const float standing_foot = body[19].first[1];
    if (vf3_native_fight_motion_capsules(workspace, &defender, &banks[1], &player,
                                        sidestep, VF3_NATIVE_IDLE, body, NULL) != 0 ||
        vf3_native_capsule_collide(strike, VF3_NATIVE_CAPSULE_LIMIT,
                                   body, VF3_NATIVE_CAPSULE_LIMIT, &result) != 0)
        goto done;
    const float side_gap = result.minimum_surface_gap;
    defender.action = VF3_NATIVE_LAUNCHED;
    defender.pose = VF3_NATIVE_POSE_LAUNCHED;
    defender.pose_frame = 27;
    if (vf3_native_fight_motion_capsules(workspace, &defender, &banks[1], &player,
                                        close, VF3_NATIVE_IDLE, body, NULL) != 0)
        goto done;
    const float foot_rise = body[19].first[1] - standing_foot;
    if (vf3_native_capsule_collide(strike, VF3_NATIVE_CAPSULE_LIMIT, body,
                                   VF3_NATIVE_CAPSULE_LIMIT, &result) != 0)
        goto done;
    const float air_gap = result.minimum_surface_gap;
    attacker.action = VF3_NATIVE_ACTION_KICK;
    attacker.pose = VF3_NATIVE_POSE_KICK;
    attacker.pose_frame = banks[0].strikes[1].first;
    defender.action = VF3_NATIVE_IDLE;
    defender.pose = VF3_NATIVE_POSE_IDLE;
    defender.pose_frame = 0;
    if (vf3_native_fight_motion_capsules(workspace, &attacker, &banks[0], &player,
                                        center, attacker.action, strike, NULL) != 0 ||
        vf3_native_fight_motion_capsules(workspace, &defender, &banks[1], &player,
                                        close, VF3_NATIVE_IDLE, body, NULL) != 0 ||
        vf3_native_capsule_collide(strike, VF3_NATIVE_CAPSULE_LIMIT, body,
                                   VF3_NATIVE_CAPSULE_LIMIT, &result) != 0)
        goto done;
    const float kick_gap = result.minimum_surface_gap;
    const vf3_native_strike preview = {.first = 2, .end = 4, .duration = 8, .damage = 17};
    attacker.pose_frame = banks[0].strike_keys[VF3_NATIVE_POSE_KICK] - 1u;
    if (vf3_native_fight_motion_capsules(workspace, &attacker, &banks[0], &player,
                                        center, attacker.action, strike, NULL) != 0)
        goto done;
    attacker.active_preview_strike = &preview;
    attacker.pose_frame = preview.first;
    if (vf3_native_fight_motion_capsules(workspace, &attacker, &banks[0], &player,
                                        center, attacker.action, body, NULL) != 0)
        goto done;
    for (unsigned i = 0; i < VF3_NATIVE_CAPSULE_LIMIT; ++i) {
        if (memcmp(strike[i].first, body[i].first, sizeof strike[i].first) != 0 ||
            memcmp(strike[i].second, body[i].second, sizeof strike[i].second) != 0 ||
            strike[i].radius != body[i].radius || strike[i].enabled != body[i].enabled) {
            fprintf(stderr, "preview strike geometry did not sample the clip's impact pose\n");
            goto done;
        }
    }
    vf3_native_move_motion custom_motion;
    const uint16_t custom_id = (uint16_t)banks[0].views[VF3_NATIVE_POSE_PUNCH].motion_id;
    if (vf3_native_move_motion_load(&custom_motion, &motions, custom_id, 0) == 0 ||
        vf3_native_move_motion_load(&custom_motion, &motions, custom_id, UINT16_MAX) == 0 ||
        vf3_native_move_motion_load(&custom_motion, &motions, custom_id, 9) != 0)
        goto done;
    const vf3_native_preview_command command = {
        .trigger = VF3_NATIVE_ACTION_KICK, .action = VF3_NATIVE_ACTION_KICK,
        .strike = &preview, .motion = &custom_motion
    };
    vf3_native_fight fight;
    vf3_native_fight_init(&fight);
    fight.player.preview_commands = &command;
    fight.player.preview_command_count = 1;
    fight.hitstop_remaining = 1;
    vf3_native_fight_step_pair(&fight, VF3_NATIVE_KICK, 0, NULL, NULL);
    if (fight.queued_attack.motion != &custom_motion)
        goto done;
    vf3_native_fight_step_pair(&fight, 0, 0, NULL, NULL);
    vf3_native_motion_player custom_player = {0};
    if (fight.player.action != VF3_NATIVE_ACTION_KICK ||
        fight.player.active_preview_motion != &custom_motion ||
        vf3_native_motion_player_step(&custom_player, &banks[0], &fight.player) != 0 ||
        custom_player.motion_id != custom_id)
        goto done;
    vf3_native_strike authored;
    if (vf3_native_move_motion_load_authored(&custom_motion, &authored, &motions,
            custom_id, NULL, 0) == 0 ||
        vf3_native_move_motion_load_authored(&custom_motion, &authored, &motions,
            custom_id, events.data, events.size) != 0)
        goto done;
    const vf3_native_strike *basic = &banks[0].strikes[0];
    if (authored.first != basic->first || authored.end != basic->end ||
        authored.duration != basic->duration || authored.damage != basic->damage ||
        authored.counter_vulnerable != basic->counter_vulnerable ||
        authored.hit_flags != basic->hit_flags)
        goto done;
    attacker.action = VF3_NATIVE_ACTION_PUNCH;
    attacker.pose = VF3_NATIVE_POSE_PUNCH;
    attacker.pose_frame = authored.first + 1u;
    attacker.active_preview_motion = &custom_motion;
    attacker.active_preview_strike = &authored;
    custom_player = (vf3_native_motion_player){0};
    if (vf3_native_motion_player_step(&custom_player, &banks[0], &attacker) != 0 ||
        custom_player.face_frame != authored.first + 2u)
        goto done;
    printf("fight contacts: punch gap %.4f, sidestep gap %.4f, air gap %.4f, "
           "airborne foot rise %.4f, kick gap %.4f\n",
           close_gap, side_gap, air_gap, foot_rise, kick_gap);
    status = !(close_gap < 0.0f && side_gap > 0.0f && air_gap < 0.0f &&
               foot_rise > 0.1f && kick_gap < 0.0f);
done:
    vf3_native_pose_workspace_destroy(workspace);
    free(data.data);
    free(events.data);
    return status;
}
