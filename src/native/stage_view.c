/* Stage camera, scenery and ST0C wall/flag rendering. */
#include "fighter_view_internal.h"
#include "atan_turn.h"
#include "matrix.h"
#include "terrain_wrap.h"
#include <fenv.h>
#include <math.h>
#include <string.h>

/* Retail ST0C light object at 0x0C110E88. */
static const float st0c_light[3] = {-0.3369f, 0.9415f, 0.0f};
static const float radians_per_turn_unit = 6.28318530717958647692f / 65536.0f;

static void stage_camera_prepare(vf3_stage_camera *camera)
{
    /* 0x8C03D4F0 uses cotangent of the half lens angle for the horizontal
     * projection. The vertical multiplier is 31/24 in the game viewport. */
    camera->lens_scale = (360.0f / stage_focal_x) /
        tanf((camera->filter.lens / 2u) * radians_per_turn_unit);
    vf3_native_camera_view(&camera->filter, camera->view);
}

vf3_stage_camera vf3_stage_camera_look_at(const float eye[3], const float target[3], uint16_t lens)
{
    vf3_stage_camera camera = { .filter = vf3_native_camera_look_at(eye, target, lens),
                                .tracking = true };
    stage_camera_prepare(&camera);
    return camera;
}

static bool stage_sky_scroll(const vf3_camera_filter *camera, int yaw_bias,
                             int pitch_bias, int yaw_scale, int *yaw_scroll, int *shift)
{
    /* Camera-to-sprite scroll at 0x8C0C4F16–0x8C0C4FD6. */
    const int lens = camera->lens;
    if (!lens)
        return false;
    *yaw_scroll = (uint16_t)(-camera->yaw - yaw_bias) * yaw_scale /
                  (lens > 0x2600 ? 0x2aaa : 0x2000);
    vf3_native_aim angle = { .fpscr = 0x240001,
                            .fr = { [4] = tanf((lens / 2) * radians_per_turn_unit)
                                         * 0.7741934657f } };
    vf3_native_atan_turn(&angle);
    if (!angle.r[0])
        return false;
    *shift = (int16_t)camera->pitch * 192 / (int)angle.r[0] - pitch_bias;
    return true;
}

size_t vf3_stage_st01_sky(const vf3_camera_filter *camera, float left_edge, float right_edge,
                          vf3_stage_sky_sprite sprites[VF3_STAGE_SKY_MAX_SPRITES])
{
    int scroll, shift;
    if (!stage_sky_scroll(camera, -31232, 16, 496, &scroll, &shift))
        return 0;
    const int rows = shift >= 0 ? shift / 8 : (shift - 7) / 8;
    const float sx = 1.29f;
    const float width = 1024.0f * sx;
    const float top = 8.0f + 1.25f * shift;
    size_t count = 0;
    /* 0x423E–0x4243 in the extended atlas at 0x0C11ABB0. The two
     * border strips repeat vertically (0x8C0C5222 and 0x8C0C5294). */
    if (rows >= 0) {
        const int top_rows = rows < 48 ? rows : 48;
        sprites[count++] = (vf3_stage_sky_sprite){
            0.0f, 0.0f, width, (top_rows + 2) * 10.0f, 1.0f, .99609375f, .9921875f
        };
    }
    if (rows + 35 < 48) {
        const int bottom_rows = rows + 35 > 0 ? rows + 35 : 0;
        sprites[count++] = (vf3_stage_sky_sprite){
            0.0f, 8.0f + bottom_rows * 10.0f, width, (49 - bottom_rows) * 10.0f,
            1.0f, .859375f, .8515625f
        };
    }
    /* 0x8C0C53F6 emits the three bands on page 52 and the tail on 53.
     * The first three advance by width minus one. The tail advances
     * by its full width before the first band repeats. */
    static const float v_start[] = {.99609375f, .7265625f, .453125f, .99609375f, .99609375f};
    static const float v_end[] = {.7265625f, .453125f, .1796875f, .7265625f, .7265625f};
    int left = -(scroll % (3 * 1024 + 896));
    if (left * sx > left_edge) {
        sprites[count++] = (vf3_stage_sky_sprite){
            (left - 896) * sx, top, 896.0f * sx, 350.0f, .875f,
            v_start[3], v_end[3], 1, true
        };
    }
    for (unsigned band = 0; band < SDL_arraysize(v_start); ++band) {
        const bool tail = band == 3;
        const int pixels = tail ? 896 : 1024;
        sprites[count++] = (vf3_stage_sky_sprite){
            left * sx, top, pixels * sx, 350.0f, tail ? .875f : 1.0f,
            v_start[band], v_end[band], tail ? 1 : 0, true
        };
        left += tail ? pixels : pixels - 1;
        if (left * sx > right_edge)
            break;
    }
    return count;
}

static const struct {
    const char *file;
    int yaw, pitch, width, height;
} stage_skies[16] = {
    /* 0x0C110B88 (tile and pitch), 0x0C111788 (yaw), 0x0C11ABB0
     * (atlas), 0x0C0F3DD8 (texture-page to disc-file mapping). */
    [0x01] = {"CP_SKY1D.BIN", -31232,  16, 1024, 280},
    [0x04] = {"CP_SKY0C.BIN",  -4352, -70,  992, 296},
    [0x05] = {"CP_SKY0B.BIN",  -2816, 160,  992, 384},
    [0x07] = {"CP_SKY17.BIN",      0,   0,  992, 344},
    [0x09] = {"CP_SKY0C.BIN",  10240,  30,  992, 296},
    [0x0b] = {"CP_SKY1F.BIN",  12032, 100,  992, 320},
    [0x0c] = {"CP_SKY09.BIN",      0,   0,  992, 320},
    [0x0d] = {"CP_SKY11.BIN",      0,  60,  992, 280},
    [0x0e] = {"CP_SKY1E.BIN",      0, -60,  992, 304},
    [0x0f] = {"CP_SKY05.BIN",      0, -16, 1024, 296},
};

const char *vf3_stage_sky_file(uint8_t stage)
{
    return stage < SDL_arraysize(stage_skies) ? stage_skies[stage].file : NULL;
}

size_t vf3_stage_sky(uint8_t stage, const vf3_camera_filter *camera,
    float left_edge, float right_edge, vf3_stage_sky_sprite *sprites)
{
    if (!vf3_stage_sky_file(stage))
        return 0;
    if (stage == 1)
        return vf3_stage_st01_sky(camera, left_edge, right_edge, sprites);
    int yaw_scroll, shift;
    /* The 0x4217 band uses a multiplier of 512 (0x8C0C4F3C). */
    if (!stage_sky_scroll(camera, stage_skies[stage].yaw, stage_skies[stage].pitch,
                          stage == 0x0f ? 512 : 496,
                          &yaw_scroll, &shift))
        return 0;
    const int tile_width = stage_skies[stage].width;
    const int tile_height = stage_skies[stage].height;
    const int rows = shift >= 0 ? shift / 8 : (shift - 7) / 8;
    const int tile_rows = tile_height / 8;
    const float v_end = 1.0f - tile_height / 1024.0f;
    const float u_end = tile_width / 1024.0f;

    /* 0x8C07B35C supplies the scales and origin. Neighboring tiles supply
     * the 8-pixel top and bottom strips. */
    const float width = tile_width * 1.29f;
    const float left = -(yaw_scroll % tile_width) * 1.29f;
    const float top = 8.0f + 1.25f * shift;
    size_t count = 0;
    if (rows >= 0) {
        const int top_rows = rows < 48 ? rows : 48;
        sprites[count++] = (vf3_stage_sky_sprite){
            0.0f, 0.0f, width, (top_rows + 2) * 10.0f,
            u_end, 0.99609375f, 0.9921875f
        };
    }
    if (rows + tile_rows < 48) {
        const int bottom_rows = SDL_max(rows + tile_rows, 0);
        sprites[count++] = (vf3_stage_sky_sprite){
            0.0f, 8.0f + bottom_rows * 10.0f, width, (49 - bottom_rows) * 10.0f,
            u_end, v_end + 8.0f / 1024.0f, v_end
        };
    }
    sprites[count++] = (vf3_stage_sky_sprite){
        left, top, width, tile_height * 1.25f, u_end, 0.99609375f, v_end
    };
    sprites[count++] = (vf3_stage_sky_sprite){
        left + (tile_width - 1) * 1.29f, top, width, tile_height * 1.25f,
        stage == 0x0c ? 0.96484375f : u_end, 0.99609375f, v_end
    };
    return count;
}

size_t vf3_stage_st0c_sky(const vf3_camera_filter *camera, vf3_stage_sky_sprite sprites[4])
{
    return vf3_stage_sky(0x0c, camera, 0.0f, 640.0f, sprites);
}

size_t vf3_stage_st09_sky(const vf3_camera_filter *camera, vf3_stage_sky_sprite sprites[4])
{
    return vf3_stage_sky(9, camera, 0.0f, 640.0f, sprites);
}

size_t vf3_stage_st0d_sky_rows(vf3_stage_sky_sprite tile, uint64_t tick,
    vf3_stage_sky_sprite rows[VF3_ST0D_SKY_ROWS])
{
    /* 0x8C0C4E34 builds a periodic, phase-modulated sine. 0x8C0C5A74
     * places its 160 samples within the 384 rows of the logical sky. */
    const int shift = (int)lroundf((tile.y - 8.0f) / 1.25f);
    const int start = 100 + shift;
    const unsigned phase = (unsigned)(tick % 320u) / 2u;
    size_t count = 0;
    for (unsigned i = 0; i < VF3_ST0D_SKY_ROWS; ++i) {
        const float y = tile.y + 10.0f * i;
        if (y < -10.0f || y >= 480.0f)
            continue;
        /* Each strip samples the table at the lower edge. */
        const int sample = SDL_max(0, (int)((y + 10.0f) * 0.8f)) - start;
        int displacement = 8;
        if (sample >= 0 && sample < 160) {
            const unsigned index = (phase + (unsigned)sample) % 160u + 1u;
            const uint16_t angle = (uint16_t)(0x332u * index +
                (int)(8000.0f * sinf((uint16_t)(0x996u * index) * radians_per_turn_unit)));
            const float gain = sample * 0x1.999998p-8f;
            displacement += (int)(3.5f * sinf(angle * radians_per_turn_unit) * gain * 1.29f);
        }
        rows[count] = tile;
        rows[count].x += (float)displacement;
        rows[count].y = y;
        rows[count].height = 10.0f;
        rows[count].v_start = 1.0f - i / 128.0f;
        rows[count].v_end = 1.0f - (i + 1u) / 128.0f;
        ++count;
    }
    return count;
}

/* The height maps run along Z as the camera does, against the actors' world. */
static float camera_ground_height(const void *terrain, float x, float z)
{
    return vf3_stage_height(terrain, x, z);
}

static void track_channel(vf3_camera_motion *channel, const float input[3],
    const vf3_camera_motion_parameters *parameters, bool reset)
{
    if (reset) {
        *channel = (vf3_camera_motion){0};
        memcpy(channel->position, input, sizeof channel->position);
    } else {
        vf3_native_camera_motion(channel, input, parameters, 0);
    }
}

vf3_stage_camera vf3_stage_camera_track(vf3_stage_camera camera,
    const vf3_stage_heightmap *terrain, const float anchors[2][3],
    const uint8_t kinds[2], bool snap)
{
    vf3_camera_motion_parameters anchor_motion = {0, .32f, .8f, .128f, .24f, .96f};
    const bool reset = snap || !camera.tracking;
    if (reset) {
        camera.filter = (vf3_camera_filter){ .lens = 8530u, .lens_ticks = 31 };
        camera.profile = vf3_native_camera_normal_profile();
        camera.profile_style = 0;
    }
    vf3_camera_framing framing = { .actor_kind = {kinds[0], kinds[1]}, .stage = terrain->stage,
                                   .follow_both = true, .reset = reset };
    for (unsigned i = 0; i < 2; ++i) {
        framing.anchor[i][0] = anchors[i][0];
        framing.anchor[i][1] = anchors[i][1];
        framing.anchor[i][2] = anchors[i][2];
        anchor_motion.radius = camera.profile.anchor_radius[i];
        track_channel(&camera.anchors[i], framing.anchor[i], &anchor_motion, reset);
        memcpy(framing.filtered_anchor[i], camera.anchors[i].position,
               sizeof framing.filtered_anchor[i]);
    }
    const bool initializing_lens = camera.filter.lens_ticks > 0;
    vf3_native_camera_orbit(&camera.orbit, framing.anchor,
        initializing_lens ? camera.eye.position : camera.filter.eye,
        initializing_lens ? camera.target.position : camera.filter.target, reset, &camera.profile);
    framing.yaw = camera.orbit.yaw;
    framing.reverse_orbit = camera.orbit.reverse;
    float eye[3], target[3];
    vf3_native_camera_frame(&framing, &camera.filter,
                                &camera.profile,
                                camera_ground_height, terrain, eye, target);
    if (terrain->stage == 0x0b) {
        /* Anchor the preview to the floor without changing the view angle. */
        const float floor = vf3_stage_height(terrain, target[0], target[2]);
        eye[1] += floor;
        target[1] += floor;
    }
    /* The standalone combat loop is the regular two-actor view. Retail
     * applies the profile after framing and before advancing these channels. */
    const vf3_camera_profile_actor actors[2] = {{0}};
    vf3_native_camera_adjust_profile(&camera.profile, framing.stage, 0, 4u, actors, 0,
                                     &camera.profile_style, .064f);
    const vf3_camera_motion_parameters eye_motion =
        {camera.profile.eye_radius, .32f, .88f, .128f, .24f, .96f};
    const vf3_camera_motion_parameters target_motion =
        {camera.profile.target_radius, .32f, .72f, .128f, .24f, .96f};
    track_channel(&camera.eye, eye, &eye_motion, reset);
    track_channel(&camera.target, target, &target_motion, reset);
    vf3_camera_goal goal = {
        .eye_gain = {-0.049999997f, 0.119999997f, 0.079999998f},
        .target_gain = {-0.099999994f, 0.159999996f, 0.119999997f},
        .lens_floor = 28.0f,
        .lens_limit = 200.0f,
        .lens_offset = 0.61746573f,
        .lens_width = 21.956041f,
        .lens_distance = 50.0f,
        .snap = reset
    };
    memcpy(goal.eye, camera.eye.position, sizeof goal.eye);
    memcpy(goal.target, camera.target.position, sizeof goal.target);
    vf3_native_camera_filter(&camera.filter, &goal);
    stage_camera_prepare(&camera);
    camera.tracking = true;
    return camera;
}

vf3_stage_camera vf3_stage_camera_blend(vf3_stage_camera previous,
    vf3_stage_camera current, float alpha)
{
    for (unsigned i = 0; i < 3; ++i)
        current.filter.eye[i] = previous.filter.eye[i] +
            alpha * (current.filter.eye[i] - previous.filter.eye[i]);
    const int16_t turn = (int16_t)(current.filter.yaw - previous.filter.yaw);
    current.filter.yaw = (int16_t)(previous.filter.yaw + lroundf(alpha * turn));
    current.filter.pitch = (int16_t)lroundf(previous.filter.pitch +
        alpha * (current.filter.pitch - previous.filter.pitch));
    current.filter.lens = (uint16_t)lroundf(previous.filter.lens +
        alpha * (current.filter.lens - previous.filter.lens));
    stage_camera_prepare(&current);
    return current;
}

vf3_stage_projection vf3_stage_project(const vf3_stage_camera *camera,
                                        float x, float y, float z)
{
    float view[3];
    if (camera->tracking) {
        const float point[3] = {x, y, z};
        vf3_native_matrix_transform_point(camera->view, point, view);
        view[2] = -view[2];
    } else {
        stage_view_vector(x - camera->x, y - camera->y, z - camera->z, view);
        view[0] -= 0.0338732f;
        view[1] -= 1.3834645f;
        view[2] += camera->depth;
    }
    const float depth = view[2];
    const float lens_scale = camera->tracking ? camera->lens_scale : 1.0f;
    const float inverse_depth = lens_scale / fmaxf(depth, stage_near);
    const float scale = stage_focal_x * inverse_depth;
    return (vf3_stage_projection){
        stage_center_x + view[0] * scale,
        stage_center_y - view[1] * stage_focal_y * inverse_depth,
        scale, depth
    };
}

enum { HEIGHTMAP_SIDE = 128, HEIGHTMAP_BYTES = HEIGHTMAP_SIDE * HEIGHTMAP_SIDE * 4 };

static uint32_t heightmap_word(const uint8_t *bytes)
{
    uint32_t word;
    memcpy(&word, bytes, sizeof word);
    return SDL_Swap32LE(word);
}

bool vf3_stage_heightmap_open(vf3_stage_heightmap *map, uint8_t stage,
                              const void *data, size_t size)
{
    const uint8_t *bytes = data;
    *map = (vf3_stage_heightmap){0};
    if (!bytes || size < 0x18 || heightmap_word(bytes) != 0x18)
        return false;
    const uint32_t offset = heightmap_word(bytes + 4);
    if (offset < 0x18 || (offset & 3u) || offset > size || size - offset < HEIGHTMAP_BYTES)
        return false;
    map->samples = bytes + offset;
    map->cli = bytes;
    map->cli_size = size;
    map->stage = stage;
    return true;
}

static float heightmap_sample(const vf3_stage_heightmap *map, unsigned index)
{
    /* ST0C fixups made by the CLI loader at 0x8C068C36. */
    if (map->stage == 0x0cu) {
        if (index == 0x288cu / 4u)
            return 8.68574905f;
        if (index == 0xd08cu / 4u)
            return 9.70499992f;
    }
    const uint32_t word = heightmap_word(map->samples + 4u * index);
    float height;
    memcpy(&height, &word, sizeof height);
    return height;
}

float vf3_stage_height(const vf3_stage_heightmap *map, float x, float z)
{
    if (map->stage == 0x0bu && map->platforms)
        return vf3_st0b_terrain_height(map->samples, map->platforms, x, z);
    /* The stage transform at 0x8C068D54 precedes the common grid path. */
    x = vf3_native_terrain_axis(map->stage, x);
    z = vf3_native_terrain_axis(map->stage, z);
    const float gx = fmaf(5.0f, fminf(12.0f, fmaxf(-12.0f, x)), 64.0f);
    const float gz = fmaf(5.0f, fminf(12.0f, fmaxf(-12.0f, z)), 64.0f);
    const unsigned ix = (unsigned)gx, iz = (unsigned)gz;
    const float u = gx - (float)ix, v = gz - (float)iz;
    const unsigned index = iz * HEIGHTMAP_SIDE + ix;
    const float a = heightmap_sample(map, index) * (1.0f - u) * (1.0f - v);
    const float b = heightmap_sample(map, index + 1) * u * (1.0f - v);
    const float c = heightmap_sample(map, index + HEIGHTMAP_SIDE) * (1.0f - u);
    const float d = heightmap_sample(map, index + HEIGHTMAP_SIDE + 1) * u;
    return fmaf(v, c, a) + fmaf(v, d, b);
}

bool vf3_stage_title_position(const vf3_stage_heightmap *terrain,
    const vf3_title_placement *placement, float position[3])
{
    if (!terrain || terrain->stage != 0x0cu || !terrain->samples ||
        !placement || placement->costume == 0xffu || !position)
        return false;

    /* ST0C's descriptor at 0x0c110e88 has zero placement offset and rotation.
     * 0x0c0670a8 negates Z for actor space. The terrain call uses the
     * original Z and replaces the authored Y for the title costumes. */
    const float x = placement->position[0], z = placement->position[2];
    const int rounding = fegetround();
    fesetround(FE_TOWARDZERO);
    const float y = vf3_stage_height(terrain, x, z);
    fesetround(rounding);
    position[0] = x;
    position[1] = y;
    position[2] = -z;
    return true;
}

void vf3_stage_fighter_position(const vf3_stage_heightmap *terrain,
    const vf3_native_fighter *fighter, float position[3])
{
    const float x = (fighter->x - 0.5f) * VF3_NATIVE_RING_SCENE_WIDTH;
    const float z = (0.5f - fighter->depth) * VF3_NATIVE_RING_SCENE_DEPTH;
    position[0] = x;
    position[1] = vf3_stage_height(terrain, x, -z);
    position[2] = z;
}

static SDL_Vertex near_plane_vertex(SDL_Vertex a, float da, SDL_Vertex b, float db)
{
    const float t = (stage_near - da) / (db - da);
    const float wa = (1.0f - t) * fmaxf(da, stage_near) / stage_near;
    const float wb = t * fmaxf(db, stage_near) / stage_near;
    const float light = a.color.r + t * (b.color.r - a.color.r);
    return (SDL_Vertex){
        .position = {
            stage_center_x + (a.position.x - stage_center_x) * wa +
                             (b.position.x - stage_center_x) * wb,
            stage_center_y + (a.position.y - stage_center_y) * wa +
                             (b.position.y - stage_center_y) * wb
        },
        .color = {light, light, light, a.color.a + t * (b.color.a - a.color.a)},
        .tex_coord = {
            a.tex_coord.x + t * (b.tex_coord.x - a.tex_coord.x),
            a.tex_coord.y + t * (b.tex_coord.y - a.tex_coord.y)
        }
    };
}

static bool draw_stage_mesh(SDL_Renderer *renderer, vf3_fighter_view *view,
                            const PolMesh *mesh, float alpha)
{
    const bool textured = mesh->texture_index != POL_TEXTURE_NONE;
    SDL_Texture *texture = !textured || view->raster
        ? NULL : view->textures[mesh->texture_index];
    const vf3_fighter_texture *cpu_texture = textured && view->raster
        ? &view->cpu_textures[mesh->texture_index] : NULL;
    const bool ignore_texture_alpha = (mesh->flags & (1u << 19)) != 0;
    /* TSP source-alpha / inverse-source-alpha blending uses the sorted pass. */
    const bool translucent = alpha < 1.0f ||
        (textured && (mesh->flags & 0xfc000000u) == 0x94000000u);
    /* Retail sets the PCW shadow bit only on the floor models of ST0C (slots
     * 0, 1, 3, 6 and 7 in the TA 277, 2418 and 2420 logs). */
    if (view->raster)
        view->raster->receiving = view->shadow_receivers >> (mesh->slot_index & 31u) & 1u &&
                                  mesh->slot_index < 32u;
    if (view->raster)
        view->raster->mirror = mesh->flags >> 17 & 3u;
    int visible[768];
    int count = 0;
    for (uint32_t i = 0; i + 2 < mesh->index_count; i += 3) {
        const int *triangle = view->indices + mesh->first_index + i;
        float depth[3];
        unsigned front = 0;
        for (unsigned j = 0; j < 3; ++j) {
            depth[j] = view->vertex_depth[triangle[j]];
            front += depth[j] >= stage_near;
        }
        if (front == 3) {
            if (view->raster) {
                if (vf3_view_isp_culled(view, mesh->first_index + i, &view->vertices[triangle[0]],
                        &view->vertices[triangle[1]], &view->vertices[triangle[2]], 1))
                    continue;
                if (translucent) {
                    if (!vf3_view_queue_translucent_triangle(view->raster, cpu_texture, ignore_texture_alpha,
                            &view->vertices[triangle[0]], &view->vertices[triangle[1]],
                            &view->vertices[triangle[2]], depth[0], depth[1], depth[2]))
                        return false;
                } else {
                    vf3_view_raster_triangle(view->raster, cpu_texture, ignore_texture_alpha, false,
                        &view->vertices[triangle[0]], &view->vertices[triangle[1]],
                        &view->vertices[triangle[2]], depth[0], depth[1], depth[2]);
                }
                continue;
            }
            for (unsigned j = 0; j < 3; ++j)
                visible[count++] = triangle[j];
            if (count == (int)SDL_arraysize(visible)) {
                SDL_RenderGeometry(renderer, texture, view->vertices,
                    (int)view->scene.vertex_count, visible, count);
                count = 0;
            }
        } else if (front) {
            SDL_Vertex clipped[4];
            float clipped_depth[4];
            int vertices = 0;
            for (unsigned a = 0, b = 2; a < 3; b = a++) {
                const bool keep_a = depth[a] >= stage_near;
                const bool keep_b = depth[b] >= stage_near;
                if (keep_a != keep_b) {
                    clipped_depth[vertices] = stage_near;
                    clipped[vertices++] = near_plane_vertex(view->vertices[triangle[b]],
                        depth[b], view->vertices[triangle[a]], depth[a]);
                }
                if (keep_a) {
                    clipped_depth[vertices] = depth[a];
                    clipped[vertices++] = view->vertices[triangle[a]];
                }
            }
            if (view->raster) {
                for (int v = 1; v + 1 < vertices; ++v) {
                    if (vf3_view_isp_culled(view, mesh->first_index + i, &clipped[0], &clipped[v],
                                   &clipped[v + 1], 1))
                        continue;
                    if (translucent) {
                        if (!vf3_view_queue_translucent_triangle(view->raster, cpu_texture, ignore_texture_alpha,
                                &clipped[0], &clipped[v], &clipped[v + 1],
                                clipped_depth[0], clipped_depth[v], clipped_depth[v + 1]))
                            return false;
                    } else {
                        vf3_view_raster_triangle(view->raster, cpu_texture, ignore_texture_alpha, false,
                            &clipped[0], &clipped[v], &clipped[v + 1],
                            clipped_depth[0], clipped_depth[v], clipped_depth[v + 1]);
                    }
                }
            } else {
                static const int fan[] = {0, 1, 2, 0, 2, 3};
                SDL_RenderGeometry(renderer, texture, clipped, vertices, fan,
                                   3 * (vertices - 2));
            }
        }
    }
    if (count)
        SDL_RenderGeometry(renderer, texture, view->vertices,
                           (int)view->scene.vertex_count, visible, count);
    if (view->raster)
        view->raster->mirror = 0;
    return true;
}

static void project_stage_vertex(vf3_fighter_view *view, uint32_t index,
                                 const vf3_stage_camera *camera, const float matrix[16])
{
    const PolMeshVertex *source = &view->scene.vertices[index];
    const float local[3] = {source->x, source->y, source->z};
    float world[3] = {source->x, source->y, source->z};
    if (matrix)
        vf3_native_matrix_transform_point(matrix, local, world);
    const vf3_stage_projection point = vf3_stage_project(camera, world[0], world[1], world[2]);
    SDL_Vertex *target = &view->vertices[index];
    target->position.x = point.x;
    target->position.y = point.y;
    view->vertex_depth[index] = point.depth;
    float light;
    if (view->raster && !view->preview_stage_light) {
        float normal[3] = {source->nx, source->ny, source->nz};
        if (matrix)
            for (unsigned axis = 0; axis < 3; ++axis)
                normal[axis] = matrix[axis] * source->nx + matrix[4 + axis] * source->ny +
                               matrix[8 + axis] * source->nz;
        light = retail_light(st0c_light, normal[0], normal[1], normal[2]);
    } else { /* preview: the other stages' lights are not recovered */
        light = 0.85f + 0.15f * fmaxf(0.0f, fminf(1.0f, source->ny));
    }
    target->color = (SDL_FColor){light, light, light, 1.0f};
    target->tex_coord = (SDL_FPoint){source->u, source->v};
}

static bool draw_stage_slot(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, uint32_t slot, const float matrix[16], float alpha)
{
    const PolModel *model = NULL;
    for (uint32_t i = 0; i < view->scene.model_count; ++i) {
        if (view->scene.models[i].slot_index == slot) {
            model = &view->scene.models[i];
            break;
        }
    }
    if (!model)
        return false;
    for (uint32_t i = 0; i < model->mesh_count; ++i) {
        const PolMesh *mesh = &view->scene.meshes[model->first_mesh + i];
        /* POL references may share a vertex across slots. Project it with
         * this model's matrix before submitting the mesh that uses it. */
        for (uint32_t j = 0; j < mesh->index_count; ++j) {
            project_stage_vertex(view, view->scene.indices[mesh->first_index + j],
                                 camera, matrix);
            view->vertices[view->scene.indices[mesh->first_index + j]].color.a = alpha;
        }
        if (!draw_stage_mesh(renderer, view, mesh, alpha))
            return false;
    }
    return true;
}

static bool draw_stage_walls(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const float alpha[2])
{
    return draw_stage_slot(renderer, view, camera, 0, NULL, alpha ? alpha[0] : 1.0f) &&
           draw_stage_slot(renderer, view, camera, 1, NULL, alpha ? alpha[1] : 1.0f);
}

enum { ST02_EAST_TRACK, ST02_WEST_TRACK, ST02_CENTER_TRACK };

void vf3_stage_st02_trains_reset(vf3_st02_trains *trains)
{
    /* The round reset at 0x8C08AC8C restarts the two near tracks. */
    trains->outer_tick = 400;
}

void vf3_stage_st02_trains_init(vf3_st02_trains *trains)
{
    *trains = (vf3_st02_trains){.center_tick = 550};
    vf3_stage_st02_trains_reset(trains);
}

static float st02_track_position(float speed, uint16_t tick, float start)
{
    /* A double represents the fused result exactly for the 2000-tick
     * path. Reproduce FPSCR.RM=1 without changing the host rounding mode. */
    const double exact = (double)speed * tick + start;
    const float rounded = (float)exact;
    return fabs((double)rounded) > fabs(exact) ? nextafterf(rounded, 0.0f) : rounded;
}

void vf3_stage_st02_trains_step(vf3_st02_trains *trains)
{
    /* 0x8C08ACC0 holds the outer trains after their first pass. The center
     * train loops independently through its 2000-update path. */
    static const float speed = 0x1.61e4f6p-2f;
    if (trains->outer_tick < 1798) {
        ++trains->outer_tick;
        trains->track_z[ST02_EAST_TRACK] = st02_track_position(-speed, trains->outer_tick, 205.0f);
        trains->track_z[ST02_WEST_TRACK] = st02_track_position(speed, trains->outer_tick, -75.0f);
    }
    trains->center_tick = (trains->center_tick + 1u) % 2000u;
    trains->track_z[ST02_CENTER_TRACK] = st02_track_position(speed, trains->center_tick, -0x1.2c4cccp+8f);
}

size_t vf3_stage_st02_car_positions(const vf3_st02_trains *trains, bool center_visible,
    vf3_st02_car cars[VF3_ST02_MAX_CARS])
{
    /* The translated positions at 0x8C08AF50 use the opposite world Z. */
    static const float track_x[] = {0x1.4ffffep+3f, -0x1.4ffffep+3f, 0x1.619998p+4f};
    static const uint16_t yaw[] = {0xc000, 0x4000, 0xc000};
    size_t count = 0;
    const size_t track_count = center_visible ? VF3_ST02_TRACK_COUNT : ST02_CENTER_TRACK;
    for (size_t track = 0; track < track_count; ++track) {
        float z = trains->track_z[track];
        for (unsigned car = 0; car < 8; ++car, z -= 18.0f) {
            if (fabsf(z) <= 0x1.03fffep+8f)
                cars[count++] = (vf3_st02_car){{track_x[track], 0x1.2cccccp+1f, -z}, yaw[track]};
        }
    }
    return count;
}

bool vf3_stage_view_draw_st02(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st02_trains *trains, const float wall_alpha[2])
{
    vf3_st02_car cars[VF3_ST02_MAX_CARS];
    const size_t count = vf3_stage_st02_car_positions(trains, true, cars);
    for (size_t i = 0; i < count; ++i) {
        float matrix[16];
        vf3_native_matrix_euler_z_y_x(0, cars[i].yaw, 0, matrix);
        memcpy(matrix + 12, cars[i].position, sizeof cars[i].position);
        if (!draw_stage_slot(renderer, view, camera, 2, matrix, 1.0f))
            return false;
    }
    return draw_stage_walls(renderer, view, camera, wall_alpha);
}

bool vf3_stage_view_draw_model(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, uint32_t slot, const float region_matrix[16])
{
    if (!renderer || !view || !view->vertices || !view->vertex_depth || !camera ||
        !region_matrix)
        return false;
    float draw_matrix[16];
    memcpy(draw_matrix, region_matrix, sizeof draw_matrix);
    /* 0x0C088178 negates only the translation Z of the region matrix. */
    draw_matrix[14] = -draw_matrix[14];
    return draw_stage_slot(renderer, view, camera, slot, draw_matrix, 1.0f);
}

/* Constructor table at 0x0C0F6900. */
static const struct {
    float position[3];
    uint8_t side;
} st09_perches[VF3_ST09_BIRD_COUNT] = {
    {{0x1.033332p+3f, 0x1.36b85p+3f, -0x1.8p+2f}, 0},
    {{0x1.033332p+3f, 0x1.36b85p+3f, -0x1.733332p+2f}, 0},
    {{0x1.033332p+3f, 0x1.36b85p+3f, -0x1.599998p+2f}, 0},
    {{0x1.033332p+3f, 0x1.36b85p+3f, -0x1.4p+2f}, 0},
    {{0x1.033332p+3f, 0x1.36b85p+3f, -0x1.333332p+2f}, 0},
    {{0x1.033332p+3f, 0x1.36b85p+3f, -0x1.266666p+2f}, 0},
    {{0x1.033332p+3f, 0x1.36b85p+3f, -0x1.066666p+2f}, 0},
    {{0x1.033332p+3f, 0x1.36b85p+3f, -0x1.d99998p+1f}, 0},
    {{0x1.033332p+3f, 0x1.36b85p+3f, -0x1.cp+1f}, 0},
    {{0x1.033332p+3f, 0x1.36b85p+3f, -0x1.8p+1f}, 0},
    {{0x1.033332p+3f, 0x1.266666p+3f, -0x1.199998p+1f}, 0},
    {{0x1.033332p+3f, 0x1.266666p+3f, -0x1p+1f}, 0},
    {{0x1.033332p+3f, 0x1.266666p+3f, -0x1.8p+0f}, 0},
    {{0x1.033332p+3f, 0x1.119998p+3f, -0x1.4cccccp+0f}, 0},
    {{0x1.033332p+3f, 0x1.033332p+3f, -0x1.999998p-1f}, 0},
    {{0x1.033332p+3f, 0x1.e8p+2f, -0x1.999998p-2f}, 0},
    {{0x1.033332p+3f, 0x1.e8p+2f, 0x1.999998p-4f}, 0},
    {{0x1.033332p+3f, 0x1.1e6666p+3f, -0x1.999998p-2f}, 0},
    {{0x1.033332p+3f, 0x1.1e6666p+3f, -0x1.999998p-3f}, 0},
    {{0x1.033332p+3f, 0x1.1e6666p+3f, 0x1.999998p-4f}, 0},
    {{0x1.033332p+3f, 0x1.033332p+3f, 0x1p-1f}, 0},
    {{0x1.033332p+3f, 0x1.266666p+3f, 0x1.4cccccp+0f}, 0},
    {{0x1.033332p+3f, 0x1.e8p+2f, 0x1.999998p+0f}, 0},
    {{0x1.033332p+3f, 0x1.e8p+2f, 0x1.ccccccp+0f}, 0},
    {{0x1.033332p+3f, 0x1.e8p+2f, 0x1.666666p-1f}, 0},
    {{0x1.c81062p+1f, 0x1.299998p+3f, -0x1.ac1892p+2f}, 1},
    {{0x1.a1a9fap+1f, 0x1.299998p+3f, -0x1.ac1892p+2f}, 1},
    {{0x1.881062p+1f, 0x1.299998p+3f, -0x1.ac1892p+2f}, 1},
    {{0x1.481062p+1f, 0x1.1b7cecp+3f, -0x1.a66666p+2f}, 1},
    {{0x1.21a9fap+1f, 0x1.1b7cecp+3f, -0x1.a66666p+2f}, 1},
    {{0x1.c353f6p+0f, 0x1.1b7cecp+3f, -0x1.a66666p+2f}, 1},
    {{0x1.9020c4p+0f, 0x1.299998p+3f, -0x1.ac1892p+2f}, 1},
};

static uint16_t stage_random(uint32_t *seed)
{
    *seed = *seed * UINT32_C(0x41c64e6d) + UINT32_C(0x3039);
    return (*seed >> 16) & 0x7fffu;
}

/* Respawn at 0x8C08497C. The common height limit in 0x0C0F4DC8 is 8. */
static void st04_spawn_spark(vf3_st04_fire *fire, vf3_st04_spark *spark)
{
    static const struct {
        float y, rise, gravity, shrink, drift;
    } spawns[16] = {
        {0x1.a99998p+2f, 0x1.604188p-5f, 0x1.0624dcp-11f, 0x1.16872ap-4f, 0x1.47ae14p-5f},
        {0x1.acccccp+2f, 0x1.78d4fcp-6f, 0x1.54c984p-11f, 0x1.6872b0p-4f, 0x1.999998p-5f},
        {0x1.b33332p+2f, 0x1.604188p-5f, 0x1.54c984p-11f, 0x1.6872b0p-4f, -0x1.eb851ep-6f},
        {0x1.b33332p+2f, 0x1.604188p-5f, 0x1.54c984p-11f, 0x1.ba5e34p-4f, -0x1.999998p-5f},
        {0x1.a99998p+2f, 0x1.604188p-5f, 0x1.0624dcp-11f, 0x1.6872b0p-4f, 0x1.47ae14p-6f},
        {0x1.a99998p+2f, 0x1.78d4fcp-6f, 0x1.0624dcp-11f, 0x1.0624dcp-3f, 0x1.999998p-4f},
        {0x1.b00000p+2f, 0x1.604188p-5f, 0x1.54c984p-11f, 0x1.0624dcp-3f, 0x1.47ae14p-4f},
        {0x1.b00000p+2f, 0x1.78d4fcp-6f, 0x1.54c984p-11f, 0x1.6872b0p-4f, 0x1.999998p-5f},
        {0x1.b00000p+2f, 0x1.604188p-5f, 0x1.54c984p-11f, 0x1.6872b0p-4f, 0x1.eb851ep-6f},
        {0x1.b33332p+2f, 0x1.604188p-5f, 0x1.54c984p-11f, 0x1.6872b0p-4f, -0x1.eb851ep-5f},
        {0x1.b66666p+2f, 0x1.604188p-5f, 0x1.54c984p-11f, 0x1.ba5e34p-4f, -0x1.47ae14p-6f},
        {0x1.b66666p+2f, 0x1.604188p-5f, 0x1.54c984p-11f, 0x1.ba5e34p-4f, 0x1.1eb850p-4f},
        {0x1.b66666p+2f, 0x1.604188p-5f, 0x1.54c984p-11f, 0x1.ba5e34p-4f, 0x1.999998p-4f},
        {0x1.bcccccp+2f, 0x1.604188p-5f, 0x1.54c984p-11f, 0x1.ba5e34p-4f, 0x1.eb851ep-6f},
        {0x1.b99998p+2f, 0x1.604188p-5f, 0x1.3a92a2p-12f, 0x1.41205ap-7f, -0x1.47ae14p-6f},
        {0x1.b99998p+2f, 0x1.604188p-5f, 0x1.3a92a2p-12f, 0x1.41205ap-7f, 0x1.eb851ep-7f},
    };
    static const float size[] = {0x1.333332p-2f, 0x1.0a3d7p-2f, 0x1.147aep-2f, 0x1.333332p-2f};
    static const int16_t phase_step[] = {512, 256, -1280, 1280, -1024, 336, 768, -1536};
    const unsigned index = (fire->next_spawn + 1u) & 15u;
    if (!index && !fire->allow_spawn_wrap)
        return;
    fire->next_spawn = index;
    const unsigned random = stage_random(&fire->random);
    *spark = (vf3_st04_spark){
        .position = {0x1.766666p+2f + (random & 4095u) / 4095.0f,
                     spawns[index].y + ((random << 8) & 4095u) / 4095.0f,
                     0x1.651eb6p+2f + ((random << 10) & 4095u) / 4095.0f},
        .rise = spawns[index].rise,
        .gravity = spawns[index].gravity,
        .size = size[random & 3u],
        .shrink = spawns[index].shrink,
        .height_limit = 8.0f,
        .drift = spawns[index].drift,
        .phase = {spark->phase[0], spark->phase[1]},
        .phase_step = {phase_step[(random >> 8) & 7u], phase_step[(random >> 10) & 7u]}
    };
}

static unsigned st04_spawn_wait(unsigned random)
{
    static const unsigned delays[] = {40, 36, 60, 50, 10, 33, 18, 15};
    return delays[(random >> 8) & 7u];
}

void vf3_stage_st04_fire_init(vf3_st04_fire *fire)
{
    /* 0x8C084A96 uses a shared retail RNG. The standalone scene owns a
     * deterministic stream initialized when its arena is loaded. */
    *fire = (vf3_st04_fire){.random = 1, .allow_spawn_wrap = true};
    fire->spawn_wait = st04_spawn_wait(stage_random(&fire->random));
    for (size_t i = 0; i < VF3_ST04_SPARK_COUNT; ++i)
        st04_spawn_spark(fire, &fire->sparks[i]);
}

void vf3_stage_st04_fire_step(vf3_st04_fire *fire)
{
    /* 0x8C084B00 changes the emission gate and advances each spark record. */
    if (fire->spawn_wait <= 1) {
        static const bool wrap[] = {false, true, true, false, false, true, false, true};
        const unsigned random = stage_random(&fire->random);
        fire->spawn_wait = st04_spawn_wait(random);
        fire->allow_spawn_wrap = wrap[(random >> 1) & 7u];
    } else {
        --fire->spawn_wait;
    }
    for (size_t i = 0; i < VF3_ST04_SPARK_COUNT; ++i) {
        vf3_st04_spark *spark = &fire->sparks[i];
        for (size_t axis = 0; axis < 2; ++axis) {
            spark->phase[axis] += spark->phase_step[axis];
            spark->position[axis * 2] += spark->drift * sinf(spark->phase[axis] * radians_per_turn_unit);
        }
        spark->position[1] += spark->rise;
        spark->rise = SDL_clamp(spark->rise - spark->gravity, 0.01f, 1.0f);
        spark->size -= spark->shrink;
        if (spark->size < 0 || spark->position[1] >= spark->height_limit)
            st04_spawn_spark(fire, spark);
    }
    fire->flame_frame = (fire->flame_frame + 1u) & 127u;
}

static uint16_t st04_billboard_yaw(float x, float z)
{
    /* 0x8C069624 uses 15001 quantized slopes. The 13 values below
     * are the only entries that differ from rounded atan(index/15000). */
    static const uint16_t adjustment[] = {8115, 8674, 9949, 11231, 11638, 11924, 12004,
        13084, 13649, 14027, 14176, 14310, 14343};
    const float small = fminf(fabsf(x), fabsf(z));
    const float large = fmaxf(fabsf(x), fabsf(z));
    if (!large)
        return 0;
    const unsigned index = (unsigned)((small / large) * 15000.0f);
    int yaw = (int)lround(atan(index / 15000.0) * (32768.0 / 3.14159265358979323846));
    for (size_t i = 0; i < SDL_arraysize(adjustment); ++i)
        yaw += index == adjustment[i];
    if (fabsf(x) > fabsf(z))
        yaw = 0x4000 - yaw;
    if (z < 0)
        yaw = x < 0 ? yaw - 0x8000 : 0x8000 - yaw;
    else if (x < 0)
        yaw = -yaw;
    return (uint16_t)yaw;
}

static void st04_fire_billboard(vf3_st04_fire_draw *draw, unsigned slot,
    float size, const float position[3], const float eye[3])
{
    const uint16_t yaw = st04_billboard_yaw(eye[0] - position[0], eye[2] - position[2]);
    vf3_native_matrix_euler_z_y_x(0, yaw, 0, draw->matrix);
    for (size_t i = 0; i < 12; ++i)
        draw->matrix[i] *= size;
    memcpy(draw->matrix + 12, position, 3 * sizeof(float));
    draw->slot = slot;
}

size_t vf3_stage_st04_fire_draws(const vf3_st04_fire *fire, const float eye[3],
    vf3_st04_fire_draw draws[VF3_ST04_SPARK_COUNT + 1])
{
    /* 0x8C084C48 switches among four spark meshes by scale and submits one
     * of the 128 flame models at a fixed point. */
    size_t count = 0;
    for (size_t i = 0; i < VF3_ST04_SPARK_COUNT; ++i) {
        const vf3_st04_spark *spark = &fire->sparks[i];
        if (spark->size <= 0)
            continue;
        unsigned slot = 2;
        if (spark->size >= 0.25f)
            slot = 5;
        else if (spark->size >= 0x1.999998p-3f)
            slot = 3;
        else if (spark->size >= 0x1.333332p-3f)
            slot = 4;
        const float position[] = {spark->position[0], spark->position[1], -spark->position[2]};
        st04_fire_billboard(&draws[count++], slot, spark->size, position, eye);
    }
    const float flame[] = {6.25f, 0x1.cccccap+2f, -0x1.7eb85p+2f};
    st04_fire_billboard(&draws[count++], 6u + fire->flame_frame, 1.0f, flame, eye);
    return count;
}

bool vf3_stage_view_draw_st04(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st04_fire *fire, const float wall_alpha[2])
{
    vf3_st04_fire_draw draws[VF3_ST04_SPARK_COUNT + 1];
    const size_t count = vf3_stage_st04_fire_draws(fire, camera->filter.eye, draws);
    for (size_t i = 0; i < count; ++i)
        if (!draw_stage_slot(renderer, view, camera, draws[i].slot, draws[i].matrix, 1.0f))
            return false;
    return draw_stage_walls(renderer, view, camera, wall_alpha);
}

void vf3_stage_st09_flock_init(vf3_st09_flock *flock)
{
    /* Constructor seed recovered from the 32 yaws at Normal Mode TA 824. */
    *flock = (vf3_st09_flock){.random = 0x69d8bd19u, .scare_radius_sq = 5.0f};
    for (size_t i = 0; i < VF3_ST09_BIRD_COUNT; ++i) {
        vf3_st09_bird *bird = &flock->birds[i];
        bird->yaw = stage_random(&flock->random);
        bird->phase = bird->yaw & 127u;
        bird->perch_side = st09_perches[i].side;
        memcpy(bird->position, st09_perches[i].position, sizeof bird->position);
        bird->velocity[1] = 0.02f;
    }
}

static bool st09_bird_near(const vf3_st09_bird *bird, float x, float z, float radius_sq)
{
    const float dx = x - bird->position[0];
    const float dz = z - bird->position[2];
    return fmaf(dx, dx, dz * dz) <= radius_sq;
}

static void st09_bird_takeoff(vf3_st09_flock *flock, vf3_st09_bird *bird)
{
    bird->flying = true;
    bird->yaw &= 0x7fffu;
    if (bird->perch_side)
        bird->yaw += 0x4000u;
    const float angle = (uint16_t)(bird->yaw + 0x4000u) * radians_per_turn_unit;
    bird->velocity[0] = 0.06f * sinf(angle);
    bird->velocity[2] = -0.06f * cosf(angle);
    bird->wait = ++flock->takeoff_delay + (stage_random(&flock->random) & 31u);
    bird->flight_age = 0;
}

/* Update at 0x8C08984C; the match loop supplies the two actor roots and eye. */
void vf3_stage_st09_flock_step(vf3_st09_flock *flock, const float roots[2][3],
    const float eye[3])
{
    float radius_sq = flock->scare_radius_sq;
    for (size_t i = 0; i < VF3_ST09_BIRD_COUNT; ++i) {
        vf3_st09_bird *bird = &flock->birds[i];
        bird->phase = (bird->phase + 1u) & 127u;
        if (!bird->flying) {
            if (!st09_bird_near(bird, roots[0][0], roots[0][2], radius_sq) &&
                !st09_bird_near(bird, roots[1][0], roots[1][2], radius_sq) &&
                !st09_bird_near(bird, eye[0], -eye[2], radius_sq)) {
                bird->wait = 0;
                continue;
            }
            flock->scare_radius_sq = radius_sq * 1.05f;
            if (bird->call_timer <= 0) {
                bird->call_timer = -1;
                if (flock->calling_birds < 3) {
                    ++flock->calling_birds;
                    bird->call_timer = 10;
                    /* Retail also queues one of four bird calls here. */
                    stage_random(&flock->random);
                }
            }
            st09_bird_takeoff(flock, bird);
        }
        if (bird->wait > 1) {
            --bird->wait;
            continue;
        }
        bird->wait = 0;
        if (bird->call_timer >= 0 && --bird->call_timer < 0)
            --flock->calling_birds;
        for (size_t axis = 0; axis < 3; ++axis)
            bird->position[axis] += bird->velocity[axis];
        ++bird->flight_age;
        if (bird->flight_age == 200) {
            for (size_t axis = 0; axis < 3; ++axis)
                bird->velocity[axis] = -bird->velocity[axis];
            bird->yaw += 0x8000u;
        } else if (bird->flight_age == 400) {
            bird->flying = false;
            bird->velocity[1] = 0.02f;
            flock->takeoff_delay = 0;
            flock->scare_radius_sq = radius_sq = 4.0f;
            bird->flight_age = 0;
        }
    }
}

uint8_t vf3_stage_st09_bird_slot(const vf3_st09_bird *bird)
{
    /* Draw tables at 0x0C0F6B30, 0x0C0F6CA4 and 0x0C0F6CC4. */
    static const uint8_t perched[128] = {
        10,11,12,13,14,15,16,17,17,16,15,14,13,12,11,10,
        45,46,47,48,49,50,51,52,52,51,50,49,48,47,46,45,
        10,11,12,13,14,15,16,45,46,47,48,49,50,51,52,37,
        38,39,40,41,42,43,44,44,43,42,41,40,39,38,37,2,
        3,4,5,6,7,8,9,9,9,9,9,9,9,9,9,9,
        8,7,6,5,4,3,2,37,38,39,40,41,42,43,44,2,
        3,4,5,6,7,8,9,9,9,9,9,9,9,9,9,9,
        9,9,9,9,9,9,9,9,9,9,9,10,10,10,10,10
    };
    static const uint8_t flying[16] = {30,31,32,33,34,35,36,30,30,31,32,33,34,35,36,36};
    static const uint8_t waiting[16] = {18,20,21,23,25,26,27,28,29,18,20,21,23,25,26,27};
    if (!bird->flying)
        return perched[bird->phase];
    return (bird->wait ? waiting : flying)[bird->phase & 15u];
}

bool vf3_stage_view_draw_st09_environment(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st09_flock *flock, const float wall_alpha[2])
{
    if (!draw_stage_walls(renderer, view, camera, wall_alpha))
        return false;
    for (size_t i = 0; i < VF3_ST09_BIRD_COUNT; ++i) {
        const vf3_st09_bird *bird = &flock->birds[i];
        float matrix[16];
        vf3_native_matrix_euler_z_y_x(0, bird->yaw, 0, matrix);
        memcpy(matrix + 12, bird->position, sizeof bird->position);
        if (!draw_stage_slot(renderer, view, camera, vf3_stage_st09_bird_slot(bird), matrix, 1.0f))
            return false;
    }
    return true;
}

static size_t st05_leaf_positions(const vf3_stage_heightmap *terrain, const uint8_t kinds[2],
    vf3_st05_leaf leaves[VF3_ST05_MAX_LEAVES], uint32_t *final_seed)
{
    /* 0x8C0887E8 subtracts the fighter entries of 0x0C0F6088. The leaf
     * constructor at 0x8C0881FA starts with its own seed of one. */
    static const uint16_t allowance[] = {
        90, 140, 90, 70, 165, 40, 140, 40, 100, 140,
        40, 165, 70, 140, 140, 280, 120, 165, 40, 140
    };
    if (kinds[0] >= SDL_arraysize(allowance) || kinds[1] >= SDL_arraysize(allowance))
        return 0;
    const int count = SDL_max(0, VF3_ST05_MAX_LEAVES - allowance[kinds[0]] - allowance[kinds[1]]);
    uint32_t seed = 1;
    for (int i = 0; i < count; ++i) {
        const unsigned random = stage_random(&seed);
        const float x = ((int)(random & 63u) - 31) * 0.1f * 1.5f;
        const float z = ((int)(random >> 6 & 63u) - 31) * 0.1f - 0.7f;
        leaves[i] = (vf3_st05_leaf){
            .position = {x, vf3_stage_height(terrain, x, z), -z},
            .slot = (uint8_t)(32u + (random & 15u)),
            .flags = 2
        };
    }
    if (final_seed)
        *final_seed = seed;
    return count;
}

size_t vf3_stage_st05_leaf_positions(const vf3_stage_heightmap *terrain, const uint8_t kinds[2],
    vf3_st05_leaf leaves[VF3_ST05_MAX_LEAVES])
{
    return st05_leaf_positions(terrain, kinds, leaves, NULL);
}

void vf3_stage_st05_leaf_system_init(vf3_st05_leaf_system *system,
    const vf3_stage_heightmap *terrain, const uint8_t kinds[2])
{
    memset(system, 0, sizeof *system);
    system->count = st05_leaf_positions(terrain, kinds, system->leaves, &system->random);
    system->height_limit = 4.1f;
    system->cooldown = 30;
}

static void st05_leaf_query(vf3_st05_leaf_system *system,
    const float anchors[2][3][3])
{
    const unsigned actor = system->actor_toggle;
    system->actor_toggle ^= 1u;
    system->query_amplitude = 0;

    for (unsigned anchor = 0; anchor < 3; ++anchor) {
        float *previous = system->previous_anchors[actor][anchor];
        const float *current = anchors[actor][anchor];
        const float dx = current[0] - previous[0];
        const float dy = current[1] - previous[1];
        const float dz = current[2] - previous[2];
        const float distance_sq = dx * dx + dz * dz;
        const float distance = sqrtf(distance_sq);

        /* 0x8C088358 stores the current matrix point before querying the
         * previous point, so the saved record advances even when it loses. */
        memcpy(previous, current, sizeof system->previous_anchors[actor][anchor]);

        if (current[1] > system->height_limit + 0.5f ||
            distance_sq <= 1.0e-7f || distance < 0.12f || dy < -0.08f ||
            distance <= system->query_amplitude)
            continue;

        const float scale = distance > 1.0f ? 0.12f / distance : 0.12f;
        system->query_center[0] = current[0] - dx;
        system->query_center[1] = current[1] - dy;
        system->query_center[2] = current[2] - dz;
        system->query_vector[0] = dx * scale;
        system->query_vector[1] = distance;
        system->query_vector[2] = dz * scale;
        system->query_amplitude = distance;
    }
}

static void st05_leaf_settle(vf3_st05_leaf *leaf, const vf3_stage_heightmap *terrain)
{
    if (leaf->flags & 2u)
        return;

    if (leaf->flags & 1u) {
        leaf->velocity[1] = fmaxf(leaf->velocity[1] - 0.002f, -0.006f);
        leaf->position[0] += leaf->velocity[0];
        leaf->position[1] += leaf->velocity[1];
        leaf->position[2] -= leaf->velocity[2];

        const float ground = vf3_stage_height(terrain, leaf->position[0], -leaf->position[2]);
        if (leaf->position[1] > ground) {
            ++leaf->frame;
            if (leaf->frame > 32)
                leaf->frame = 0;
            leaf->spin = (uint16_t)(leaf->spin + (uint16_t)(fabsf(leaf->velocity[1]) * 307200.0f));
            return;
        }

        leaf->flags &= (uint8_t)~1u;
        leaf->velocity[1] = 0;
        leaf->position[1] = ground;
    }

    leaf->velocity[0] *= 0.92f;
    leaf->velocity[2] *= 0.92f;
    if (leaf->frame) {
        if (leaf->frame < 16) {
            --leaf->frame;
        } else if (++leaf->frame > 32) {
            leaf->frame = 0;
        }
        return;
    }

    leaf->slot = (uint8_t)(32u + ((leaf->spin >> 11) & 15u));
    leaf->flags |= 2u;
    leaf->velocity[0] = 0;
    leaf->velocity[2] = 0;
}

void vf3_stage_st05_leaf_system_step(vf3_st05_leaf_system *system,
    const vf3_stage_heightmap *terrain, const float actor_anchors[2][3][3])
{
    st05_leaf_query(system, actor_anchors);
    if (system->cooldown) {
        --system->cooldown;
        return;
    }

    for (size_t i = 0; i < system->count; ++i) {
        vf3_st05_leaf *leaf = &system->leaves[i];
        if (system->query_amplitude) {
            const float dx = leaf->position[0] - system->query_center[0];
            const float dz = leaf->position[2] + system->query_center[2];
            const float distance = sqrtf(dx * dx + dz * dz);
            const float vertical = system->height_limit + 1.0f - leaf->position[1];
            const float radius = 0.5f - distance;
            if (vertical > 0.0f && radius > 0.0f) {
                const float falloff = fmaxf(0.1f, radius);
                const float height = fminf(1.0f, vertical);
                system->random = system->random * UINT32_C(0x41c64e6d) + UINT32_C(0x3039);
                const unsigned random_byte = (system->random >> 16) & 0xffu;
                const float impulse = system->query_amplitude * height *
                    (random_byte * 0.0002f + 0.03f * (2.0f * falloff));
                leaf->velocity[0] = system->query_vector[0] * (2.0f * falloff);
                leaf->velocity[1] = fminf(0.03f, leaf->velocity[1] + impulse);
                leaf->velocity[2] = system->query_vector[2] * (2.0f * falloff);
                leaf->flags = (uint8_t)((leaf->flags | 1u) & (uint8_t)~2u);
            }
        }
        st05_leaf_settle(leaf, terrain);
    }
}

bool vf3_stage_view_draw_st05_leaves(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st05_leaf *leaves, size_t count)
{
    for (size_t i = 0; i < count; ++i) {
        const vf3_st05_leaf *leaf = &leaves[i];
        float matrix[16];
        uint32_t slot = leaf->slot;
        if (leaf->flags & 2u) {
            matrix[0] = matrix[5] = matrix[10] = matrix[15] = 1.0f;
            matrix[1] = matrix[2] = matrix[3] = matrix[4] = 0.0f;
            matrix[6] = matrix[7] = matrix[8] = matrix[9] = matrix[11] = 0.0f;
        } else {
            vf3_native_matrix_euler_z_y_x(0, leaf->spin, 0, matrix);
            matrix[13] += 0.02f;
            /* Retail draws 0xF20 + frame; the file's slots start at 0xF20. */
            slot = leaf->frame;
        }
        matrix[12] = leaf->position[0];
        matrix[13] += leaf->position[1];
        matrix[14] = leaf->position[2];
        if (!draw_stage_slot(renderer, view, camera, slot, matrix, 1.0f))
            return false;
    }
    return true;
}

static void st0f_swimmer_change_motion(vf3_st0f_swimmer *swimmer, uint32_t *seed)
{
    swimmer->motion = swimmer->turn ? swimmer->turn : stage_random(seed) & 7u;
    swimmer->yaw_step = 160;
    swimmer->velocity[0] = swimmer->velocity[2] = 0;
    swimmer->vertical_acceleration = swimmer->motion == 2 ? 0.0009f : 0.0003f;
    if ((swimmer->motion & 1u) && swimmer->motion != 3) {
        const float angle = swimmer->yaw * radians_per_turn_unit;
        swimmer->yaw_step = 0;
        swimmer->velocity[0] = 0.07f * sinf(angle);
        swimmer->velocity[2] = 0.07f * cosf(angle);
        swimmer->vertical_acceleration = -0.0006f;
    }
}

void vf3_stage_st0f_swimmers_init(vf3_st0f_swimmers *swimmers)
{
    /* 0x8C089D4C initializes both swimmers from 0x0C0F6CF8. */
    *swimmers = (vf3_st0f_swimmers){.swimmers = {
        {.position = {20, 2, -10}, .local_x = 5, .phase = 160},
        {.position = {25, 5, -18}, .local_x = 5.5f, .phase = 160}
    }, .random = 1};
    for (size_t i = 0; i < VF3_ST0F_SWIMMER_COUNT; ++i)
        st0f_swimmer_change_motion(&swimmers->swimmers[i], &swimmers->random);
}

static void st0f_swimmer_tilt(vf3_st0f_swimmer *swimmer, float vertical)
{
    /* 0x8C089BEA tests the shifted angles before storing each step. */
    int16_t pitch = swimmer->pitch;
    int16_t roll = swimmer->roll;
    if (vertical < 0) {
        pitch -= 128;
        if (((uint16_t)pitch & 0xf000u) != 0xe000u)
            swimmer->pitch = pitch;
    } else if (pitch + 128 >= 256) {
        swimmer->pitch = pitch + 128;
    }
    if (swimmer->motion == 0 || swimmer->motion == 2 || swimmer->motion == 4) {
        roll -= 32;
        if (((uint16_t)roll & 0xf000u) != 0xd000u)
            swimmer->roll = roll;
    } else if (roll + 32 >= 256) {
        swimmer->roll = roll + 32;
    }
}

void vf3_stage_st0f_swimmers_step(vf3_st0f_swimmers *swimmers)
{
    /* 0x8C089E30 advances the motion and 0x8C089B50 updates the bounds. */
    for (size_t i = 0; i < VF3_ST0F_SWIMMER_COUNT; ++i) {
        vf3_st0f_swimmer *swimmer = &swimmers->swimmers[i];
        const float vertical = swimmer->velocity[1] + swimmer->vertical_acceleration;
        swimmer->yaw += swimmer->yaw_step;
        st0f_swimmer_tilt(swimmer, vertical);
        swimmer->position[0] += swimmer->velocity[0];
        swimmer->position[1] += vertical;
        swimmer->position[2] += swimmer->velocity[2];
        swimmer->turn = 0;
        if (swimmer->position[0] >= 40.0f || swimmer->position[0] <= 10.0f) {
            swimmer->position[0] += swimmer->position[0] >= 40.0f ? -0.02f : 0.02f;
            swimmer->turn = 3;
        }
        if (swimmer->position[2] >= 0 || swimmer->position[2] <= -20.0f) {
            swimmer->position[2] += swimmer->position[2] >= 0 ? -0.02f : 0.02f;
            swimmer->turn = 3;
        }
        if (swimmer->position[1] >= 5.0f) {
            const float velocity = vertical - 0.0006f;
            if (velocity >= -0.07f)
                swimmer->velocity[1] = velocity;
        } else if (swimmer->position[1] <= 3.0f) {
            const float velocity = vertical + 0.002f;
            if (velocity <= 0.03f)
                swimmer->velocity[1] = velocity;
        }
        const unsigned phase = swimmer->phase + 1u;
        if (phase > 63)
            st0f_swimmer_change_motion(swimmer, &swimmers->random);
        swimmer->phase = phase & 63u;
    }
}

uint8_t vf3_stage_st0f_swimmer_pose(const vf3_st0f_swimmer *swimmer, float matrix[16])
{
    static const uint8_t swim[64] = {
        8,9,10,11,12,13,14,15,16,17,18,19,20,21,22,23,
        24,25,27,28,29,30,31,32,33,0,1,2,3,4,5,6,
        7,8,9,11,12,13,14,15,16,17,18,19,20,21,22,23,
        24,25,27,28,29,30,31,32,33,0,1,2,3,4,5,6
    };
    static const uint8_t turn[64] = {
        8,10,12,14,16,18,20,22,24,25,27,29,31,33,1,3,
        5,7,9,12,14,16,18,20,22,24,25,27,29,31,33,1,
        3,5,7,8,10,12,14,16,18,20,22,24,25,27,29,31,
        33,1,3,5,7,9,12,14,16,18,20,22,24,25,27,29
    };
    float rotation[16];
    vf3_native_matrix_euler_z_y_x(0, swimmer->yaw, 0, matrix);
    matrix[12] = swimmer->position[0] + matrix[0] * swimmer->local_x;
    matrix[13] = swimmer->position[1];
    matrix[14] = -swimmer->position[2] + matrix[2] * swimmer->local_x;
    vf3_native_matrix_euler_z_y_x(0, 0, swimmer->pitch, rotation);
    vf3_native_matrix_multiply(matrix, rotation, matrix);
    vf3_native_matrix_euler_z_y_x(swimmer->roll, 0, 0, rotation);
    vf3_native_matrix_multiply(matrix, rotation, matrix);
    const unsigned phase = swimmer->phase & 63u;
    if (swimmer->motion == 0)
        return swim[phase];
    if (swimmer->motion == 2)
        return turn[phase];
    if ((swimmer->motion == 4 || swimmer->motion == 5) &&
        phase >= 22 && phase <= 53)
        return swim[phase - 21];
    return 8;
}

bool vf3_stage_view_draw_st0f_swimmers(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st0f_swimmers *swimmers)
{
    for (size_t i = 0; i < VF3_ST0F_SWIMMER_COUNT; ++i) {
        float matrix[16];
        const uint8_t slot = vf3_stage_st0f_swimmer_pose(&swimmers->swimmers[i], matrix);
        if (!draw_stage_slot(renderer, view, camera, slot, matrix, 1.0f))
            return false;
    }
    return true;
}

static float wall_multiply_toward_zero(float value, float factor)
{
    /* The captured FPSCR.RM is 1. A double holds the exact product of two
     * binary32 inputs; correct a nearest-rounded float if it rounded upward. */
    const double exact = (double)value * (double)factor;
    float result = (float)exact;
    if ((double)result > exact)
        result = nextafterf(result, 0.0f);
    return result;
}

/* The entries of 0x0C0F70C8 for which 0x0C0F7048 names the two wall slots. */
static const float stage_wall_boundaries[16][2][2] = {
    [0x02] = {{0, -0x1.c0fa04p+2f}, {0, 0x1.315d38p+3f}},
    [0x04] = {{-0x1.afdaa4p+0f, -0x1.791758p+2f}, {0x1.7e3664p+2f, 0x1.5860fep+0f}},
    [0x06] = {{-0x1.5d14e2p-1f, -0x1.77549ep+2f}, {0x1.98c49ap+2f, 0}},
    [0x08] = {{-0x1.019998p+3f, 0x1.743e96p-11f}, {0x1.019998p+3f, 0x1.743e96p-11f}},
    [0x09] = {{0x1.d365p-4f, -0x1.acccccp+2f}, {0x1.033332p+3f, -0x1p-1f}},
    [0x0c] = {{0x1.933332p+2f, 0}, {-0x1.799998p+2f, 0}},
    [0x0e] = {{0x1.cf7c98p+2f, 0}, {-0x1.cf7c98p+2f, 0}},
};

static bool stage_has_walls(uint8_t stage)
{
    return stage < SDL_arraysize(stage_wall_boundaries) &&
           (stage_wall_boundaries[stage][0][0] != 0 || stage_wall_boundaries[stage][0][1] != 0);
}

void vf3_stage_wall_alpha_step(float alpha[2], uint8_t stage, float camera_x, float camera_z)
{
    if (!stage_has_walls(stage))
        return;
    /* Camera plane test at 0x0C08B168. The 0x0C08B27C/2A6 update moves
     * alpha toward one or the 0.2 threshold. */
    for (unsigned i = 0; i < 2; ++i) {
        const float x = stage_wall_boundaries[stage][i][0];
        const float z = stage_wall_boundaries[stage][i][1];
        const float side = (camera_x - x) * -x + (camera_z + z) * z;
        if (side < 0.0f) {
            if (alpha[i] > 0x1.999998p-3f)
                alpha[i] = wall_multiply_toward_zero(alpha[i], 0x1.999998p-1f);
        } else if (alpha[i] < 0x1.ccccccp-1f) {
            alpha[i] = wall_multiply_toward_zero(alpha[i], 0x1.333332p+0f);
        } else {
            alpha[i] = 1.0f;
        }
    }
}

void vf3_st0c_wall_alpha_step(float alpha[2], float camera_x)
{
    vf3_stage_wall_alpha_step(alpha, 0x0c, camera_x, 0);
}

/* ST0C_E slots 2..33 are 32 frames of one flag pole.  0x0C085C28 draws eight of
 * them: the slot comes from s16[0x0C0F5850 + 2 * counter] (stored here as the
 * ST0C_E slot, index - 3872) and the world position from 0x0C0F5974.  0x0C085C02
 * advances each counter by one per update, modulo 128.  Retail seeds the
 * counters with random numbers; these are the ones of the captured opening, the
 * only solution that matches the draws of TA 277, 1193, 2420 and 3210. */
bool vf3_stage_view_draw_flags(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, uint32_t ta, const float wall_alpha[2])
{
    static const uint8_t frames[128] = {
         2,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15, 16,
        17, 18, 19, 20, 21, 22, 23, 24, 25, 26, 27, 28, 29, 30, 31, 32,
        33,  2,  4,  6,  8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30,
        32,  2,  4,  6,  8, 10, 12, 14, 16, 18, 20, 22, 24, 26, 28, 30,
        32,  3,  5,  7,  9, 11, 13, 15, 17, 19, 21, 23, 25, 27, 29, 31,
        33,  2,  3,  4,  5,  6,  7,  8,  9, 10, 11, 12, 13, 14, 15, 16,
        17, 17, 16, 15, 14, 13, 12, 11, 10,  9,  8,  7,  6,  5,  4,  3,
         2,  3,  5,  7,  9, 11, 13, 15, 17, 19, 21, 23, 25, 27, 29, 31,
    };
    static const struct { uint8_t counter; float position[3]; } flags[8] = {
        { 72, { 38.2f, 26.0f,  -80.4f}}, {  0, { 27.8f, 26.0f,  -87.0f}},
        {  3, {-41.8f, 50.0f, -161.0f}}, {109, { 34.3f, 52.1f, -193.4f}},
        { 77, { 28.5f, 52.1f, -198.4f}}, {125, { -4.2f, 10.8f,  -32.3f}},
        {100, { -6.5f, 10.5f,   43.2f}}, {125, {  6.5f, 10.5f,   30.2f}},
    };
    if (!renderer || !view || !view->vertices || !view->vertex_depth || !camera)
        return false;
    /* The two side walls (table 0x0C0F7048, stage 0x0C: indices 3872, 3873). */
    if (!draw_stage_walls(renderer, view, camera, wall_alpha))
        return false;
    for (size_t flag = 0; flag < SDL_arraysize(flags); ++flag) {
        const uint32_t slot = frames[(flags[flag].counter + ta - 277u) & 127u];
        const float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0,
            flags[flag].position[0], flags[flag].position[1], flags[flag].position[2], 1};
        if (!draw_stage_slot(renderer, view, camera, slot, matrix, 1.0f))
            return false;
    }
    return true;
}

static void draw_stage_background(SDL_Renderer *renderer, vf3_fighter_view *view,
    vf3_stage_camera camera, uint32_t first_slot)
{
    if (!renderer || !view || !view->vertices || !view->vertex_depth ||
        !view->scene.vertex_count)
        return;
    for (uint32_t i = 0; i < view->scene.vertex_count; ++i)
        project_stage_vertex(view, i, &camera, NULL);
    /* Render the raised arena over scenery that extends beneath it. */
    for (uint32_t i = 0; i < view->scene.mesh_count; ++i)
        if (view->scene.meshes[i].slot_index >= first_slot && view->scene.meshes[i].slot_index != 0)
            (void)draw_stage_mesh(renderer, view, &view->scene.meshes[i], 1.0f);
}

void vf3_stage_view_draw(SDL_Renderer *renderer, vf3_fighter_view *view,
                         vf3_stage_camera camera)
{
    if (!renderer || !view || !view->vertices || !view->vertex_depth || !view->scene.vertex_count)
        return;
    draw_stage_background(renderer, view, camera, 1);
    for (uint32_t i = 0; i < view->scene.mesh_count; ++i)
        if (view->scene.meshes[i].slot_index == 0)
            (void)draw_stage_mesh(renderer, view, &view->scene.meshes[i], 1.0f);
}

/* 0x8C088B44 submits a frame and a glass pose per panel. */
static const struct {
    unsigned slot;
    float x, z;
} panels[] = {
        { 2, -0x1.4cccccp+3f, -0x1.5b17fcp+1f},
        { 0, -0x1.4cccccp+2f, -0x1.5b17fcp+1f},
        { 0,  0,              -0x1.5b17fcp+1f},
        { 0,  0x1.4cccccp+2f, -0x1.5b17fcp+1f},
        {12,  0x1.4cccccp+3f, -0x1.5b17fcp+1f},
        { 4, -0x1.f33332p+2f,  0x1.caaa38p+0f},
        { 0, -0x1.4cccccp+1f,  0x1.caaa38p+0f},
        { 0,  0x1.4cccccp+1f,  0x1.caaa38p+0f},
        {10,  0x1.f33332p+2f,  0x1.caaa38p+0f},
        { 4, -0x1.4cccccp+2f,  0x1.92e11cp+2f},
        { 0,  0,               0x1.92e11cp+2f},
        {10,  0x1.4cccccp+2f,  0x1.92e11cp+2f},
        { 6, -0x1.4cccccp+1f,  0x1.598bd2p+3f},
        { 8,  0x1.4cccccp+1f,  0x1.598bd2p+3f},
};

enum { ST07_FIRST_GLASS_SLOT = 14 };

void vf3_stage_st07_glass_step(vf3_st07_glass *glass, const float (*impacts)[2], size_t count)
{
    for (size_t i = 0; i < SDL_arraysize(panels); ++i) {
        uint8_t age = glass->age[i];
        if (!age) {
            for (size_t actor = 0; actor < count; ++actor) {
                const float dx = impacts[actor][0] - panels[i].x;
                const float dz = impacts[actor][1] - panels[i].z;
                if (fmaf(dz, dz, dx * dx) <= 0.5f) {
                    age = 1;
                    break;
                }
            }
        } else if (age < VF3_ST07_LAST_GLASS_AGE) {
            ++age;
        }
        glass->age[i] = age;
    }
}

bool vf3_stage_view_draw_st07_glass(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st07_glass *glass)
{
    for (size_t i = 0; i < SDL_arraysize(panels); ++i) {
        const unsigned age = glass->age[i];
        const unsigned frame_slot = panels[i].slot + (age == VF3_ST07_LAST_GLASS_AGE);
        const float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0,
                                  panels[i].x, 0x1.40ccccp+3f, panels[i].z, 1};
        if (!draw_stage_slot(renderer, view, camera, frame_slot, matrix, 1.0f) ||
            !draw_stage_slot(renderer, view, camera, ST07_FIRST_GLASS_SLOT + age, matrix, 1.0f))
            return false;
    }
    return true;
}

bool vf3_stage_view_draw_st0d_floor(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera)
{
    /* 0x8C0C7FB6 selects one section from the camera's yaw and translates
     * the terrain grid in 20-unit steps. Its camera Z is already mirrored. */
    const unsigned slot = ((uint16_t)(camera->filter.yaw + 0x2000) >> 14) & 3u;
    const int x = (int)camera->filter.eye[0];
    const int z = (int)camera->filter.eye[2];
    const float matrix[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0,
        (float)((x + (x > 0 ? 10 : -10)) / 20 * 20), 0,
        (float)(-(z + (z > 0 ? 10 : -10)) / 20 * 20), 1};
    return draw_stage_slot(renderer, view, camera, slot, matrix, 1.0f);
}

/* 0x0C0F55C4 supplies velocity, wrap limits and the age mask.
 * The pointers at 0x0C0F5554 and 0x0C0F558C select the two pose banks. */
static const struct {
    float dx, dz, min_x, min_z, reset_x, reset_z;
    uint16_t mask;
    bool alternate_bank;
} st0d_sand_regions[VF3_ST0D_SAND_COUNT] = {
    {-0x1.333332p-4f, 0,              -30, -30,  30,  37,  63, false},
    {-0x1.333332p-4f, 0,              -30, -30,   0,  37, 127, false},
    {-0x1.999998p-5f, -0x1.999998p-5f, 18,  15,  24,  18, 127, true},
    {-0x1.999998p-5f, -0x1.999998p-5f,  3,  17,   9,  19,  63, true},
    {-0x1.999998p-5f, -0x1.999998p-5f,-10,  15,  -4,  18, 127, true},
    {-0x1.999998p-5f, -0x1.999998p-5f,-24,  14, -18,  18,  63, true},
    {-0x1.333332p-4f, 0,              -30, -30,   0,   0, 127, false},
    {-0x1.333332p-4f, 0,                0, -30,  30,   0,  63, false},
    {-0x1.999998p-5f, -0x1.999998p-5f, 18, -23,  24, -19, 127, true},
    {-0x1.999998p-5f, -0x1.999998p-5f,  3, -26,   9, -17,  63, true},
    {-0x1.999998p-5f, -0x1.999998p-5f,-10, -23,  -4, -18, 127, true},
    {-0x1.999998p-5f, -0x1.999998p-5f,-24, -26, -18, -17,  63, true},
    {-0x1.999998p-5f, 0,              -30, -30,   0, -42,  63, false},
};

static int16_t st0d_cloud_slot(const vf3_st0d_cloud *cloud, bool alternate_bank)
{
    const unsigned age = cloud->age;
    if (age == 0 || age == 64)
        return -1;
    if (!alternate_bank)
        return age == 63 ? -1 : (int16_t)(127 + age - (age > 64 ? 2 : 0));
    if (!cloud->initial_bank)
        return age < 64 ? (int16_t)(252 + age) : -1;
    return age == 65 ? -1 : (int16_t)(189 + age - (age > 65 ? 2 : 0));
}

void vf3_stage_st0d_sand_init(vf3_st0d_sand *sand, uint32_t seed)
{
    /* 0x8C08538C seeds the ages and starts each record at its wrap point. */
    for (size_t i = 0; i < VF3_ST0D_SAND_COUNT; ++i)
        sand->clouds[i] = (vf3_st0d_cloud){
            .x = st0d_sand_regions[i].reset_x, .z = st0d_sand_regions[i].reset_z,
            .age = stage_random(&seed), .slot = -1,
            .initial_bank = st0d_sand_regions[i].alternate_bank
        };
}

void vf3_stage_st0d_sand_step(vf3_st0d_sand *sand, const vf3_camera_filter *camera,
    bool hold_inactive)
{
    const int rounding = fegetround();
    fesetround(FE_TOWARDZERO);
    /* 0x8C0853E6 moves once per stage tick and advances poses on alternate ticks. */
    for (size_t i = 0; i < VF3_ST0D_SAND_COUNT; ++i) {
        vf3_st0d_cloud *cloud = &sand->clouds[i];
        const bool inactive = cloud->age == 0;
        if (inactive && hold_inactive) {
            cloud->slot = -1;
            continue;
        }
        cloud->x += st0d_sand_regions[i].dx;
        cloud->z += st0d_sand_regions[i].dz;
        if (cloud->x <= st0d_sand_regions[i].min_x)
            cloud->x = inactive ? st0d_sand_regions[i].reset_x : cloud->x - st0d_sand_regions[i].dx;
        if (cloud->z <= st0d_sand_regions[i].min_z)
            cloud->z = inactive ? st0d_sand_regions[i].reset_z : cloud->z - st0d_sand_regions[i].dz;
        cloud->yaw = (uint16_t)(camera->yaw + 0x4000);
        ++cloud->ticks;
        cloud->age = (cloud->age + (cloud->ticks & 1u)) & st0d_sand_regions[i].mask;
        const float dx = camera->eye[0] - cloud->x;
        const float dz = camera->eye[2] - cloud->z;
        const float distance_squared = fmaf(dx, dx, dz * dz);
        /* The signed camera angle compared against +0x8000 always takes
         * the 0x0C0F5554 table on reactivation. */
        if (inactive)
            cloud->initial_bank = false;
        if (inactive ? distance_squared <= 100.0f : (cloud->age >= 62 && distance_squared >= 100.0f))
            cloud->age = 0;
        cloud->slot = st0d_cloud_slot(cloud, st0d_sand_regions[i].alternate_bank);
    }
    fesetround(rounding);
}

bool vf3_stage_st0d_cloud_matrix(const vf3_st0d_cloud *cloud,
    const vf3_stage_heightmap *terrain, float matrix[16])
{
    if (cloud->slot < 0)
        return false;
    vf3_native_matrix_euler_z_y_x(0, cloud->yaw, 0, matrix);
    matrix[12] = cloud->x;
    matrix[13] = vf3_stage_height(terrain, cloud->x, cloud->z);
    matrix[14] = -cloud->z;
    return true;
}

bool vf3_stage_view_draw_st0d_sand(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_stage_heightmap *terrain, const vf3_st0d_sand *sand)
{
    float matrix[16];
    for (size_t i = 0; i < VF3_ST0D_SAND_COUNT; ++i) {
        const vf3_st0d_cloud *cloud = &sand->clouds[i];
        if (vf3_stage_st0d_cloud_matrix(cloud, terrain, matrix) &&
            !draw_stage_slot(renderer, view, camera, (uint16_t)cloud->slot, matrix, 1.0f))
            return false;
    }
    return true;
}

static float st0d_cli_float(const uint8_t *data)
{
    const uint32_t bits = heightmap_word(data);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static unsigned st0d_edge_winding(float x, float z, const float a[3], const float b[3])
{
    const float cross = (a[2] - z) * (b[0] - a[0]) - (a[0] - x) * (b[2] - a[2]);
    return cross > 0 ? 2u : cross < 0 ? 4u : 0;
}

/* The effects probe 0x8C06938C uses the CLI shape list and its surface
 * flags. The separate height grid is used for the larger sand clouds. */
static float st0d_dust_ground(const vf3_stage_heightmap *terrain, float x, float z,
    bool *alternate)
{
    *alternate = false;
    x = vf3_native_terrain_axis(13, x);
    z = vf3_native_terrain_axis(13, -z);
    const uint8_t *cli = terrain->cli;
    const size_t length = terrain->cli_size;
    if (!cli || length < 24 + 32 * 32 * 4 ||
        !(x > -14 && x < 14 && z > -14 && z < 14))
        return 0;
    const unsigned cell = (unsigned)(x + 16.0f) + 32u * (unsigned)(z + 16.0f);
    const uint32_t offset = heightmap_word(cli + 24 + cell * 4);
    for (size_t node = offset; node < length && length - node >= 8; node += 8) {
        const uint32_t node_flags = heightmap_word(cli + node);
        if (node_flags == UINT32_MAX)
            break;
        const uint32_t shape = heightmap_word(cli + node + 4);
        if (shape > length - 32)
            break;
        const uint8_t *record = cli + shape;
        const uint32_t flags = heightmap_word(record);
        float points[4][3];
        const unsigned count = node_flags & 1u || flags & 1u ? 3 : 4;
        for (unsigned i = 0; i < count; ++i) {
            const uint32_t vertex = heightmap_word(record + 4 + 4 * i);
            if (vertex > length - 12)
                return 0;
            for (unsigned axis = 0; axis < 3; ++axis)
                points[i][axis] = st0d_cli_float(cli + vertex + 4 * axis);
        }
        unsigned second = 1;
        unsigned third = 2;
        if (!(node_flags & 1u)) {
            if (st0d_cli_float(record + 24) == 0)
                continue;
            const unsigned first_edges = st0d_edge_winding(x, z, points[0], points[1]) |
                st0d_edge_winding(x, z, points[1], points[2]);
            const unsigned first = first_edges | st0d_edge_winding(x, z, points[2], points[0]);
            if (first == 0 || first == 6) {
                if (count == 3)
                    continue;
                const unsigned quad = first_edges | st0d_edge_winding(x, z, points[2], points[3]) |
                    st0d_edge_winding(x, z, points[3], points[0]);
                if (quad == 0 || quad == 6)
                    continue;
                second = 2;
                third = 3;
            }
        }
        const float *p = points[0];
        float a[3], b[3];
        for (unsigned axis = 0; axis < 3; ++axis) {
            a[axis] = points[second][axis] - p[axis];
            b[axis] = points[third][axis] - p[axis];
        }
        const float nx = a[2] * b[1] - a[1] * b[2];
        const float ny = a[0] * b[2] - a[2] * b[0];
        const float nz = a[1] * b[0] - a[0] * b[1];
        *alternate = (flags & 0x1000u) != 0;
        const float plane = fmaf(nz, p[2], fmaf(nx, p[0], ny * p[1]));
        return fmaf(nz, z, nx * x - plane) / -ny;
    }
    return 0;
}

void vf3_stage_st0d_dust_init(vf3_st0d_dust *dust, const uint8_t kinds[2])
{
    static const uint8_t allowance[] = {
        100, 100, 120, 100, 115, 100, 120, 100, 100, 100, 100, 120, 120,
        100, 100, 120, 100, 115, 100, 120, 100, 100, 100, 100, 120, 120
    };
    int capacity = VF3_ST0D_DUST_CAPACITY;
    for (unsigned i = 0; i < 2; ++i)
        capacity -= kinds[i] < sizeof allowance ? allowance[kinds[i]] : 100;
    *dust = (vf3_st0d_dust){.capacity = (uint16_t)capacity, .delay = 50, .random = 1};
}

static vf3_st0d_dust_particle *st0d_free_dust(vf3_st0d_dust *dust)
{
    for (unsigned i = 0; i < dust->capacity; ++i)
        if (!dust->particles[i].flags)
            return &dust->particles[i];
    return NULL;
}

static void st0d_dust_trail(vf3_st0d_dust *dust, const vf3_stage_heightmap *terrain,
    float last[3], const float joint[3])
{
    const float strength = fmaf(0x1.999998p-4f, stage_random(&dust->random) & 31u, 2.5f);
    for (unsigned i = 0; i < 20; ++i) {
        const float dx = joint[0] - last[0], dz = joint[2] - last[2];
        const float distance_sq = fmaf(dx, dx, dz * dz);
        if (distance_sq < 0x1.47ae1p-9f)
            return;
        const float advance = 0x1.999998p-5f / sqrtf(distance_sq);
        last[0] = fmaf(advance, dx, last[0]);
        last[1] = fmaf(advance, joint[1] - last[1], last[1]);
        last[2] = fmaf(advance, dz, last[2]);
        bool alternate;
        const float ground = st0d_dust_ground(terrain, last[0], last[2], &alternate);
        const float clearance = last[1] - ground;
        float life = strength;
        if (clearance > 0) {
            const float loss = clearance * 10.0f;
            if (loss >= 1.0f)
                continue;
            life *= 1.0f - loss;
        }
        vf3_st0d_dust_particle *particle = st0d_free_dust(dust);
        if (!particle)
            return;
        *particle = (vf3_st0d_dust_particle){
            {last[0], ground, last[2]}, life, alternate ? 3 : 1
        };
    }
}

static void st0d_dust_burst(vf3_st0d_dust *dust, const vf3_stage_heightmap *terrain,
    const float joint[3])
{
    for (unsigned i = 0; i < 8; ++i) {
        vf3_st0d_dust_particle *particle = st0d_free_dust(dust);
        if (!particle)
            return;
        const unsigned bits = stage_random(&dust->random);
        const float x = fmaf((int)(bits & 31u) - 15, 0x1.47ae14p-7f, joint[0]);
        const float z = -fmaf((int)((bits >> 6) & 31u) - 15, 0x1.47ae14p-7f, -joint[2]);
        bool alternate;
        const float ground = st0d_dust_ground(terrain, x, z, &alternate);
        const float life = fmaf(0x1.999998p-4f, (bits >> 8) & 31u, 4.0f);
        *particle = (vf3_st0d_dust_particle){{x, ground, z}, life, alternate ? 3 : 1};
    }
}

void vf3_stage_st0d_dust_step(vf3_st0d_dust *dust, const vf3_stage_heightmap *terrain,
    const float joints[2][3][3])
{
    const int rounding = fegetround();
    fesetround(FE_TOWARDZERO);
    if (dust->delay)
        --dust->delay;
    /* 0x8C08604C samples each fighter's two shoes and attachment 11. */
    for (unsigned i = 0; i < 2; ++i) {
        vf3_st0d_dust_actor *actor = &dust->actors[i];
        for (unsigned shoe = 0; shoe < 2; ++shoe) {
            float last[3], joint[3];
            memcpy(last, actor->shoes[shoe], sizeof last);
            memcpy(joint, joints[i][shoe], sizeof joint);
            joint[1] -= 0x1.999998p-3f;
            memcpy(actor->shoes[shoe], joint, sizeof joint);
            if (!dust->delay)
                st0d_dust_trail(dust, terrain, last, joint);
        }
        const float *joint = joints[i][2];
        bool alternate;
        const float ground = st0d_dust_ground(terrain, joint[0], joint[2], &alternate);
        const bool above = joint[1] - 0x1.999998p-3f > ground;
        if (actor->above_ground && !above)
            st0d_dust_burst(dust, terrain, joint);
        actor->above_ground = above;
    }
    for (unsigned i = 0; i < dust->capacity; ++i) {
        vf3_st0d_dust_particle *particle = &dust->particles[i];
        if (!(particle->flags & 1u))
            continue;
        particle->life -= 0x1.26e978p-5f;
        if (particle->life <= 0) {
            particle->life = 0;
            particle->flags = 0;
        }
    }
    fesetround(rounding);
}

uint16_t vf3_stage_st0d_dust_slot(const vf3_st0d_dust_particle *particle)
{
    /* Both 32-model banks at 0x0C0F59D8 are indexed in reverse order. */
    const int phase = (int)(particle->life * 10.0f);
    const int index = phase < 0 ? 0 : phase > 31 ? 31 : phase;
    return (uint16_t)(95 - index + ((particle->flags & 2u) ? 32 : 0));
}

bool vf3_stage_view_draw_st0d_dust(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st0d_dust *dust)
{
    float matrix[16];
    vf3_native_matrix_euler_z_y_x(0, 0, 0, matrix);
    for (unsigned i = 0; i < dust->capacity; ++i) {
        const vf3_st0d_dust_particle *particle = &dust->particles[i];
        if (!(particle->flags & 1u))
            continue;
        memcpy(matrix + 12, particle->position, sizeof particle->position);
        if (!draw_stage_slot(renderer, view, camera, vf3_stage_st0d_dust_slot(particle), matrix, 1.0f))
            return false;
    }
    return true;
}

void vf3_stage_st06_water_slots(uint64_t tick, uint32_t slots[2])
{
    /* The draw callback at 0x8C0893C0 increments its counter before drawing
     * one mesh from each of the two water banks. */
    slots[0] = 0xf62u - 0xf20u + ((tick + 1u) & 63u);
    slots[1] = 0xfa2u - 0xf20u + ((tick + 1u) & 127u);
}

static const struct {
    float origin[3], x_speed, z_speed, spread;
    uint8_t life, first_slot;
} st06_emitters[VF3_ST06_EMITTERS] = {
    /* 0x0C0F63A8, 0x0C0F6440 and the records at 0x0C0F6468. */
    {{-0x1.733332p+2f, 0x1.8147aep+2f, 0x1.1947aep+4f}, -0x1.0624dcp-9f, -0x1.0624dcp-6f, 0, 42, 2},
    {{ 0x1.f33332p+0f, 0x1.d1eb84p+2f, 0x1.9a8f5cp+4f},  0x1.89374ap-9f, -0x1.0624dcp-6f, 0, 36, 26},
    {{-0x1.199998p+2f, 0x1.600000p+1f, 0x1.85c28ep+2f}, -0x1.89374ap-8f, -0x1.0624dcp-7f, 0x1.cac082p-9f, 24, 22},
    {{-0x1.23d70ap+0f, 0x1.600000p+1f, 0x1.899998p+2f}, 0, -0x1.0624dcp-7f, 0, 24, 14},
    {{ 0x1.1d70a2p+1f, 0x1.628f5cp+1f, 0x1.833332p+2f},  0x1.0624dcp-9f, -0x1.0624dcp-7f, 0x1.89374ap-10f, 24, 18},
};

static const struct {
    uint16_t initial_angle, step;
    float amplitude;
} st06_drift[10] = {
    {0, 256, 0x1.89374ap-9f}, {8192, 288, 0x1.d7dbf2p-9f},
    {12288, 304, 0x1.13404cp-8f}, {16384, 320, 0x1.3a92a2p-8f},
    {20480, 336, 0x1.3a92a2p-8f}, {24576, 352, 0x1.61e4f6p-8f},
    {32768, 384, 0x1.61e4f6p-8f}, {40960, 416, 0x1.89374ap-8f},
    {49152, 448, 0x1.eb851cp-8f}, {57344, 480, 0x1.26e976p-7f},
};

static void st06_update_splashes(vf3_st06_spray *spray)
{
    static const uint8_t far_frame_ticks[] = {7, 15, 12, 1};
    static const uint8_t near_frame_ticks[] = {5, 5, 5, 1};
    /* 0x8C089270 updates each list and inserts new particles at its head. */
    for (unsigned group = VF3_ST06_EMITTERS; group-- > 0;) {
        vf3_st06_emitter *emitter = &spray->emitters[group];
        const bool far = group < 2;
        if (emitter->wait == 0) {
            const uint16_t random = stage_random(&spray->random);
            emitter->wait = random & 127u;
            emitter->angle_step = random & 0x300u;
        } else {
            --emitter->wait;
        }
        emitter->angle += emitter->angle_step;
        size_t kept = 0;
        for (size_t i = 0; i < emitter->count; ++i) {
            vf3_st06_splash particle = emitter->particles[i];
            if (--particle.life == 0)
                continue;
            if (particle.frame_wait != UINT8_MAX && --particle.frame_wait == 0) {
                const unsigned last = particle.long_spray ? 7 : 3;
                if (particle.frame < last) {
                    ++particle.frame;
                    if (particle.long_spray)
                        particle.frame_wait = particle.frame == last ? 1 : 20;
                    else
                        particle.frame_wait = (far ? far_frame_ticks : near_frame_ticks)[particle.frame];
                } else {
                    particle.frame_wait = UINT8_MAX;
                }
            }
            particle.position[0] += particle.velocity[0];
            particle.position[2] += particle.velocity[2];
            if (!particle.long_spray) {
                const float decel = 0x1.3a92a2p-13f;
                particle.velocity[0] += particle.velocity[0] < 0 ? decel : -decel;
                particle.velocity[2] += particle.velocity[2] < 0 ? decel : -decel;
                particle.position[1] += particle.velocity[1];
                const float gravity = 0x1.0624dcp-9f;
                particle.velocity[1] -= gravity;
                if (particle.velocity[1] <= -0x1.999998p-4f)
                    particle.velocity[1] += gravity;
            }
            emitter->particles[kept++] = particle;
        }
        emitter->count = (uint16_t)kept;
        const bool long_spray = !far && ++emitter->burst_age >= 26;
        if (long_spray)
            emitter->burst_age = 0;
        const bool splash = emitter->spawn_age == 6;
        emitter->spawn_age = splash ? 0 : emitter->spawn_age + 1;
        /* The long spray is inserted first, so a splash spawned in the same
         * update is drawn before it. This also preserves the retail RNG order. */
        for (unsigned kind = 0; kind < 2; ++kind) {
            if (!(kind == 0 ? long_spray : splash) || emitter->count == VF3_ST06_SPLASH_POOL)
                continue;
            vf3_st06_splash particle = {
                .life = st06_emitters[group].life,
                .frame_wait = (far ? far_frame_ticks : near_frame_ticks)[0],
                .velocity = {st06_emitters[group].x_speed, 0, st06_emitters[group].z_speed}
            };
            memcpy(particle.position, st06_emitters[group].origin, sizeof particle.position);
            const unsigned jitter = stage_random(&spray->random) & 7u;
            if (kind == 0) {
                particle.long_spray = true;
                particle.life = 144;
                particle.frame_wait = 20;
                particle.position[1] = 0x1.f5c28ep+0f;
                const float variation = jitter * 0x1.a36e2ep-12f;
                particle.velocity[0] = st06_emitters[group].spread +
                    (jitter & 1u ? -variation : variation);
                particle.velocity[2] = -0x1.eb851ep-7f;
            } else {
                const float turns = emitter->angle * (0x1.921fb54442d18p-14f);
                particle.position[0] = fmaf((float)jitter, 0x1.47ae14p-7f, particle.position[0]);
                particle.velocity[0] *= 0x1.47ae14p-7f;
                particle.velocity[2] += sinf(turns) * 0x1.0624dcp-9f;
                particle.position[2] += particle.velocity[2];
            }
            memmove(emitter->particles + 1, emitter->particles,
                    emitter->count * sizeof particle);
            emitter->particles[0] = particle;
            ++emitter->count;
        }
    }
}

/* 0x8C09553C rotates on the horizontal plane, in guest Z coordinates. */
static void st06_rotate(uint16_t yaw, float x, float z, float out[2])
{
    const float radians = yaw * 0x1.921fb54442d18p-14f;
    const float sine = sinf(radians);
    const float cosine = cosf(radians);
    out[0] = fmaf(z, sine, x * cosine);
    out[1] = z * cosine - x * sine;
}

static void st06_spawn_droplet(vf3_st06_spray *spray, vf3_st06_droplet *drop,
    const float center[3], uint16_t yaw)
{
    drop->drift = spray->next_drift;
    spray->next_drift = (spray->next_drift + 1u) % 10u;
    const unsigned bits = stage_random(&spray->random);
    float offset[2];
    st06_rotate(yaw, (float)((bits << 8) & 0x3f00u) / 2048.0f,
                (float)((bits >> 1) & 0x3f00u) / 2048.0f, offset);
    drop->position[0] = center[0] + offset[0];
    drop->position[1] = center[1] + (float)((bits << 2) & 0x1f00u) / 2048.0f;
    drop->position[2] = center[2] - offset[1];
}

void vf3_stage_st06_spray_init(vf3_st06_spray *spray, const uint8_t kinds[2], uint16_t yaw)
{
    /* 0x8C08A934 takes each fighter's allowance from 0x0C0F6F88.
     * The standalone scene has its own stream in place of the guest's RNG. */
    static const uint16_t allowance[] = {
        400, 550, 400, 300, 700, 350, 500, 350, 350, 900, 350, 700, 500,
        500, 550, 600, 500, 700, 350, 500, 350, 500, 900, 350, 700, 700
    };
    *spray = (vf3_st06_spray){.random = 1};
    for (unsigned i = 0; i < 10; ++i)
        spray->drift_angle[i] = st06_drift[i].initial_angle;
    int count = VF3_ST06_DROPLETS;
    for (unsigned i = 0; i < 2; ++i)
        count -= kinds[i] < sizeof allowance / sizeof allowance[0] ? allowance[kinds[i]] : 500;
    spray->droplet_count = count > 0 ? (uint16_t)count : 0;
    const int rounding = fegetround();
    fesetround(FE_TOWARDZERO);
    const uint16_t facing = yaw + 0x8000u;
    float offset[2];
    st06_rotate(facing, -3.5f, 3.0f, offset);
    const float center[] = {offset[0], 0, 5.0f - offset[1]};
    for (unsigned i = 0; i < VF3_ST06_DROPLETS; ++i)
        st06_spawn_droplet(spray, &spray->droplets[i], center, facing);
    for (unsigned i = 0; i < 60; ++i)
        st06_update_splashes(spray);
    fesetround(rounding);
}

void vf3_stage_st06_spray_step(vf3_st06_spray *spray, const float eye[3],
    uint16_t yaw, const float wind[2])
{
    const int rounding = fegetround();
    fesetround(FE_TOWARDZERO);
    /* 0x8C08A9F6 moves droplets and re-emits them near the camera at y <= 2. */
    float drift[10][2];
    for (unsigned i = 0; i < 10; ++i) {
        spray->drift_angle[i] += st06_drift[i].step;
        const float radians = spray->drift_angle[i] * 0x1.921fb54442d18p-14f;
        drift[i][0] = sinf(radians) * st06_drift[i].amplitude;
        drift[i][1] = cosf(radians) * st06_drift[i].amplitude;
    }
    const uint16_t facing = yaw + 0x8000u;
    float offset[2];
    st06_rotate(facing, -3.5f, 2.0f, offset);
    const float center[] = {eye[0] + offset[0], eye[1], eye[2] - offset[1]};
    for (unsigned i = 0; i < spray->droplet_count; ++i) {
        vf3_st06_droplet *drop = &spray->droplets[i];
        const float height = drop->position[1] - 0x1.47ae14p-7f;
        if (height > 2.0f) {
            drop->position[0] = (drop->position[0] + drift[drop->drift][0]) + 0x1.eb851ep-7f * wind[0];
            drop->position[1] = height;
            drop->position[2] = (drop->position[2] + drift[drop->drift][1]) - 0x1.eb851ep-7f * wind[1];
        } else {
            st06_spawn_droplet(spray, drop, center, facing);
        }
    }
    st06_update_splashes(spray);
    fesetround(rounding);
}

size_t vf3_stage_st06_spray_draws(const vf3_st06_spray *spray, uint16_t yaw,
    vf3_st06_spray_draw draws[VF3_ST06_DROPLETS + VF3_ST06_EMITTERS * VF3_ST06_SPLASH_POOL])
{
    size_t count = 0;
    const unsigned droplet_slot = 62u + (((uint16_t)(yaw + 0x1000u) >> 13) & 3u);
    for (unsigned i = 0; i < spray->droplet_count; ++i) {
        draws[count].slot = (uint16_t)droplet_slot;
        memcpy(draws[count++].position, spray->droplets[i].position, sizeof draws[0].position);
    }
    for (unsigned group = VF3_ST06_EMITTERS; group-- > 0;) {
        const vf3_st06_emitter *emitter = &spray->emitters[group];
        for (unsigned i = 0; i < emitter->count; ++i) {
            const vf3_st06_splash *particle = &emitter->particles[i];
            draws[count++] = (vf3_st06_spray_draw){
                {particle->position[0], particle->position[1], -particle->position[2]},
                (uint16_t)((particle->long_spray ? 6u : st06_emitters[group].first_slot) + particle->frame)
            };
        }
    }
    return count;
}

bool vf3_stage_view_draw_st06(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_stage_camera *camera, const vf3_st06_spray *spray, uint64_t water_tick,
    const float wall_alpha[2])
{
    vf3_st06_spray_draw draws[VF3_ST06_DROPLETS + VF3_ST06_EMITTERS * VF3_ST06_SPLASH_POOL];
    const size_t count = vf3_stage_st06_spray_draws(spray, (uint16_t)camera->filter.yaw, draws);
    float matrix[16];
    vf3_native_matrix_euler_z_y_x(0, 0, 0, matrix);
    for (size_t i = 0; i < count; ++i) {
        memcpy(matrix + 12, draws[i].position, sizeof draws[i].position);
        if (!draw_stage_slot(renderer, view, camera, draws[i].slot, matrix, 1.0f))
            return false;
    }
    uint32_t slots[2];
    vf3_stage_st06_water_slots(water_tick, slots);
    return draw_stage_slot(renderer, view, camera, slots[0], NULL, 1.0f) &&
           draw_stage_slot(renderer, view, camera, slots[1], NULL, 1.0f) &&
           draw_stage_walls(renderer, view, camera, wall_alpha);
}

bool vf3_stage_view_draw_environment(SDL_Renderer *renderer, vf3_fighter_view *view,
    vf3_stage_camera camera, uint8_t stage, uint64_t tick, const float wall_alpha[2])
{
    if (stage == 1) {
        /* Retail 0x8C08B338 advances its water counter every other callback;
         * a saved mid-stage state confirms the selector tables and one TA
         * boundary. The mapping from this fresh-scene tick to that counter
         * origin remains a preview. */
        const unsigned phase = (unsigned)(tick / 2u % 127u);
        const unsigned repeat = phase < 57 ? 0 : 1 + (phase - 57) / 11;
        const unsigned surface = phase - repeat;
        const unsigned edge = (unsigned)(tick / 2u % 16u);
        static const unsigned horizon[] = {321, 322, 321, 323};
        return draw_stage_slot(renderer, view, &camera, 66 + surface, NULL, 1.0f) &&
               draw_stage_slot(renderer, view, &camera, 186 + surface, NULL, 1.0f) &&
               draw_stage_slot(renderer, view, &camera, horizon[tick / 2u % 4u], NULL, 1.0f) &&
               draw_stage_slot(renderer, view, &camera, 306 + (edge ? edge - 1 : 0), NULL, 1.0f);
    }
    if (stage == 7)
        return vf3_stage_view_draw_st07_glass(renderer, view, &camera, &(vf3_st07_glass){0});
    if (!stage_has_walls(stage)) {
        vf3_stage_view_draw(renderer, view, camera);
        return true;
    }
    /* ST02 slot 2 is drawn at a dynamic position under the scene condition
     * in 0x8C08B128. It has no identity-transform submission. */
    if (stage != 2)
        draw_stage_background(renderer, view, camera, 2);
    return draw_stage_walls(renderer, view, &camera, wall_alpha);
}

void vf3_stage_st0b_water_draws(uint64_t tick, vf3_st0b_water_draw draws[VF3_ST0B_WATER_DRAWS])
{
    /* 0x8C088D06 advances this frame on ticks 1, 4, 7, ... */
    const unsigned phase = (tick / 3u + (tick % 3u != 0)) & 31u;
    const uint16_t roll_phase = (uint16_t)(tick * 0x400u);
    /* The Training constructor checkpoint supplies the initial roll. */
    const uint16_t roll = tick ?
        (uint16_t)(int)(2048.0f * sinf(roll_phase * radians_per_turn_unit)) : 16212u;

    /* Each record at 0x0C0F62E0 selects a window in the height table. */
    static const float heights[] = {
        0x1.61eb84p+1f, 0x1.651eb8p+1f, 0x1.67ef9cp+1f, 0x1.6a7ef8p+1f, 0x1.6cac08p+1f,
        0x1.6e353ep+1f, 0x1.6f7cecp+1f, 0x1.70c49ap+1f, 0x1.70e56p+1f, 0x1.704188p+1f,
        0x1.6f3b64p+1f, 0x1.6d4fdep+1f, 0x1.6b22dp+1f, 0x1.681062p+1f, 0x1.647aep+1f,
        0x1.60c49ap+1f, 0x1.5cccccp+1f, 0x1.58d4fcp+1f, 0x1.55c28ep+1f, 0x1.526e96p+1f,
        0x1.5126e8p+1f, 0x1.4f3b64p+1f, 0x1.4eb85p+1f, 0x1.4ef9dap+1f, 0x1.4fbe76p+1f,
        0x1.50c49ap+1f, 0x1.526e96p+1f, 0x1.545a1cp+1f, 0x1.570a3cp+1f, 0x1.59581p+1f,
        0x1.5c49bap+1f, 0x1.5f5c28p+1f, 0x1.61eb84p+1f, 0x1.651eb8p+1f, 0x1.67ef9cp+1f,
        0x1.6a7ef8p+1f, 0x1.6cac08p+1f, 0x1.6e353ep+1f, 0x1.6f7cecp+1f, 0x1.70c49ap+1f,
        0x1.70e56p+1f, 0x1.704188p+1f, 0x1.6f3b64p+1f, 0x1.6d4fdep+1f, 0x1.6b22dp+1f,
        0x1.681062p+1f, 0x1.647aep+1f, 0x1.60c49ap+1f, 0x1.5cccccp+1f, 0x1.58d4fcp+1f,
        0x1.55c28ep+1f, 0x1.526e96p+1f, 0x1.5126e8p+1f, 0x1.4f3b64p+1f, 0x1.4eb85p+1f,
        0x1.4ef9dap+1f, 0x1.4fbe76p+1f, 0x1.50c49ap+1f, 0x1.526e96p+1f,
    };
    static const struct {
        uint8_t slot, height_offset;
        bool rolls;
        float x, z;
    } props[] = {
        { 9,  0, true ,  0x1.3fd70ap+3f, -0x1.3e6666p+4f},
        {10, 20, true ,  -0x1.8eb85p+2f,  0x1.02147ap+4f},
        {12, 26, false,   0x1.723d7p+3f, -0x1.96147ap+3f},
        {13, 16, false,  0x1.dd70a2p+3f, -0x1.8f5c28p+2f},
        {14, 16, false,  0x1.ea8f5cp+3f,  0x1.dc28f4p-1f},
        {15, 20, false,  0x1.9c28f4p+3f,  0x1.e851eap+2f},
        {16, 27, false,  0x1.1c28f4p+0f,   0x1.ec7aep+3f},
        { 8, 24, false,  0x1.5851eap+1f,   0x1.907aep+4f},
        {11,  0, true ,  0x1.3fd70ap+3f, -0x1.3e6666p+4f},
        {11, 20, true ,  -0x1.8eb85p+2f,  0x1.02147ap+4f},
    };
    size_t draw = 0;
    for (size_t i = 0; i < SDL_arraysize(props); ++i) {
        draws[draw++] = (vf3_st0b_water_draw){
            {props[i].x, heights[props[i].height_offset + phase], props[i].z},
            props[i].slot, props[i].rolls ? roll : 0
        };
    }

    draws[draw++] = (vf3_st0b_water_draw){.slot = 0xf51u - 0xf20u + phase};
    const uint16_t water_slot = 0xf31u - 0xf20u + phase;
    /* 0x8C088C34 places 31 copies around the center tile. The western
     * half is displaced by one tile because the mesh spans X=0..20. */
    static const int last_column[] = {2, 2, 1};
    for (int row = 2; row >= 0; --row) {
        const float north = -20.0f * (row + 1);
        const float south = 20.0f * row;
        for (int col = last_column[row]; col >= 0; --col) {
            const float east = 20.0f * col;
            const float west = -20.0f * (col + 1);
            draws[draw++] = (vf3_st0b_water_draw){{east, 0, north}, water_slot, 0};
            draws[draw++] = (vf3_st0b_water_draw){{west, 0, north}, water_slot, 0};
            if (row || col)
                draws[draw++] = (vf3_st0b_water_draw){{east, 0, south}, water_slot, 0};
            draws[draw++] = (vf3_st0b_water_draw){{west, 0, south}, water_slot, 0};
        }
    }
}

bool vf3_stage_view_draw_platforms(SDL_Renderer *renderer, vf3_fighter_view *view,
    vf3_stage_camera camera, const vf3_st0b_platform platforms[VF3_ST0B_PLATFORM_COUNT],
    uint64_t water_tick)
{
    vf3_st0b_water_draw draws[VF3_ST0B_WATER_DRAWS];
    vf3_stage_st0b_water_draws(water_tick, draws);
    for (size_t i = 0; i < SDL_arraysize(draws); ++i) {
        float matrix[16];
        vf3_native_matrix_euler_z_y_x(draws[i].roll, 0, 0, matrix);
        memcpy(matrix + 12, draws[i].position, sizeof draws[i].position);
        if (!draw_stage_slot(renderer, view, &camera, draws[i].slot, matrix, 1.0f))
            return false;
    }
    for (uint32_t slot = 0; slot < VF3_ST0B_PLATFORM_COUNT; ++slot)
        if (!vf3_stage_view_draw_model(renderer, view, &camera, slot, platforms[slot].matrix))
            return false;
    return true;
}
