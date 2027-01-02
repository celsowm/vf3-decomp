#include "fighter_view_internal.h"
#include "atan_turn.h"
#include "matrix.h"
#include "terrain_wrap.h"

#include "pol.h"
#include "pvr_texture.h"
#include "render/pvr_filter.h"

#include <fenv.h>
#include <limits.h>
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The fighters' light changes with each cut of the opening.  These are the
 * vectors retail wrote to 0x0C2A5F0C from the given TA marker on. */
const float *vf3_opening_key_light(uint32_t ta)
{
    static const struct { uint32_t ta; float light[3]; } cuts[] = {
        { 149, { 0.4662f, -0.005f,  0.8847f}}, { 534, {-0.8946f, -0.005f,  0.4468f}},
        {1030, { 0.6190f, -0.005f, -0.7854f}}, {1355, {-0.9948f, -0.005f, -0.1015f}},
        {1691, {-0.1327f, -0.005f,  0.9911f}}, {2056, { 0.9375f, -0.005f, -0.3481f}},
        {2402, {-0.7135f, -0.005f, -0.7006f}}, {2687, {-0.4729f, -0.005f,  0.8811f}},
        {3448, {-0.9348f, -0.005f, -0.3551f}}, {3814, { 0.5780f, -0.005f, -0.8160f}},
        {4149, { 0.6113f, -0.005f,  0.7914f}},
    };
    size_t cut = 0;
    while (cut + 1 < SDL_arraysize(cuts) && ta >= cuts[cut + 1].ta)
        ++cut;
    return cuts[cut].light;
}

bool vf3_save_preview_png(SDL_Surface *surface, const char *path)
{
    if (!surface || !path)
        return SDL_SetError("surface and capture path are required");
    const char *extension = strrchr(path, '.');
    if (!extension || SDL_strcasecmp(extension, ".png"))
        return SDL_SetError("capture output must end with .png");
    return SDL_SavePNG(surface, path);
}

void vf3_fighter_view_free(vf3_fighter_view *view)
{
    if (!view)
        return;
    if (view->textures) {
        for (uint32_t i = 0; i < view->texture_count; ++i)
            if (view->textures[i])
                SDL_DestroyTexture(view->textures[i]);
    }
    free(view->textures);
    if (view->cpu_textures)
        for (uint32_t i = 0; i < view->texture_count; ++i)
            free(view->cpu_textures[i].pixels);
    free(view->cpu_textures);
    free(view->vertex_depth);
    free(view->vertices);
    free(view->indices);
    free(view->depth_order);
    pol_scene_free(&view->scene);
    memset(view, 0, sizeof *view);
}

int vf3_fighter_view_init_linked(SDL_Renderer *renderer,
                          const void *pol_data, uint32_t pol_size,
                          const void *tex_data, size_t tex_size,
                          vf3_fighter_raster *raster, const PolLinkNode *nodes,
                          uint32_t node_count,
                          vf3_fighter_view *out)
{
    PolHeader header;
    PolTextureDesc *descs = NULL;
    bool *texture_used = NULL;
    uint32_t desc_count = 0;
    vf3_fighter_view view;
    int result = -1;
    if (!renderer || !pol_data || !tex_data || !out)
        return -1;
    memset(out, 0, sizeof *out);
    memset(&view, 0, sizeof view);
    if (pol_header(pol_data, pol_size, &header) != 0 ||
        pol_textures(pol_data, pol_size, NULL, 0, &desc_count) != -2 ||
        desc_count != header.texture_count || desc_count == 0 ||
        desc_count > (uint32_t)INT_MAX)
        goto done;
    descs = (PolTextureDesc *)calloc(desc_count, sizeof *descs);
    texture_used = calloc(desc_count, sizeof *texture_used);
    view.textures = (SDL_Texture **)calloc(desc_count, sizeof *view.textures);
    if (!descs || !texture_used || !view.textures ||
        pol_textures(pol_data, pol_size, descs, desc_count, &desc_count) != 0 ||
        pol_scene_parse_linked(pol_data, pol_size, nodes, node_count, &view.scene) != 0)
        goto done;
    view.texture_count = desc_count;
    view.raster = raster;
    if (view.scene.vertex_count > (uint32_t)INT_MAX ||
        view.scene.index_count > (uint32_t)INT_MAX ||
        (uint64_t)view.scene.vertex_count * sizeof *view.vertices > SIZE_MAX ||
        (uint64_t)view.scene.index_count * sizeof *view.indices > SIZE_MAX)
        goto done;
    view.vertices = (SDL_Vertex *)malloc((size_t)view.scene.vertex_count *
                                         sizeof *view.vertices);
    view.indices = (int *)malloc((size_t)view.scene.index_count *
                                 sizeof *view.indices);
    view.vertex_depth = malloc((size_t)view.scene.vertex_count * sizeof *view.vertex_depth);
    if (view.scene.mesh_count > SIZE_MAX / sizeof *view.depth_order)
        goto done;
    view.depth_order = (uint32_t *)malloc((size_t)view.scene.mesh_count *
                                          sizeof *view.depth_order);
    if (raster) {
        view.cpu_textures = calloc(desc_count, sizeof *view.cpu_textures);
        if (!view.cpu_textures) goto done;
    }
    if ((view.scene.vertex_count && (!view.vertices || !view.vertex_depth)) ||
        (view.scene.index_count && !view.indices) ||
        (view.scene.mesh_count && !view.depth_order))
        goto done;
    for (uint32_t i = 0; i < view.scene.index_count; ++i) {
        if (view.scene.indices[i] > (uint32_t)INT_MAX)
            goto done;
        view.indices[i] = (int)view.scene.indices[i];
    }
    for (uint32_t i = 0; i < view.scene.mesh_count; ++i) {
        const uint32_t texture = view.scene.meshes[i].texture_index;
        if (texture != POL_TEXTURE_NONE) {
            if (texture >= desc_count)
                goto done;
            texture_used[texture] = true;
        }
        uint32_t at = i;
        view.depth_order[i] = i;
        /* SDL_RenderGeometry has no depth buffer. Fighter models use Y as
         * camera depth, so draw the far (smaller Y) mesh centers first. */
        while (at > 0 &&
               view.scene.meshes[view.depth_order[at - 1u]].center[1] >
                   view.scene.meshes[view.depth_order[at]].center[1]) {
            const uint32_t swap = view.depth_order[at - 1u];
            view.depth_order[at - 1u] = view.depth_order[at];
            view.depth_order[at] = swap;
            --at;
        }
    }
    for (uint32_t i = 0; i < desc_count; ++i) {
        if (!texture_used[i])
            continue;
        const uint64_t pixel_count = (uint64_t)descs[i].width * descs[i].height;
        uint32_t *pixels;
        if (!descs[i].width || !descs[i].height || pixel_count > SIZE_MAX / 4u ||
            (uint64_t)descs[i].width * 4u > INT_MAX)
            goto done;
        pixels = (uint32_t *)malloc((size_t)pixel_count * sizeof *pixels);
        if (!pixels)
            goto done;
        if (vf3_pvr_texture_decode(tex_data, tex_size, &descs[i], pixels,
                                   (size_t)pixel_count) != 0) {
            free(pixels);
            goto done;
        }
        if (raster) {
            view.cpu_textures[i] = (vf3_fighter_texture){ pixels, descs[i].width, descs[i].height };
            continue;
        }
        view.textures[i] = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_ARGB8888,
                                              SDL_TEXTUREACCESS_STATIC,
                                              descs[i].width, descs[i].height);
        if (!view.textures[i] ||
            !SDL_UpdateTexture(view.textures[i], NULL, pixels,
                               (int)descs[i].width * (int)sizeof *pixels) ||
            !SDL_SetTextureBlendMode(view.textures[i], SDL_BLENDMODE_BLEND) ||
            !SDL_SetTextureScaleMode(view.textures[i], SDL_SCALEMODE_NEAREST)) {
            free(pixels);
            goto done;
        }
        free(pixels);
    }
    *out = view;
    memset(&view, 0, sizeof view);
    result = 0;
done:
    free(texture_used);
    free(descs);
    vf3_fighter_view_free(&view);
    return result;
}

int vf3_fighter_view_init_raster(SDL_Renderer *renderer,
    const void *pol_data, uint32_t pol_size, const void *tex_data, size_t tex_size,
    vf3_fighter_raster *raster, vf3_fighter_view *out)
{
    return vf3_fighter_view_init_linked(renderer, pol_data, pol_size, tex_data,
                                         tex_size, raster, NULL, 0, out);
}

int vf3_fighter_view_init(SDL_Renderer *renderer, const void *pol_data,
    uint32_t pol_size, const void *tex_data, size_t tex_size, vf3_fighter_view *out)
{
    return vf3_fighter_view_init_raster(renderer, pol_data, pol_size, tex_data,
                                         tex_size, NULL, out);
}

int vf3_fighter_view_init_faces(SDL_Renderer *renderer, const void *pol_data, uint32_t pol_size,
    const void *tex_data, size_t tex_size, vf3_fighter_raster *raster,
    uint32_t face_mask, vf3_fighter_view *out)
{
    PolHeader header;
    PolLinkNode links[VF3_FACE_SLOT_COUNT];
    uint8_t face_slots[VF3_FACE_SLOT_COUNT] = {0};
    uint32_t count = 0;
    if (pol_header(pol_data, pol_size, &header) != 0 ||
        header.slot_count < VF3_FACE_SLOT_COUNT || header.slot_table_offset > pol_size ||
        pol_size - header.slot_table_offset < VF3_FACE_SLOT_COUNT * 4u)
        return -1;
    const uint8_t *data = pol_data;
    for (unsigned slot = 1; slot < VF3_FACE_SLOT_COUNT; ++slot) {
        if (!(face_mask & (1u << slot)))
            continue;
        uint32_t raw, node;
        memcpy(&raw, data + header.slot_table_offset + slot * 4u, sizeof raw);
        raw = SDL_Swap32LE(raw);
        if (raw & 1u)
            continue;
        if (!raw || raw > pol_size || pol_size - raw < sizeof node)
            return -1;
        memcpy(&node, data + raw, sizeof node);
        face_slots[count] = (uint8_t)slot;
        links[count++] = (PolLinkNode){SDL_Swap32LE(node), 1, POL_LINK_NEW_CHAIN};
    }
    const int result = vf3_fighter_view_init_linked(renderer, pol_data, pol_size, tex_data,
                                                     tex_size, raster, links, count, out);
    if (result == 0)
        memcpy(out->face_slot_by_chain, face_slots, sizeof face_slots);
    return result;
}

static void draw_mesh(SDL_Renderer *renderer, vf3_fighter_view *view,
                      const PolMesh *mesh)
{
    SDL_Texture *texture = NULL;
    if ((mesh->texture_index != POL_TEXTURE_NONE &&
         mesh->texture_index >= view->texture_count) || mesh->index_count < 3u ||
        mesh->first_index > view->scene.index_count ||
        mesh->index_count > view->scene.index_count - mesh->first_index)
        return;
    if (mesh->texture_index != POL_TEXTURE_NONE)
        texture = view->textures[mesh->texture_index];
    SDL_RenderGeometry(renderer, texture,
                       view->vertices, (int)view->scene.vertex_count,
                       view->indices + mesh->first_index,
                       (int)mesh->index_count);
}

static void draw_meshes(SDL_Renderer *renderer, vf3_fighter_view *view,
                        int filter_slot, uint32_t slot_index)
{
    for (uint32_t i = 0; i < view->scene.mesh_count; ++i) {
        const uint32_t mesh_index = filter_slot ? view->depth_order[i] : i;
        const PolMesh *mesh = &view->scene.meshes[mesh_index];
        if (filter_slot && mesh->slot_index != slot_index)
            continue;
        draw_mesh(renderer, view, mesh);
    }
}

static void fighter_view_draw(SDL_Renderer *renderer, vf3_fighter_view *view,
                              const vf3_native_fighter *fighter,
                              int filter_slot, uint32_t slot_index,
                              float center_x, float ground_y, float scale,
                              const float (*matrix)[16],
                              const float *root_translation)
{
    if (!renderer || !view || !fighter || !view->vertices ||
        !view->scene.vertex_count)
        return;
    for (uint32_t i = 0; i < view->scene.vertex_count; ++i) {
        const PolMeshVertex *source = &view->scene.vertices[i];
        SDL_Vertex *target = &view->vertices[i];
        const float bob = fighter->action == VF3_NATIVE_IDLE ? 0.0f : 0.012f;
        if (matrix) {
            const float point[3] = { source->x, source->y, source->z };
            float world[3];
            vf3_native_matrix_transform_point(matrix[0], point, world);
            world[0] -= root_translation[0];
            world[1] -= root_translation[1];
            world[2] -= root_translation[2];
            target->position.x = center_x + world[0] *
                                 (float)fighter->facing * scale;
            /* The matrix has moved local POL coordinates into scene space:
             * Y is vertical and Z is depth, as in the ST01 stage projection. */
            target->position.y = ground_y -
                (world[1] * 0.9759001f + world[2] * 0.2182179f + bob) * scale;
        } else {
            target->position.x = center_x + source->x * (float)fighter->facing * scale;
            /* Fighter POL vertices use X/Z for the body plane and Y for depth. */
            target->position.y = ground_y - (source->z + bob) * scale +
                                 source->y * scale * 0.16f;
        }
        target->color.r = 1.0f;
        target->color.g = 1.0f;
        target->color.b = 1.0f;
        target->color.a = 1.0f;
        target->tex_coord.x = source->u;
        target->tex_coord.y = -source->v;
    }
    draw_meshes(renderer, view, filter_slot, slot_index);
}

void vf3_fighter_view_draw(SDL_Renderer *renderer, vf3_fighter_view *view,
                           const vf3_native_fighter *fighter,
                           float center_x, float ground_y, float scale)
{
    fighter_view_draw(renderer, view, fighter, 0, 0, center_x, ground_y, scale,
                      NULL, NULL);
}

void vf3_fighter_view_draw_model_slot(SDL_Renderer *renderer,
                                      vf3_fighter_view *view,
                                      const vf3_native_fighter *fighter,
                                      uint32_t slot_index,
                                      float center_x, float ground_y,
                                      float scale)
{
    fighter_view_draw(renderer, view, fighter, 1, slot_index,
                      center_x, ground_y, scale, NULL, NULL);
}

void vf3_fighter_view_draw_model_bone(
    SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, uint32_t slot_index,
    const float matrices[VF3_NATIVE_BONE_COUNT][VF3_NATIVE_BONE_MATRIX_FLOATS],
    uint32_t bone_index, float center_x, float ground_y, float scale)
{
    if (!matrices || bone_index >= VF3_NATIVE_BONE_COUNT)
        return;
    fighter_view_draw(renderer, view, fighter, 1, slot_index,
                      center_x, ground_y, scale, &matrices[bone_index],
                      &matrices[0][12]);
}

void vf3_fighter_view_draw_model_attachment(
    SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, uint32_t slot_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                   [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    uint32_t attachment_index, float center_x, float ground_y, float scale)
{
    if (!matrices || attachment_index >= VF3_NATIVE_ATTACHMENT_COUNT)
        return;
    fighter_view_draw(renderer, view, fighter, 1, slot_index,
                      center_x, ground_y, scale, &matrices[attachment_index],
                      &matrices[0][12]);
}

static int attachment_transform(
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    const float scene_matrix[16], uint32_t attachment_index,
    float matrix[16], float root_translation[3])
{
    float root[16];
    if (!matrices || attachment_index >= VF3_NATIVE_ATTACHMENT_COUNT)
        return -1;
    if (scene_matrix) {
        vf3_native_matrix_multiply(scene_matrix, matrices[attachment_index], matrix);
        vf3_native_matrix_multiply(scene_matrix, matrices[0], root);
        root_translation[0] = root[12];
        root_translation[1] = root[13];
        root_translation[2] = root[14];
    } else {
        memcpy(matrix, matrices[attachment_index], sizeof root);
        root_translation[0] = matrices[0][12];
        root_translation[1] = matrices[0][13];
        root_translation[2] = matrices[0][14];
    }
    return 0;
}

static void transform_attachment_point(const float matrix[16],
                                       const float root_translation[3],
                                       const float point[3],
                                       float result[3])
{
    vf3_native_matrix_transform_point(matrix, point, result);
    result[0] -= root_translation[0];
    result[1] -= root_translation[1];
    result[2] -= root_translation[2];
}

/* Draw the border of the current mesh in the adjacent attachment's frame. */
static void attach_seam_vertex(const vf3_fighter_mesh_seam *seam,
    const float target_matrix[16], const float origin[3], const float point[3],
    float world[3])
{
    const float side = seam->mirror_z ? -1.0f : 1.0f;
    for (size_t i = 0; i < seam->point_count; ++i) {
        const vf3_fighter_seam_point *edge = &seam->points[i];
        if (fabsf(point[0] - edge->source[0]) > 0.0001f ||
            fabsf(point[1] - edge->source[1]) > 0.0001f ||
            fabsf(point[2] * side - edge->source[2]) > 0.0001f)
            continue;
        const float anchor[3] = {edge->target[0], edge->target[1], edge->target[2] * side};
        transform_attachment_point(target_matrix, origin, anchor, world);
        return;
    }
}

int vf3_fighter_view_attachment_mesh_depth(
    const vf3_fighter_view *view, uint32_t mesh_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    const float scene_matrix[16], uint32_t attachment_index,
    float *out_depth)
{
    const PolMesh *mesh;
    float matrix[16], root_translation[3], point[3], world[3];
    if (!view || !out_depth || !view->scene.meshes ||
        mesh_index >= view->scene.mesh_count ||
        attachment_transform(matrices, scene_matrix, attachment_index,
                             matrix, root_translation) != 0)
        return -1;
    mesh = &view->scene.meshes[mesh_index];
    memcpy(point, mesh->center, sizeof point);
    transform_attachment_point(matrix, root_translation, point, world);

    /* Match the existing matrix-driven fighter projection: attachment rows
     * are already in the renderer's Y-up frame, with low-camera depth along
     * (0, -0.2182, 0.9759). Larger camera depth is farther away. */
    *out_depth = -0.2182179f * world[1] + 0.9759001f * world[2];
    return 0;
}

int vf3_fighter_view_queue_mesh(vf3_fighter_mesh_draw *draws,
    size_t *count, size_t capacity, vf3_fighter_view *view,
    uint32_t mesh_index, uint32_t attachment_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], const float scene_matrix[16])
{
    vf3_fighter_mesh_draw item = {view, mesh_index, attachment_index, 0};
    if (*count >= capacity || vf3_fighter_view_attachment_mesh_depth(
            view, mesh_index, matrices, scene_matrix, attachment_index, &item.depth) != 0)
        return -1;
    size_t at = *count;
    while (at > 0 && draws[at - 1u].depth < item.depth) {
        draws[at] = draws[at - 1u];
        --at;
    }
    draws[at] = item;
    ++*count;
    return 0;
}

int vf3_fighter_view_queue_links(vf3_fighter_mesh_draw *draws,
    size_t *count, size_t capacity, vf3_fighter_view *view,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], const float scene_matrix[16])
{
    for (uint32_t mesh = 0; mesh < view->scene.mesh_count; ++mesh) {
        const PolMesh *linked = &view->scene.meshes[mesh];
        if (linked->linked && vf3_fighter_view_queue_mesh(draws, count, capacity,
                view, mesh, linked->attachment, matrices, scene_matrix) != 0)
            return -1;
    }
    return 0;
}

int vf3_fighter_view_queue_face(vf3_fighter_mesh_draw *draws,
    size_t *count, size_t capacity, vf3_fighter_view *view,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], const float scene_matrix[16])
{
    const unsigned slot = view->face_slot ? view->face_slot : 1;
    if (slot == VF3_FACE_HIDDEN)
        return 0;
    size_t initial = *count;
    for (uint32_t i = 0; i < view->scene.mesh_count; ++i) {
        const PolMesh *mesh = &view->scene.meshes[i];
        const unsigned mesh_slot = mesh->linked && mesh->chain < VF3_FACE_SLOT_COUNT
            ? view->face_slot_by_chain[mesh->chain] : mesh->slot_index;
        if (mesh_slot == slot && vf3_fighter_view_queue_mesh(draws, count, capacity,
                view, i, 1, matrices, scene_matrix) != 0)
            return -1;
    }
    return *count != initial ? 0 : -2;
}

typedef struct {
    enum { VF3_FIGHTER_PART_NONE, VF3_FIGHTER_PART_BODY, VF3_FIGHTER_PART_HEAD } source;
    uint32_t slot;
} vf3_fighter_part;

static vf3_fighter_part fighter_title_part(uint32_t body_start, unsigned attachment)
{
    static const uint8_t body_offsets[VF3_NATIVE_ATTACHMENT_COUNT] = {
        0, 0, 1, 2, 3, 0, 4, 5, 6, 0, 7, 8, 9, 10, 0, 11, 12, 0
    };
    switch (attachment) {
    case 1: return (vf3_fighter_part){VF3_FIGHTER_PART_HEAD, 3};
    case 14: return (vf3_fighter_part){VF3_FIGHTER_PART_BODY, 36};
    case 17: return (vf3_fighter_part){VF3_FIGHTER_PART_BODY, 35};
    case 5:
    case 9: return (vf3_fighter_part){VF3_FIGHTER_PART_NONE, 0};
    default:
        return (vf3_fighter_part){VF3_FIGHTER_PART_BODY, body_start + body_offsets[attachment]};
    }
}

int vf3_fighter_view_queue_title_parts(vf3_fighter_mesh_draw *draws,
    size_t *count, size_t capacity, vf3_fighter_view *body, vf3_fighter_view *head,
    uint32_t body_start, const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    const float scene_matrix[16])
{
    if (!draws || !count || !body || !head || !matrices || body_start > UINT32_MAX - 12u)
        return -1;
    for (unsigned row = 0; row < VF3_NATIVE_ATTACHMENT_COUNT; ++row) {
        const vf3_fighter_part part = fighter_title_part(body_start, row);
        /* Dural's rigid parts start at slot 6: there is no head model and
         * there are no separate feet. */
        if (part.source == VF3_FIGHTER_PART_NONE ||
            (body_start == 6 && (row == 1 || row == 14 || row == 17)))
            continue;
        vf3_fighter_view *view = part.source == VF3_FIGHTER_PART_BODY ? body : head;
        const PolModel *model = NULL;
        for (uint32_t i = 0; i < view->scene.model_count; ++i) {
            if (view->scene.models[i].slot_index == part.slot) {
                model = &view->scene.models[i];
                break;
            }
        }
        if (!model || model->mesh_count == 0 || model->first_mesh > view->scene.mesh_count ||
            model->mesh_count > view->scene.mesh_count - model->first_mesh)
            return -2;
        for (uint32_t mesh = 0; mesh < model->mesh_count; ++mesh) {
            if (vf3_fighter_view_queue_mesh(draws, count, capacity, view, model->first_mesh + mesh,
                                            row, matrices, scene_matrix) != 0)
                return -3;
        }
    }
    return 0;
}

int vf3_fighter_view_draw_queued(SDL_Renderer *renderer, const vf3_fighter_mesh_draw *draws,
    size_t count, const vf3_native_fighter *fighter,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], const float scene_matrix[16],
    const vf3_fighter_mesh_seam seams[VF3_NATIVE_ATTACHMENT_COUNT],
    float center_x, float ground_y, float scale)
{
    for (size_t i = 0; i < count; ++i) {
        const vf3_fighter_mesh_draw *item = &draws[i];
        const PolMesh *mesh = &item->view->scene.meshes[item->mesh_index];
        const vf3_fighter_mesh_seam *seam = seams && item->view->raster && !mesh->linked
            ? &seams[item->attachment_index] : NULL;
        if (vf3_fighter_view_draw_attachment_mesh(renderer, item->view, fighter,
                item->mesh_index, matrices, scene_matrix, item->attachment_index,
                seam, center_x, ground_y, scale) != 0)
            return -4;
    }
    return 0;
}

int vf3_fighter_view_draw_eyes(SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    const float scene_matrix[16], unsigned costume, const uint16_t turns[2][2],
    float center_x, float ground_y, float scale)
{
    enum { HEAD = 1, EYE_SLOT = 16 };
    const PolModel *eye = NULL;
    for (uint32_t i = 0; i < view->scene.model_count; ++i) {
        if (view->scene.models[i].slot_index == EYE_SLOT) {
            eye = &view->scene.models[i];
            break;
        }
    }
    if (!eye || !eye->mesh_count || eye->first_mesh >= view->scene.mesh_count ||
        eye->mesh_count > view->scene.mesh_count - eye->first_mesh)
        return -1;

    float joints[VF3_NATIVE_ATTACHMENT_COUNT][16];
    memcpy(joints, matrices, sizeof joints);
    for (unsigned side = 0; side < 2; ++side) {
        vf3_native_eye_matrix(matrices[HEAD], costume, side, turns[side], joints[HEAD]);
        for (uint32_t mesh = 0; mesh < eye->mesh_count; ++mesh)
            if (vf3_fighter_view_draw_attachment_mesh(renderer, view, fighter,
                    eye->first_mesh + mesh, joints, scene_matrix, HEAD, NULL,
                    center_x, ground_y, scale) != 0)
                return -1;
    }
    return 0;
}

static int raster_mesh(vf3_fighter_view *view, const PolMesh *mesh, int mirror)
{
    const bool ignore_texture_alpha = (mesh->flags & (1u << 19)) != 0;
    const vf3_fighter_texture *texture = mesh->texture_index == POL_TEXTURE_NONE
        ? NULL : &view->cpu_textures[mesh->texture_index];
    const bool translucent = texture && (mesh->flags & ~63u) == POL_MATERIAL_ALPHA_BILINEAR;
    for (uint32_t i = 0; i + 2 < mesh->index_count; i += 3) {
        const uint32_t *triangle = view->scene.indices + mesh->first_index + i;
        const uint32_t a = triangle[0], b = triangle[1], c = triangle[2];
        if (vf3_view_isp_culled(view, mesh->first_index + i, &view->vertices[a],
                              &view->vertices[b], &view->vertices[c], mirror))
            continue;
        if (translucent) {
            if (!vf3_view_queue_translucent_triangle(view->raster, texture, false, &view->vertices[a],
                    &view->vertices[b], &view->vertices[c],
                    view->vertex_depth[a], view->vertex_depth[b], view->vertex_depth[c]))
                return -2;
        } else {
            vf3_view_raster_triangle(view->raster, texture, ignore_texture_alpha, false,
                &view->vertices[a], &view->vertices[b], &view->vertices[c],
                view->vertex_depth[a], view->vertex_depth[b], view->vertex_depth[c]);
        }
    }
    return 0;
}

static int project_mesh(vf3_fighter_view *view, const PolMesh *mesh,
    const float projection[3][4], const float light[4], const float origin[3],
    float left, float scale)
{
    for (uint32_t j = mesh->first_index; j < mesh->first_index + mesh->index_count; ++j) {
        const uint32_t index = view->scene.indices[j];
        const PolMeshVertex *point = &view->scene.vertices[index];
        float projected[3];
        for (unsigned row = 0; row < 3; ++row)
            projected[row] = projection[row][0] * (point->x + origin[0]) +
                             projection[row][1] * (point->y + origin[1]) +
                             projection[row][2] * (point->z + origin[2]) + projection[row][3];
        if (projected[2] <= 0)
            return -1;
        const float brightness = fminf(1.0f, light[0] + fmaxf(0.0f,
            light[1] * point->nx + light[2] * point->ny + light[3] * point->nz));
        view->vertices[index] = (SDL_Vertex){
            {left + scale * projected[0] / projected[2], scale * projected[1] / projected[2]},
            {brightness, brightness, brightness, 1.0f},
            {point->u, point->v}
        };
        view->vertex_depth[index] = projected[2];
    }
    return raster_mesh(view, mesh, 1);
}

int vf3_fighter_view_draw_projected_head(vf3_fighter_view *view,
    const float projection[3][4], const float light[4], unsigned costume,
    unsigned face_slot, unsigned rest_slot, float left, float scale)
{
    const float origin[3] = {0};
    for (uint32_t i = 0; i < view->scene.mesh_count; ++i) {
        const PolMesh *mesh = &view->scene.meshes[i];
        const unsigned slot = mesh->linked && mesh->chain < VF3_FACE_SLOT_COUNT
            ? view->face_slot_by_chain[mesh->chain] : mesh->slot_index;
        if ((slot == rest_slot || slot == face_slot) &&
            project_mesh(view, mesh, projection, light, origin, left, scale) != 0)
            return -1;
    }
    const float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    const uint16_t neutral[2] = {0};
    for (unsigned side = 0; side < 2; ++side) {
        float eye[16];
        vf3_native_eye_matrix(identity, costume, side, neutral, eye);
        for (uint32_t i = 0; i < view->scene.mesh_count; ++i) {
            const PolMesh *mesh = &view->scene.meshes[i];
            if (!mesh->linked && mesh->slot_index == 16 &&
                project_mesh(view, mesh, projection, light, &eye[12], left, scale) != 0)
                return -1;
        }
    }
    return 0;
}

int vf3_fighter_view_draw_projected_slot(vf3_fighter_view *view,
    const float projection[3][4], const float light[4], unsigned slot,
    float left, float scale)
{
    const float origin[3] = {0};
    for (uint32_t i = 0; i < view->scene.mesh_count; ++i) {
        const PolMesh *mesh = &view->scene.meshes[i];
        if (!mesh->linked && mesh->slot_index == slot &&
            project_mesh(view, mesh, projection, light, origin, left, scale) != 0)
            return -1;
    }
    return 0;
}

int vf3_fighter_view_draw_attachment_mesh(
    SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, uint32_t mesh_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16],
    const float scene_matrix[16], uint32_t attachment_index,
    const vf3_fighter_mesh_seam *seam, float center_x, float ground_y, float scale)
{
    const PolMesh *mesh;
    float matrix[16], root_translation[3];
    if (!renderer || !view || !fighter || !view->scene.meshes ||
        !view->scene.vertices || !view->scene.indices || !view->vertices ||
        mesh_index >= view->scene.mesh_count ||
        attachment_transform(matrices, scene_matrix, attachment_index,
                             matrix, root_translation) != 0)
        return -1;

    mesh = &view->scene.meshes[mesh_index];
    if (mesh->index_count < 3u ||
        mesh->first_index > view->scene.index_count ||
        mesh->index_count > view->scene.index_count - mesh->first_index ||
        (mesh->texture_index != POL_TEXTURE_NONE &&
         mesh->texture_index >= view->texture_count))
        return -1;

    const float bob = fighter->action == VF3_NATIVE_IDLE ? 0.0f : 0.012f;
    const bool attach_seam = seam && seam->point_count;
    float link_matrices[VF3_NATIVE_ATTACHMENT_COUNT][16];
    bool link_ready[VF3_NATIVE_ATTACHMENT_COUNT] = {false};
    float seam_matrix[16];
    if (attach_seam &&
        (!seam->points || attachment_transform(matrices, scene_matrix,
            seam->target_attachment, seam_matrix, root_translation) != 0))
        return -1;
    for (uint32_t at = mesh->first_index;
         at < mesh->first_index + mesh->index_count; ++at) {
        const uint32_t vertex_index = view->scene.indices[at];
        if (vertex_index >= view->scene.vertex_count)
            return -1;
        const PolMeshVertex *source = &view->scene.vertices[vertex_index];
        SDL_Vertex *target = &view->vertices[vertex_index];
        float world[3];
        const float point[3] = { source->x, source->y, source->z };
        const float *transform = matrix;
        if (mesh->linked) {
            const uint32_t row = source->attachment;
            if (row >= VF3_NATIVE_ATTACHMENT_COUNT)
                return -1;
            if (!link_ready[row]) {
                if (attachment_transform(matrices, scene_matrix, row,
                                         link_matrices[row], root_translation) != 0)
                    return -1;
                link_ready[row] = true;
            }
            transform = link_matrices[row];
        }
        transform_attachment_point(transform, root_translation, point, world);
        if (attach_seam)
            attach_seam_vertex(seam, seam_matrix, root_translation, point, world);
        float light = 1.0f;
        if (view->raster) {
            const float normal_y = transform[1] * source->nx + transform[5] * source->ny + transform[9] * source->nz;
            const float normal_z = transform[2] * source->nx + transform[6] * source->ny + transform[10] * source->nz;
            if (view->raster->key_light) {
                const float normal_x = transform[0] * source->nx + transform[4] * source->ny + transform[8] * source->nz;
                light = retail_light(view->raster->key_light,
                    normal_x * (float)fighter->facing, normal_y, normal_z);
            } else {
                light = 0.70f + 0.30f * fmaxf(0.0f, fminf(1.0f, 0.8f * normal_y - 0.6f * normal_z));
            }
            float offset[3];
            const float x = world[0] * (float)fighter->facing;
            const vf3_stage_camera *camera = view->raster->camera;
            if (camera && camera->tracking) {
                for (unsigned axis = 0; axis < 3; ++axis)
                    offset[axis] = camera->view[axis] * x +
                        camera->view[4 + axis] * (world[1] + bob) +
                        camera->view[8 + axis] * world[2];
                offset[2] = -offset[2];
            } else {
                stage_view_vector(x, world[1] + bob, world[2], offset);
            }
            const float anchor_depth = view->raster->actor_depth;
            const float depth = fmaxf(stage_near,
                anchor_depth + view->raster->actor_scale * offset[2]);
            const float perspective = anchor_depth / depth;
            view->vertex_depth[vertex_index] = depth;
            /* The anchor is already projected. Scale its displacement from
             * the camera center along with the local attachment offset. */
            target->position.x = stage_center_x + (center_x - stage_center_x +
                offset[0] * scale) * perspective;
            target->position.y = stage_center_y + (ground_y - stage_center_y -
                offset[1] * scale * (stage_focal_y / stage_focal_x)) * perspective;
        } else if (scene_matrix) {
            const float camera_distance = 105.0f;
            const float depth = camera_distance - world[1] * 0.2182179f +
                                world[2] * 0.9759001f;
            const float perspective = camera_distance /
                                     (depth > 1.0f ? depth : 1.0f);
            const float camera_up = world[1] * 0.9759001f +
                                    world[2] * 0.2182179f;
            target->position.x = center_x + world[0] *
                (float)fighter->facing * scale * perspective;
            target->position.y = ground_y - (camera_up + bob) *
                                 scale * perspective;
        } else {
            target->position.x = center_x +
                                 world[0] * (float)fighter->facing * scale;
            target->position.y = ground_y -
                (world[1] * 0.9759001f + world[2] * 0.2182179f + bob) * scale;
        }
        target->color.r = light;
        target->color.g = light;
        target->color.b = light;
        target->color.a = 1.0f;
        float uv[2] = {source->u, source->v};
        if (mesh->normal_texcoord) {
            /* The environment-map normal is projected in model-view space,
             * not in world space (0x0c057060). */
            float model_view[16];
            if (view->raster && view->raster->camera && view->raster->camera->tracking) {
                float world_matrix[16];
                memcpy(world_matrix, transform, sizeof world_matrix);
                for (unsigned column = 0; column < 3; ++column)
                    world_matrix[column * 4] *= (float)fighter->facing;
                vf3_native_matrix_multiply(view->raster->camera->view, world_matrix, model_view);
                pol_normal_texcoord(source, model_view, 1.0f, uv);
            } else {
                pol_normal_texcoord(source, transform, 1.0f, uv);
            }
        }
        target->tex_coord.x = uv[0];
        target->tex_coord.y = view->raster ? uv[1] : -uv[1];
        if (view->raster && mesh->normal_texcoord && getenv("VF3_NORMAL_UV_TRACE")) {
            uint32_t u_bits, v_bits;
            memcpy(&u_bits, &uv[0], sizeof u_bits);
            memcpy(&v_bits, &uv[1], sizeof v_bits);
            fprintf(stderr, "normal vertex attachment=%u source=%u texture=%u uv=%08x x=%.9g y=%.9g invw=%.9g light=%.9g\n",
                    attachment_index, source->attachment, mesh->texture_index,
                    (u_bits & 0xffff0000u) | (v_bits >> 16),
                    target->position.x, target->position.y, 1.0f / view->vertex_depth[vertex_index], light);
        }
    }

    if (view->raster)
        return raster_mesh(view, mesh, fighter->facing);

    SDL_Texture *texture = mesh->texture_index == POL_TEXTURE_NONE
        ? NULL : view->textures[mesh->texture_index];
    if (!SDL_RenderGeometry(renderer, texture, view->vertices,
                            (int)view->scene.vertex_count,
                            view->indices + mesh->first_index,
                            (int)mesh->index_count))
        return -2;
    return 0;
}

void vf3_fighter_view_draw_model_attachment_scene(
    SDL_Renderer *renderer, vf3_fighter_view *view,
    const vf3_native_fighter *fighter, uint32_t slot_index,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                   [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    const float scene_matrix[VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    uint32_t attachment_index, float center_x, float ground_y, float scale)
{
    float matrix[16], root[16];
    if (!matrices || !scene_matrix || attachment_index >= VF3_NATIVE_ATTACHMENT_COUNT)
        return;
    vf3_native_matrix_multiply(scene_matrix, matrices[attachment_index], matrix);
    vf3_native_matrix_multiply(scene_matrix, matrices[0], root);
    fighter_view_draw(renderer, view, fighter, 1, slot_index,
                      center_x, ground_y, scale, &matrix, &root[12]);
}
