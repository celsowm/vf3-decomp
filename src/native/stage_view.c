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
                             int pitch_bias, int *yaw_scroll, int *shift)
{
    /* Camera-to-sprite scroll at 0x8C0C4F16–0x8C0C4FD6. */
    const int lens = camera->lens;
    if (!lens)
        return false;
    *yaw_scroll = (uint16_t)(-camera->yaw - yaw_bias) * 496 /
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
    if (!stage_sky_scroll(camera, -31232, 16, &scroll, &shift))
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

size_t vf3_stage_st0c_sky(const vf3_camera_filter *camera,
                         vf3_stage_sky_sprite sprites[4])
{
    int yaw_scroll, shift;
    if (!stage_sky_scroll(camera, 0, 0, &yaw_scroll, &shift))
        return 0;
    const int rows = shift >= 0 ? shift / 8 : (shift - 7) / 8;

    /* Tile 0x421D at 0x8C11B85E is 992x320, with 8px top and bottom
     * strips. 0x8C07B35C supplies the sprite scales and Y origin.
     * Texture endpoints below are the truncated TA UV halfwords. */
    const float width = 992.0f * 1.29f;
    const float left = -(yaw_scroll % 992) * 1.29f;
    const float top = 8.0f + 1.25f * shift;
    size_t count = 0;
    if (rows >= 0) {
        const int top_rows = rows < 48 ? rows : 48;
        sprites[count++] = (vf3_stage_sky_sprite){
            0.0f, 0.0f, width, (top_rows + 2) * 10.0f,
            0.96875f, 0.99609375f, 0.9921875f
        };
    }
    if (rows + 40 < 48) {
        const int bottom_rows = rows + 40 > 0 ? rows + 40 : 0;
        sprites[count++] = (vf3_stage_sky_sprite){
            0.0f, 8.0f + bottom_rows * 10.0f, width, (49 - bottom_rows) * 10.0f,
            0.96875f, 0.6953125f, 0.6875f
        };
    }
    sprites[count++] = (vf3_stage_sky_sprite){
        left, top, width, 400.0f, 0.96875f, 0.99609375f, 0.6875f
    };
    sprites[count++] = (vf3_stage_sky_sprite){
        left + 991.0f * 1.29f, top, width, 400.0f, 0.96484375f, 0.99609375f, 0.6875f
    };
    return count;
}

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
    position[1] = vf3_stage_height(terrain, x, z);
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
    /* Retail sets the PCW shadow bit only on the floor models of ST0C (slots
     * 0, 1, 3, 6 and 7 in the TA 277, 2418 and 2420 logs). */
    if (view->raster)
        view->raster->receiving = view->shadow_receivers >> (mesh->slot_index & 31u) & 1u &&
                                  mesh->slot_index < 32u;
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
                if (alpha < 1.0f) {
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
                    if (alpha < 1.0f) {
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
    if (view->raster) { /* only ST0C is rasterized: its recovered light */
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

void vf3_st0c_wall_alpha_step(float alpha[2], float camera_x)
{
    /* 0x0c08b168 tests the camera against the two ST0C boundaries from
     * 0x0c0f7188. 0x0c08b27c/2a6 draws with the current alpha first, then
     * moves it toward one or toward the 0.2 threshold. These hex floats are
     * the exact SH-4 constants at 0x0c08b31c..330. */
    const float boundaries[2] = {0x1.933332p+2f, -0x1.799998p+2f};
    for (unsigned i = 0; i < 2; ++i) {
        const float side = (camera_x - boundaries[i]) * -boundaries[i];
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
    static const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    /* The two side walls (table 0x0C0F7048, stage 0x0C: indices 3872, 3873). */
    if (!draw_stage_slot(renderer, view, camera, 0, identity, wall_alpha ? wall_alpha[0] : 1.0f) ||
        !draw_stage_slot(renderer, view, camera, 1, identity, wall_alpha ? wall_alpha[1] : 1.0f))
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

bool vf3_stage_view_draw_platforms(SDL_Renderer *renderer, vf3_fighter_view *view,
    vf3_stage_camera camera, const vf3_st0b_platform platforms[VF3_ST0B_PLATFORM_COUNT])
{
    draw_stage_background(renderer, view, camera, VF3_ST0B_PLATFORM_COUNT);
    for (uint32_t slot = 0; slot < VF3_ST0B_PLATFORM_COUNT; ++slot)
        if (!vf3_stage_view_draw_model(renderer, view, &camera, slot, platforms[slot].matrix))
            return false;
    return true;
}
