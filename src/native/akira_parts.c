#include "akira_parts.h"

enum { AKIRA_MESH_CAPACITY = 48 };

/* Pair the eight vertices of each sleeve rim with the torso opening. */
static const vf3_fighter_seam_point akira_shoulder[] = {
    {{ 0.07950f, -0.01020f, -0.04350f}, {0.17612f,  0.01099f, 0.18570f}},
    {{ 0.06290f, -0.07610f, -0.02980f}, {0.21058f,  0.08401f, 0.18410f}},
    {{ 0.03150f, -0.09320f, -0.00480f}, {0.29931f,  0.11334f, 0.18850f}},
    {{-0.00820f, -0.07410f,  0.03020f}, {0.35662f,  0.08726f, 0.18850f}},
    {{-0.03070f, -0.01060f,  0.04860f}, {0.38920f,  0.01298f, 0.18850f}},
    {{-0.00840f,  0.03890f,  0.02820f}, {0.35693f, -0.05909f, 0.18850f}},
    {{ 0.03150f,  0.06558f, -0.00500f}, {0.30130f, -0.08717f, 0.18890f}},
    {{ 0.06300f,  0.05130f, -0.03050f}, {0.21331f, -0.06129f, 0.18200f}},
};

/* The left shoulder mirrors the same local seam along Z. */
static const vf3_fighter_mesh_seam akira_seams[VF3_NATIVE_ATTACHMENT_COUNT] = {
    [3] = {akira_shoulder, SDL_arraysize(akira_shoulder), 0, false},
    [7] = {akira_shoulder, SDL_arraysize(akira_shoulder), 0, true},
};

static const vf3_native_akira_selector_entry akira_selector_map[] = {
    { 0x025du, VF3_NATIVE_AKIRA_PART_ROB_AKI, 50u, 3u },
    { 0x0242u, VF3_NATIVE_AKIRA_PART_MKAO_AKI, 3u, 7u },
    { 0x0282u, VF3_NATIVE_AKIRA_PART_ROB_AKI, 51u, 1u },
    { 0x0249u, VF3_NATIVE_AKIRA_PART_ROB_AKI, 52u, 1u },
    { 0x0278u, VF3_NATIVE_AKIRA_PART_ROB_AKI, 53u, 2u },
    { 0xffffffffu, VF3_NATIVE_AKIRA_PART_EMPTY, 0u, 0u },
    { 0x0281u, VF3_NATIVE_AKIRA_PART_ROB_AKI, 54u, 1u },
    { 0x0248u, VF3_NATIVE_AKIRA_PART_ROB_AKI, 55u, 1u },
    { 0x0277u, VF3_NATIVE_AKIRA_PART_ROB_AKI, 56u, 2u },
    { 0xffffffffu, VF3_NATIVE_AKIRA_PART_EMPTY, 0u, 0u },
    { 0x0227u, VF3_NATIVE_AKIRA_PART_ROB_AKI, 57u, 1u },
    { 0x0252u, VF3_NATIVE_AKIRA_PART_ROB_AKI, 58u, 1u },
    { 0x0254u, VF3_NATIVE_AKIRA_PART_ROB_AKI, 59u, 1u },
    { 0x022fu, VF3_NATIVE_AKIRA_PART_ROB_AKI, 60u, 3u },
    { 0x0224u, VF3_NATIVE_AKIRA_PART_ROB_AKI, 36u, 2u },
    { 0x0253u, VF3_NATIVE_AKIRA_PART_ROB_AKI, 61u, 1u },
    { 0x022eu, VF3_NATIVE_AKIRA_PART_ROB_AKI, 62u, 3u },
    { 0x0223u, VF3_NATIVE_AKIRA_PART_ROB_AKI, 35u, 2u },
};

const vf3_native_akira_selector_entry *
vf3_native_akira_selector_map(size_t *count)
{
    if (count)
        *count = sizeof akira_selector_map / sizeof akira_selector_map[0];
    return akira_selector_map;
}

int vf3_native_akira_body_init(SDL_Renderer *renderer,
    const void *pol, uint32_t pol_size, const void *tex, size_t tex_size,
    vf3_fighter_raster *raster, vf3_fighter_view *out)
{
    /* ROB_AKI slot 0, first pass. The queue rewinds to the end of
     * row 0 before row 10. Row 11 uses the buffer left by row 10. */
    static const PolLinkNode waist[] = {
        {0x0c18u,  0, 0},
        {0x2420u, 10, 0},
        {0x2e28u, 11, 0},
    };
    return vf3_fighter_view_init_linked(renderer, pol, pol_size, tex, tex_size,
                                        raster, waist, SDL_arraysize(waist), out);
}

static const PolModel *model_for_slot(const vf3_fighter_view *view,
                                      uint32_t slot)
{
    if (!view || !view->scene.models)
        return NULL;
    for (uint32_t i = 0; i < view->scene.model_count; ++i)
        if (view->scene.models[i].slot_index == slot)
            return &view->scene.models[i];
    return NULL;
}

int vf3_native_akira_draw(
    SDL_Renderer *renderer,
    vf3_fighter_view *mkao_aki,
    vf3_fighter_view *rob_aki,
    const vf3_native_fighter *fighter,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                   [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    const float scene_matrix[VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    float center_x, float ground_y, float scale)
{
    vf3_fighter_mesh_draw draws[AKIRA_MESH_CAPACITY];
    size_t draw_count = 0;
    const size_t part_count = sizeof akira_selector_map / sizeof akira_selector_map[0];
    /* Closed hands sit on wrist rows without an ordinary display-list selector. */
    static const struct {
        uint32_t attachment, slot, mesh_count;
    } extra_parts[] = {
        { 5u, 34u, 4u },
        { 9u, 34u, 4u },
    };
    if (!renderer || !mkao_aki || !rob_aki || !fighter || !matrices)
        return -1;

    for (size_t entry = 0;
         entry < part_count + sizeof extra_parts / sizeof extra_parts[0];
         ++entry) {
        vf3_fighter_view *view;
        uint32_t attachment, slot, mesh_count;

        if (entry < part_count) {
            const vf3_native_akira_selector_entry *part = &akira_selector_map[entry];
            if (part->source == VF3_NATIVE_AKIRA_PART_EMPTY)
                continue;
            view = part->source == VF3_NATIVE_AKIRA_PART_MKAO_AKI
                ? mkao_aki : rob_aki;
            attachment = (uint32_t)entry;
            slot = part->slot;
            mesh_count = part->mesh_count;
        } else {
            const size_t extra = entry - part_count;
            view = rob_aki;
            attachment = extra_parts[extra].attachment;
            slot = extra_parts[extra].slot;
            mesh_count = extra_parts[extra].mesh_count;
        }
        const PolModel *model = model_for_slot(view, slot);
        if (!model || model->mesh_count < mesh_count ||
            model->first_mesh > view->scene.mesh_count ||
            model->mesh_count > view->scene.mesh_count - model->first_mesh ||
            draw_count + mesh_count > AKIRA_MESH_CAPACITY)
            return -2;

        for (uint32_t mesh = 0; mesh < mesh_count; ++mesh)
            if (vf3_fighter_view_queue_mesh(draws, &draw_count, AKIRA_MESH_CAPACITY,
                    view, model->first_mesh + mesh, attachment, matrices, scene_matrix) != 0)
                return -3;
    }

    if (vf3_fighter_view_queue_links(draws, &draw_count, AKIRA_MESH_CAPACITY,
                                     rob_aki, matrices, scene_matrix) != 0)
        return -3;
    if (vf3_fighter_view_queue_face(draws, &draw_count, AKIRA_MESH_CAPACITY,
                                    mkao_aki, matrices, scene_matrix) != 0)
        return -3;
    return vf3_fighter_view_draw_queued(renderer, draws, draw_count, fighter,
                            matrices, scene_matrix, akira_seams, center_x, ground_y, scale);
}
