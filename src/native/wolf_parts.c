#include "wolf_parts.h"

enum { WOLF_MESH_CAPACITY = 96 };

static const vf3_native_wolf_selector_entry wolf_selector_map[] = {
    { 0x0e21u, VF3_NATIVE_WOLF_PART_ROB_WO2, 50u, 7u },
    { 0x0e06u, VF3_NATIVE_WOLF_PART_MKAO_WO2, 3u, 5u },
    { 0x0e44u, VF3_NATIVE_WOLF_PART_ROB_WO2, 51u, 1u },
    { 0x0e0du, VF3_NATIVE_WOLF_PART_ROB_WO2, 52u, 1u },
    { 0x0e3au, VF3_NATIVE_WOLF_PART_ROB_WO2, 53u, 2u },
    { 0xffffffffu, VF3_NATIVE_WOLF_PART_EMPTY, 0u, 0u },
    { 0x0e43u, VF3_NATIVE_WOLF_PART_ROB_WO2, 54u, 1u },
    { 0x0e0cu, VF3_NATIVE_WOLF_PART_ROB_WO2, 55u, 1u },
    { 0x0e39u, VF3_NATIVE_WOLF_PART_ROB_WO2, 56u, 2u },
    { 0xffffffffu, VF3_NATIVE_WOLF_PART_EMPTY, 0u, 0u },
    { 0x0decu, VF3_NATIVE_WOLF_PART_ROB_WO2, 57u, 1u },
    { 0x0e16u, VF3_NATIVE_WOLF_PART_ROB_WO2, 58u, 5u },
    { 0x0e18u, VF3_NATIVE_WOLF_PART_ROB_WO2, 59u, 1u },
    { 0x0df0u, VF3_NATIVE_WOLF_PART_ROB_WO2, 60u, 2u },
    { 0x0de9u, VF3_NATIVE_WOLF_PART_ROB_WO2, 36u, 6u },
    { 0x0e17u, VF3_NATIVE_WOLF_PART_ROB_WO2, 61u, 1u },
    { 0x0defu, VF3_NATIVE_WOLF_PART_ROB_WO2, 62u, 2u },
    { 0x0de8u, VF3_NATIVE_WOLF_PART_ROB_WO2, 35u, 6u },
};

const vf3_native_wolf_selector_entry *
vf3_native_wolf_selector_map(size_t *count)
{
    if (count)
        *count = sizeof wolf_selector_map / sizeof wolf_selector_map[0];
    return wolf_selector_map;
}

int vf3_native_wolf_body_init(SDL_Renderer *renderer,
    const void *pol, uint32_t pol_size, const void *tex, size_t tex_size,
    vf3_fighter_raster *raster, vf3_fighter_view *out)
{
    /* ROB_WO2 slot 0, first display pass at 0x8C0B17C8. Each arm
     * reuses the queue after the jacket and each leg after the pelvis. */
    static const PolLinkNode body[] = {
        {0x0ce0u,  0, POL_LINK_PUSH_AFTER},
        {0x0fa0u,  2, POL_LINK_POP_BEFORE | POL_LINK_PUSH_BEFORE},
        {0x1828u,  3, 0},
        {0x1ad0u,  4, 0},
        {0x1d80u,  6, POL_LINK_POP_BEFORE | POL_LINK_PUSH_BEFORE},
        {0x2620u,  7, 0},
        {0x28c8u,  8, 0},
        {0x2d58u, 10, POL_LINK_POP_BEFORE},
        {0x3668u, 11, POL_LINK_PUSH_AFTER},
        {0x3b28u, 12, 0},
        {0x3e08u, 13, 0},
        {0x42c8u, 15, POL_LINK_POP_BEFORE},
        {0x45a8u, 16, 0},
    };
    return vf3_fighter_view_init_linked(renderer, pol, pol_size, tex, tex_size,
                                        raster, body, SDL_arraysize(body), out);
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

int vf3_native_wolf_draw(
    SDL_Renderer *renderer,
    vf3_fighter_view *mkao_wo2,
    vf3_fighter_view *rob_wo2,
    const vf3_native_fighter *fighter,
    const float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                   [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    const float scene_matrix[VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS],
    float center_x, float ground_y, float scale)
{
    vf3_fighter_mesh_draw draws[WOLF_MESH_CAPACITY];
    size_t draw_count = 0;
    const size_t part_count = sizeof wolf_selector_map / sizeof wolf_selector_map[0];
    /* The neutral face fills the head's opening. Closed hands sit on the
     * wrist rows, which have no ordinary display-list selector. */
    static const struct {
        uint32_t attachment, slot, mesh_count;
        int is_head;
    } extra_parts[] = {
        { 1u, 1u, 2u, 1 },
        { 5u, 33u, 3u, 0 },
        { 9u, 33u, 3u, 0 },
    };
    if (!renderer || !mkao_wo2 || !rob_wo2 || !fighter || !matrices)
        return -1;

    if (vf3_fighter_view_queue_links(draws, &draw_count, WOLF_MESH_CAPACITY,
                                     rob_wo2, matrices, scene_matrix) != 0)
        return -3;
    for (size_t entry = 0;
         entry < part_count + sizeof extra_parts / sizeof extra_parts[0];
         ++entry) {
        vf3_fighter_view *view;
        uint32_t attachment, slot, mesh_count;

        if (entry < part_count) {
            const vf3_native_wolf_selector_entry *part = &wolf_selector_map[entry];
            if (part->source == VF3_NATIVE_WOLF_PART_EMPTY)
                continue;
            view = part->source == VF3_NATIVE_WOLF_PART_MKAO_WO2
                ? mkao_wo2 : rob_wo2;
            attachment = (uint32_t)entry;
            slot = part->slot;
            mesh_count = part->mesh_count;
        } else {
            const size_t extra = entry - part_count;
            view = extra_parts[extra].is_head ? mkao_wo2 : rob_wo2;
            attachment = extra_parts[extra].attachment;
            slot = extra_parts[extra].slot;
            mesh_count = extra_parts[extra].mesh_count;
        }
        const PolModel *model = model_for_slot(view, slot);
        if (!model || model->mesh_count < mesh_count ||
            model->first_mesh > view->scene.mesh_count ||
            model->mesh_count > view->scene.mesh_count - model->first_mesh ||
            draw_count + mesh_count > WOLF_MESH_CAPACITY)
            return -2;
        for (uint32_t mesh = 0; mesh < mesh_count; ++mesh)
            if (vf3_fighter_view_queue_mesh(draws, &draw_count, WOLF_MESH_CAPACITY,
                    view, model->first_mesh + mesh, attachment, matrices, scene_matrix) != 0)
                return -3;
    }

    return vf3_fighter_view_draw_queued(renderer, draws, draw_count, fighter,
                            matrices, scene_matrix, NULL, center_x, ground_y, scale);
}
