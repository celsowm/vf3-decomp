/* Shared helpers for the native-view checks: the asset-blob loader, the
 * scene loader, the pose dump reader and the slot/draw plumbing the
 * check groups and main() use.  See native_view_support.h. */
#include "native_view_support.h"

int load(vf3_asset_pack *pack, const char *name, blob *out)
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

void release(blob *b)
{
    free(b->data);
    b->data = NULL;
    b->size = 0;
}

int load_view(SDL_Renderer *renderer, vf3_asset_pack *pack,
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

int parse_u32(const char *text, uint32_t *out)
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

int read_pose_matrices(const char *path,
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

int has_model_slot(const vf3_fighter_view *view, uint32_t slot)
{
    for (uint32_t i = 0; i < view->scene.model_count; ++i)
        if (view->scene.models[i].slot_index == slot)
            return 1;
    return 0;
}

void draw_slots(SDL_Renderer *renderer, vf3_fighter_view *view,
                       const vf3_native_fighter *fighter,
                       const uint32_t *slots, size_t slot_count,
                       float center_x, float ground_y, float scale)
{
    for (size_t i = 0; i < slot_count; ++i)
        vf3_fighter_view_draw_model_slot(renderer, view, fighter, slots[i],
                                         center_x, ground_y, scale);
}

size_t collect_model_slots(const vf3_fighter_view *view,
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
