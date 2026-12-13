/* Native-view title checks (overlay blink, opening camera, placements and
 * the title part queue). */
#include "native_view_support.h"

static size_t count_overlay(SDL_Surface *surface, SDL_Rect region)
{
    size_t lit = 0;
    for (int y = region.y; y < region.y + region.h; ++y) {
        const uint32_t *row = (const uint32_t *)((const uint8_t *)surface->pixels + y * surface->pitch);
        for (int x = region.x; x < region.x + region.w; ++x)
            lit += (row[x] & 0xffffffu) != 0;
    }
    return lit;
}

int check_title_overlay(const char *path)
{
    vf3_asset_pack pack;
    blob common = {0}, font = {0};
    SDL_Surface *surface = NULL;
    SDL_Renderer *renderer = NULL;
    SDL_Texture *atlas = NULL, *wordmark = NULL, *credits = NULL;
    int failed = 1;
    if (vf3_asset_pack_open(&pack, path) != 0)
        return failed;
    if (load(&pack, "CP_GM_J.BIN", &common) != 0 || load(&pack, "CP_ASC.BIN", &font) != 0)
        goto done;
    surface = SDL_CreateSurface(640, 480, SDL_PIXELFORMAT_ARGB8888);
    renderer = surface ? SDL_CreateSoftwareRenderer(surface) : NULL;
    if (!renderer)
        goto done;
    atlas = vf3_port_hud_load(renderer, common.data, common.size, false);
    wordmark = vf3_port_hud_load(renderer, font.data, font.size, true);
    credits = vf3_port_title_credits_load(renderer, font.data, font.size);
    if (!atlas || !wordmark || !credits || !SDL_SetRenderDrawColor(renderer, 0, 0, 0, 255))
        goto done;
    const SDL_Rect prompt_box = {206, 397, 239, 31};
    const SDL_Rect credits_box = {10, 427, 177, 31};
    const SDL_Rect wordmark_box = {454, 367, 166, 91};
    /* TA 149..151 hidden, 152..175 visible; TA 397 visible, 400..407 hidden. */
    const unsigned ticks[] = {0, 8, 9, 80, 81, 104, 105, 744, 752, 753, 776, 777};
    const bool visible[] = {false, false, true, true, false, false, true,
                            true, true, false, false, true};
    for (size_t i = 0; i < SDL_arraysize(ticks); ++i) {
        if (!SDL_RenderClear(renderer) ||
            !vf3_port_title_overlay(renderer, atlas, wordmark, credits, ticks[i], 640, 480) ||
            !SDL_RenderPresent(renderer) || !SDL_LockSurface(surface))
            goto done;
        const size_t prompt = count_overlay(surface, prompt_box);
        const size_t left = count_overlay(surface, credits_box);
        const size_t right = count_overlay(surface, wordmark_box);
        SDL_UnlockSurface(surface);
        if ((visible[i] ? prompt < 100 : prompt != 0) || left < 100 || right < 100)
            goto done;
    }
    puts("title overlay: disc textures render in all three reference regions with the expected blink");
    failed = 0;
done:
    if (failed)
        fprintf(stderr, "title overlay: render check failed: %s\n", SDL_GetError());
    SDL_DestroyTexture(credits);
    SDL_DestroyTexture(wordmark);
    SDL_DestroyTexture(atlas);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
    release(&font);
    release(&common);
    vf3_asset_pack_close(&pack);
    return failed;
}

int check_title_camera(const char *path)
{
    static const int16_t angles[][2] = {
        {-1242, -4833}, {-1241, 416}, {33, 14425}, {853, 28950},
        {-1757, 17368}, {-1744, -31810}, {1924, -10918}
    };
    static const float measured[][16] = {
        {0.894556701f, 0.0530955605f, -0.443789691f, 0, 0, 0.992918968f, 0.118794084f, 0,
         0.446954608f, -0.106268041f, 0.888222277f, 0, 0.443193883f, -10.7416029f, -52.6327515f, 1},
        {0.999204755f, -0.00473287189f, 0.0395910367f, 0, 0, 0.992930293f, 0.11869888f, 0,
         -0.0398729295f, -0.118604481f, 0.992140651f, 0, -0.480690986f, -10.7201281f, -8.4218111f, 1}
    };
    vf3_asset_pack pack;
    blob raw = {0};
    if (vf3_asset_pack_open(&pack, path) != 0)
        return 1;
    const int loaded = load(&pack, VF3_TITLE_ASSET_NAME, &raw);
    vf3_asset_pack_close(&pack);

    vf3_title_data title;
    vf3_title_pair_offsets pair;
    int failed = loaded != 0 || !vf3_title_data_open(raw.data, raw.size, &title) ||
                 !vf3_title_data_pair_offsets(&title, 0, &pair);
    float largest_error = 0.0f;
    for (size_t i = 0; !failed && i < sizeof angles / sizeof angles[0]; ++i) {
        vf3_title_camera_record record;
        if (!vf3_title_camera_read(title.camera_data, title.camera_size,
                                   pair.camera_offset + i * VF3_TITLE_CAMERA_RECORD_SIZE, &record)) {
            failed = 1;
            break;
        }
        const vf3_stage_camera camera = vf3_stage_camera_look_at(record.eye, record.target, 0x2000u);
        if (camera.filter.pitch != angles[i][0] || camera.filter.yaw != angles[i][1]) {
            fprintf(stderr, "title camera %zu: got pitch %d yaw %d, expected %d and %d\n",
                    i, camera.filter.pitch, camera.filter.yaw, angles[i][0], angles[i][1]);
            failed = 1;
        }
        if (i < sizeof measured / sizeof measured[0]) {
            for (size_t word = 0; word < 16; ++word)
                largest_error = fmaxf(largest_error, fabsf(camera.view[word] - measured[i][word]));
        }
    }
    release(&raw);
    printf("title camera: largest matrix error %.9g\n", (double)largest_error);
    return failed || largest_error > 0.00002f;
}

int check_title_placements(const char *path)
{
    /* Actor XYZ and yaw at 0x0c097040 before the first opening update. */
    static const float expected[2][3] = {
        {0.135234996676445f, 8.989997863769531f, -3.238115072250366f},
        {1.194098949432373f, 8.989997863769531f, -4.0266571044921875f},
    };
    static const uint16_t yaw[] = {0xda16u, 0x5a15u};
    vf3_asset_pack pack;
    blob records = {0}, collision = {0};
    if (vf3_asset_pack_open(&pack, path) != 0)
        return 1;
    const bool loaded = load(&pack, VF3_TITLE_ASSET_NAME, &records) == 0 &&
                        load(&pack, "ST0C.CLI", &collision) == 0;
    vf3_asset_pack_close(&pack);

    vf3_title_data title;
    vf3_stage_heightmap terrain;
    bool valid = loaded && vf3_title_data_open(records.data, records.size, &title) &&
                 vf3_stage_heightmap_open(&terrain, 0x0c, collision.data, collision.size);
    float max_height_error = 0.0f;
    for (unsigned actor = 0; valid && actor < 2; ++actor) {
        vf3_title_placement record;
        float position[3];
        valid = vf3_title_data_placement(&title, 0, actor, 0, &record) &&
                vf3_stage_title_position(&terrain, &record, position);
        if (valid) {
            printf("title actor %u: (%.9g, %.9g, %.9g), yaw 0x%04x\n",
                   actor, position[0], position[1], position[2], record.yaw);
            max_height_error = fmaxf(max_height_error, fabsf(position[1] - expected[actor][1]));
            valid = position[0] == expected[actor][0] && position[2] == expected[actor][2] &&
                    record.yaw == yaw[actor] &&
                    fabsf(position[1] - expected[actor][1]) <= 0x1p-20f;
        }
    }
    release(&collision);
    release(&records);
    if (!valid)
        fputs("title placements: world coordinates differ from the first-pair checkpoint\n", stderr);
    else
        printf("title placements: largest height error %.9g stage units\n", max_height_error);
    return !valid;
}

int check_title_parts(const char *costume, uint32_t body_start, const char *archive)
{
    vf3_asset_pack pack;
    if (strlen(costume) != 3 || vf3_asset_pack_open(&pack, archive) != 0)
        return 1;
    SDL_Surface *surface = SDL_CreateSurface(64, 64, SDL_PIXELFORMAT_ARGB8888);
    SDL_Renderer *renderer = surface ? SDL_CreateSoftwareRenderer(surface) : NULL;
    char body_name[16], head_name[16];
    snprintf(body_name, sizeof body_name, "ROB_%s", costume);
    snprintf(head_name, sizeof head_name, "MKAO_%s", costume);
    vf3_fighter_view body = {0}, head = {0};
    int result = 1;
    if (!renderer || load_view(renderer, &pack, body_name, NULL, &body) != 0 ||
        load_view(renderer, &pack, head_name, NULL, &head) != 0) {
        fprintf(stderr, "%s: cannot load body and head views\n", costume);
        goto done;
    }
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16] = {{0}};
    for (unsigned row = 0; row < VF3_NATIVE_ATTACHMENT_COUNT; ++row)
        for (unsigned i = 0; i < 16; i += 5)
            matrices[row][i] = 1.0f;
    const size_t capacity = (size_t)body.scene.mesh_count + head.scene.mesh_count;
    vf3_fighter_mesh_draw *draws = calloc(capacity, sizeof *draws);
    size_t draw_count = 0;
    if (!draws || vf3_fighter_view_queue_title_parts(draws, &draw_count, capacity,
            &body, &head, body_start, matrices, NULL) != 0) {
        fprintf(stderr, "%s: cannot queue title parts\n", costume);
        free(draws);
        goto done;
    }
    for (size_t i = 0; i < draw_count; ++i) {
        const vf3_fighter_mesh_draw *draw = &draws[i];
        const PolMesh *mesh = &draw->view->scene.meshes[draw->mesh_index];
        printf("row=%u asset=%s.POL slot=%u\n", draw->attachment_index,
               draw->view == &body ? body_name : head_name, mesh->slot_index);
    }
    free(draws);
    result = 0;
done:
    vf3_fighter_view_free(&body);
    vf3_fighter_view_free(&head);
    SDL_DestroyRenderer(renderer);
    SDL_DestroySurface(surface);
    vf3_asset_pack_close(&pack);
    return result;
}
