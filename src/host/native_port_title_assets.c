/* Opening assets, captured tracks and their lifetime. */
#include "native_port_title.h"
#include "pol.h"
#include "pose_data.h"
#include "pvr_texture.h"
#include "retail/fighter_pieces.h"
#include <errno.h>
#include <limits.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The retail pair packs and costume numbers are independent of the playable
 * fight's character selection. The initial IDs are descriptor halfword 0. */
static const char *const title_motion_packs[TITLE_PAIR_COUNT] = {
    "MTAKIWOL.BIN", "MTLAUSAR.BIN", "MTAIKKAG.BIN",
    "MTJACSUI.BIN", "MTRIKPAI.BIN", "MTJEFTOU.BIN",
};

/* Aoi changes for the opening (0x0C29B948): another body and other rigid parts. */
enum { OPENING_AOI = 11, OPENING_BODY = 63, OPENING_PARTS = 64 };

/* Every costume of the disc.  The opening shows the twelve with its own
 * motion pair (title_cast_mask); the others are drawn only in fights.  Dural
 * has one set of rigid parts, from slot 6, and no head, face or hands. */
const title_costume title_costumes[TITLE_COSTUME_COUNT] = {
    [0]  = {"AKI", 0,  0, 50, 0x41a},
    [1]  = {"JAC", 1,  3, 50, 0x954},
    [2]  = {"SAR", 2,  0, 50, 0x3f5},
    [3]  = {"KAG", 3,  0, 50, 0x953},
    [4]  = {"LAU", 4,  1, 50, 0x956},
    [5]  = {"JEF", 5,  0, 50, 0x955},
    [6]  = {"PAI", 6,  0, 50, 0x952},
    [7]  = {"WOL", 7,  0, 50, 0x5c8},
    [8]  = {"SUI", 8,  0, 50, 0x177},
    [9]  = {"DUR", 9,  0, TITLE_DURAL_BODY_START, 0x41a},
    [10] = {"TOU", 10, 5, 50, 0x40c},
    [11] = {"AIK", 11, 2, 50, 0x2a9},
    [12] = {"RIK", 12, 4, 50, 0x70c},
    [13] = {"AK2", 0,  0, 50, 0x41a},
    [14] = {"JA2", 1,  0, 50, 0x954},
    [15] = {"SA2", 2,  1, 50, 0x3f5},
    [16] = {"KA2", 3,  2, 50, 0x953},
    [17] = {"LA2", 4,  0, 50, 0x956},
    [18] = {"JE2", 5,  5, 50, 0x955},
    [19] = {"PA2", 6,  4, 50, 0x952},
    [20] = {"WO2", 7,  0, 50, 0x5c8},
    [21] = {"SU2", 8,  3, 50, 0x177},
    [22] = {"DU2", 9,  0, TITLE_DURAL_BODY_START, 0x41a},
    [23] = {"TO2", 10, 0, 50, 0x40c},
    [24] = {"AI2", 11, 0, 50, 0x2a9},
    [25] = {"RI2", 12, 0, 50, 0x70c},
};
static const uint32_t title_cast_mask =
    (1u << 0) | (1u << 1) | (1u << 4) | (1u << 10) | (1u << 11) | (1u << 12) |
    (1u << 15) | (1u << 16) | (1u << 18) | (1u << 19) | (1u << 20) | (1u << 21);

uint32_t vf3_title_head_word(const unsigned char *record)
{
    uint32_t word;
    memcpy(&word, record, sizeof word);
    return SDL_Swap32LE(word);
}

static bool title_face_slot(unsigned slot)
{
    return slot == 1 || slot == 2 || (slot >= 4 && slot < VF3_FACE_SLOT_COUNT);
}

static bool load_title_faces(const char *archive, loaded_asset *faces, size_t rows)
{
    char *path = NULL;
    if (SDL_asprintf(&path, "%s.title-face", archive) < 0)
        return SDL_SetError("cannot allocate opening face track path");
    FILE *file = fopen(path, "rb");
    const int open_error = file ? 0 : errno;
    SDL_free(path);
    if (open_error == ENOENT) {
        fprintf(stderr, "vf3port: opening faces use the static preview (track missing)\n");
        return true;
    }
    if (!file)
        return SDL_SetError("cannot open opening face track: %s", strerror(open_error));
    const size_t size = TITLE_FACE_HEADER_BYTES + rows * TITLE_FACE_ROW_BYTES;
    unsigned char *bytes = malloc(size);
    bool valid = bytes && fread(bytes, 1, size, file) == size && fgetc(file) == EOF &&
        !ferror(file) && !memcmp(bytes, "VF3FACE1", TITLE_FACE_HEADER_BYTES);
    if (fclose(file) != 0)
        valid = false;
    for (size_t at = TITLE_FACE_HEADER_BYTES; valid && at < size; at += 2) {
        const unsigned costume = bytes[at], slot = bytes[at + 1];
        valid = costume < TITLE_COSTUME_COUNT && title_costumes[costume].suffix &&
            (slot == VF3_FACE_HIDDEN || title_face_slot(slot));
    }
    if (!valid) {
        free(bytes);
        return SDL_SetError("invalid opening face track");
    }
    *faces = (loaded_asset){bytes, size};
    return true;
}

bool vf3_title_load_head_parts(const char *archive, loaded_asset *parts)
{
    char *path = NULL;
    if (SDL_asprintf(&path, "%s.title-head", archive) < 0)
        return SDL_SetError("cannot allocate opening head attachment track path");
    FILE *file = fopen(path, "rb");
    const int open_error = file ? 0 : errno;
    SDL_free(path);
    if (open_error == ENOENT) {
        fprintf(stderr, "vf3port: opening head attachments are in preview mode (track missing)\n");
        return true;
    }
    if (!file)
        return SDL_SetError("cannot open opening head attachment track: %s", strerror(open_error));
    const long size = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    bool valid = false;
    if (size > TITLE_HEAD_HEADER_BYTES && size <= 32 * 1024 * 1024 &&
        (size - TITLE_HEAD_HEADER_BYTES) % TITLE_HEAD_RECORD_BYTES == 0 &&
        fseek(file, 0, SEEK_SET) == 0) {
        parts->data = malloc((size_t)size);
        valid = parts->data && fread(parts->data, 1, (size_t)size, file) == (size_t)size &&
                memcmp(parts->data, "VF3HEAD1", TITLE_HEAD_HEADER_BYTES) == 0;
    }
    if (fclose(file) != 0 || !valid)
        return SDL_SetError("invalid opening head attachment track");

    const unsigned char *records = parts->data;
    uint32_t last = TITLE_FIRST_TA;
    for (size_t offset = TITLE_HEAD_HEADER_BYTES; offset < (size_t)size;
         offset += TITLE_HEAD_RECORD_BYTES) {
        const unsigned char *record = records + offset;
        const uint32_t ta = vf3_title_head_word(record);
        const uint32_t part = vf3_title_head_word(record + 4), costume = part >> 16;
        if (ta < last || costume >= SDL_arraysize(title_costumes) ||
            !title_costumes[costume].suffix || (part & 0xffffu) < 17)
            return SDL_SetError("invalid opening head attachment slot");
        for (unsigned word = 0; word < 16; ++word)
            if ((vf3_title_head_word(record + 8 + word * 4) & 0x7f800000u) == 0x7f800000u)
                return SDL_SetError("invalid opening head attachment matrix");
        last = ta;
    }
    parts->size = (size_t)size;
    return true;
}

/* Validates the record framing; node offsets and vertex counts are checked
 * against the POL packages when the panel views are built. */
bool vf3_title_load_cloth_track(const char *archive, loaded_asset *parts)
{
    char *path = NULL;
    if (SDL_asprintf(&path, "%s.title-cloth", archive) < 0)
        return SDL_SetError("cannot allocate opening cloth track path");
    FILE *file = fopen(path, "rb");
    const int open_error = file ? 0 : errno;
    SDL_free(path);
    if (open_error == ENOENT) {
        fprintf(stderr, "vf3port: opening cloth panels are in preview mode (track missing)\n");
        return true;
    }
    if (!file)
        return SDL_SetError("cannot open opening cloth track: %s", strerror(open_error));
    const long length = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    bool valid = false;
    if (length > TITLE_CLOTH_HEADER_BYTES && length <= 64 * 1024 * 1024 &&
        fseek(file, 0, SEEK_SET) == 0) {
        parts->data = malloc((size_t)length);
        valid = parts->data && fread(parts->data, 1, (size_t)length, file) == (size_t)length &&
                memcmp(parts->data, "VF3CLTH1", TITLE_CLOTH_HEADER_BYTES) == 0;
    }
    if (fclose(file) != 0 || !valid)
        return SDL_SetError("invalid opening cloth track");
    const unsigned char *bytes = parts->data;
    uint32_t last = TITLE_FIRST_TA;
    size_t offset = TITLE_CLOTH_HEADER_BYTES;
    while (offset < (size_t)length) {
        if ((size_t)length - offset < TITLE_CLOTH_RECORD_BYTES)
            return SDL_SetError("truncated opening cloth track");
        const uint32_t ta = vf3_title_head_word(bytes + offset);
        const uint32_t costume = vf3_title_head_word(bytes + offset + 4);
        const uint32_t count = vf3_title_head_word(bytes + offset + 16);
        if (ta < last || costume >= SDL_arraysize(title_costumes) ||
            !title_costumes[costume].suffix || !count || count > 4096u ||
            (size_t)length - offset - TITLE_CLOTH_RECORD_BYTES < count * 24u)
            return SDL_SetError("invalid opening cloth record");
        const size_t next = offset + TITLE_CLOTH_RECORD_BYTES + count * 24u;
        for (size_t word = offset + 20; word < next; word += 4)
            if ((vf3_title_head_word(bytes + word) & 0x7f800000u) == 0x7f800000u)
                return SDL_SetError("invalid opening cloth value");
        last = ta;
        offset = next;
    }
    parts->size = (size_t)length;
    return true;
}

uint32_t vf3_title_cloth_record_bytes(const unsigned char *record)
{
    return TITLE_CLOTH_RECORD_BYTES + vf3_title_head_word(record + 16) * 24u;
}

/* Register every node the track draws, chain heads before their successors. */
static bool collect_title_cloth_nodes(const loaded_asset *parts, unsigned costume,
                                      title_cloth_view *cloth)
{
    const unsigned char *bytes = parts->data;
    for (unsigned heads = 0; heads < 2; ++heads) {
        for (size_t offset = TITLE_CLOTH_HEADER_BYTES; offset < parts->size;
             offset += vf3_title_cloth_record_bytes(bytes + offset)) {
            const unsigned char *record = bytes + offset;
            const uint32_t head = vf3_title_head_word(record + 8), node = vf3_title_head_word(record + 12);
            if (vf3_title_head_word(record + 4) != costume || (head == node) != (heads == 0))
                continue;
            unsigned at = 0;
            while (at < cloth->node_count && cloth->nodes[at].node != node)
                ++at;
            if (at < cloth->node_count)
                continue;
            if (at == TITLE_CLOTH_NODES)
                return false;
            cloth->nodes[at].head = head;
            cloth->nodes[at].node = node;
            cloth->nodes[at].count = vf3_title_head_word(record + 16);
            ++cloth->node_count;
        }
    }
    return true;
}

static bool load_title_cloth_view(SDL_Renderer *renderer, const vf3_asset_pack *pack,
    vf3_fighter_raster *raster, const loaded_asset *parts, unsigned costume,
    title_cloth_view *cloth)
{
    if (!parts->size)
        return true;
    if (!collect_title_cloth_nodes(parts, costume, cloth))
        return SDL_SetError("too many opening cloth nodes");
    if (!cloth->node_count)
        return true;
    PolLinkNode links[TITLE_CLOTH_NODES];
    unsigned link_count = 0;
    uint8_t chain = 0;
    for (unsigned i = 0; i < cloth->node_count; ++i) {
        if (cloth->nodes[i].head != cloth->nodes[i].node)
            continue;
        links[link_count++] = (PolLinkNode){cloth->nodes[i].node, TITLE_CLOTH_ROW,
                                            POL_LINK_NEW_CHAIN};
        cloth->nodes[i].chain = chain;
        for (unsigned j = 0; j < cloth->node_count; ++j) {
            if (j == i || cloth->nodes[j].head != cloth->nodes[i].node)
                continue;
            links[link_count++] = (PolLinkNode){cloth->nodes[j].node, TITLE_CLOTH_ROW, 0};
            cloth->nodes[j].chain = chain;
            cloth->nodes[j].base = cloth->nodes[i].count;
        }
        ++chain;
    }
    if (link_count != cloth->node_count)
        return SDL_SetError("opening cloth node without its chain head");
    char pol[16], tex[16];
    snprintf(pol, sizeof pol, "ROB_%s.POL", title_costumes[costume].suffix);
    snprintf(tex, sizeof tex, "ROB_%s.TEX", title_costumes[costume].suffix);
    loaded_asset assets[2] = {{0}};
    const bool loaded = vf3_port_asset_load(pack, pol, &assets[0]) == 0 &&
        vf3_port_asset_load(pack, tex, &assets[1]) == 0 && assets[0].size <= UINT32_MAX &&
        vf3_fighter_view_init_linked(renderer, assets[0].data, (uint32_t)assets[0].size,
            assets[1].data, assets[1].size, raster, links, link_count, &cloth->view) == 0;
    vf3_port_assets_release(assets, SDL_arraysize(assets));
    return loaded || SDL_SetError("cannot load the cloth panels of %s", pol);
}

enum { TITLE_SHADOW_HEADER_BYTES = 8, TITLE_SHADOW_GROUP_BYTES = 8,
       TITLE_SHADOW_TRIANGLE_BYTES = 24 };

/* Groups of PVR modifier-volume faces in the retail 640x480 screen. */
bool vf3_title_load_shadows(const char *archive, loaded_asset *shadows)
{
    char *path = NULL;
    if (SDL_asprintf(&path, "%s.title-shadow", archive) < 0)
        return SDL_SetError("cannot allocate opening shadow track path");
    FILE *file = fopen(path, "rb");
    const int open_error = file ? 0 : errno;
    SDL_free(path);
    if (open_error == ENOENT) {
        fprintf(stderr, "vf3port: opening fighter shadows are in preview mode (track missing)\n");
        return true;
    }
    if (!file)
        return SDL_SetError("cannot open opening shadow track: %s", strerror(open_error));
    const long length = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    bool valid = false;
    if (length > TITLE_SHADOW_HEADER_BYTES && length <= 128 * 1024 * 1024 &&
        fseek(file, 0, SEEK_SET) == 0) {
        shadows->data = malloc((size_t)length);
        valid = shadows->data && fread(shadows->data, 1, (size_t)length, file) == (size_t)length &&
                memcmp(shadows->data, "VF3SHDW1", TITLE_SHADOW_HEADER_BYTES) == 0;
    }
    if (fclose(file) != 0 || !valid)
        return SDL_SetError("invalid opening shadow track");
    const unsigned char *bytes = shadows->data;
    uint32_t last = TITLE_FIRST_TA;
    size_t offset = TITLE_SHADOW_HEADER_BYTES;
    while (offset < (size_t)length) {
        if ((size_t)length - offset < TITLE_SHADOW_GROUP_BYTES)
            return SDL_SetError("truncated opening shadow track");
        const uint32_t ta = vf3_title_head_word(bytes + offset);
        const uint32_t group = vf3_title_head_word(bytes + offset + 4);
        const uint32_t mode = group & 0xffu, count = group >> 8;
        if (ta < last || (mode != 1 && mode != 2) || !count || count >
            ((size_t)length - offset - TITLE_SHADOW_GROUP_BYTES) / TITLE_SHADOW_TRIANGLE_BYTES)
            return SDL_SetError("invalid opening shadow group");
        last = ta;
        offset += TITLE_SHADOW_GROUP_BYTES + (size_t)count * TITLE_SHADOW_TRIANGLE_BYTES;
    }
    shadows->size = (size_t)length;
    return true;
}

/* Darken the stage inside this update's volumes; the fighters draw later.
 * FPU_SHAD_SCALE is 0x180: intensity shadows at 128/256. */
bool vf3_title_draw_shadows(vf3_fighter_raster *raster, const loaded_asset *shadows,
                               uint64_t ta)
{
    const unsigned char *bytes = shadows->data;
    const float scale = raster->height / 480.0f;
    const float left = (raster->width - 640.0f * scale) * 0.5f;
    bool begun = false;
    size_t offset = TITLE_SHADOW_HEADER_BYTES;
    while (offset < shadows->size) {
        const uint32_t frame = vf3_title_head_word(bytes + offset);
        const uint32_t group = vf3_title_head_word(bytes + offset + 4);
        const uint32_t count = group >> 8;
        const unsigned char *triangle = bytes + offset + TITLE_SHADOW_GROUP_BYTES;
        offset += TITLE_SHADOW_GROUP_BYTES + (size_t)count * TITLE_SHADOW_TRIANGLE_BYTES;
        if (frame > ta)
            break;
        if (frame != ta)
            continue;
        if (!begun && vf3_fighter_raster_shadow_begin(raster) != 0)
            return SDL_SetError("cannot allocate the shadow mask");
        begun = true;
        for (uint32_t i = 0; i < count; ++i, triangle += TITLE_SHADOW_TRIANGLE_BYTES) {
            float vertices[3][3];
            for (unsigned v = 0; v < 3; ++v) {
                const uint32_t position = vf3_title_head_word(triangle + v * 8);
                const uint32_t depth = vf3_title_head_word(triangle + v * 8 + 4);
                vertices[v][0] = left + (int16_t)(position & 0xffffu) / 16.0f * scale;
                vertices[v][1] = (int16_t)(position >> 16) / 16.0f * scale;
                memcpy(&vertices[v][2], &depth, sizeof depth);
            }
            vf3_fighter_raster_shadow_triangle(raster, vertices);
        }
        vf3_fighter_raster_shadow_close(raster, (group & 0xffu) == 2);
    }
    if (begun)
        vf3_fighter_raster_shadow_apply(raster, 128.0f / 256.0f);
    return true;
}

/* VF3_RASTER_DUMP=PREFIX writes the depth and shadow mask that
 * tools/raster_probe.py reads; the last frame drawn wins. */
bool vf3_title_load_travel(const char *archive, const vf3_title_data *data, title_cast *cast)
{
    char *path = NULL;
    if (SDL_asprintf(&path, "%s.title-travel", archive) < 0)
        return SDL_SetError("cannot allocate opening travel path");
    FILE *file = fopen(path, "rb");
    const int open_error = file ? 0 : errno;
    SDL_free(path);
    if (open_error == ENOENT) {
        fprintf(stderr, "vf3port: opening positions are in preview mode (%s.title-travel is missing)\n",
                archive);
        return true;
    }
    if (!file)
        return SDL_SetError("cannot open the opening travel track: %s", strerror(open_error));
    const long length = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    bool valid = false;
    if (length > 0 && (size_t)length <= 16u + data->pair_count * (4u + 48u * UINT16_MAX) &&
        fseek(file, 0, SEEK_SET) == 0) {
        const size_t size = (size_t)length;
        cast->travel_data = malloc(size);
        valid = cast->travel_data && fread(cast->travel_data, 1, size, file) == size &&
                vf3_title_travel_open(cast->travel_data, size, data, &cast->travel);
    }
    if (fclose(file) != 0 || !valid)
        return SDL_SetError("invalid opening travel track for %s", archive);
    if (!vf3_title_travel_has_pair_poses(&cast->travel, data->pair_count - 1u))
        fprintf(stderr, "vf3port: opening pairs without recorded poses use the preview motion player\n");
    size_t rows = 0;
    for (size_t pair = 0; pair < data->pair_count; ++pair)
        rows += vf3_title_travel_ticks(&cast->travel, pair);
    return load_title_faces(archive, &cast->faces, rows);
}

/* Each panel is a chain of its own, its two faces sharing the points' order. */
static bool append_fight_cloth_links(const unsigned char *pol, uint32_t size,
    unsigned costume, PolLinkNode *links, uint32_t *count)
{
    uint32_t model;
    unsigned joint;
    for (unsigned i = 0; vf3_fighter_cloth_find(costume, i, &model, &joint); ++i) {
        vf3_fighter_piece piece;
        PolHeader header;
        if (!vf3_fighter_piece_find(costume, model, &piece) || pol_header(pol, size, &header) != 0 ||
            piece.slot >= header.slot_count)
            return false;
        const uint32_t slot = vf3_title_head_word(pol + header.slot_table_offset + piece.slot * 4u);
        if (!slot || (slot & 1u) || slot > size - 4u)
            return false;
        uint32_t node = vf3_title_head_word(pol + slot), flags = POL_LINK_NEW_CHAIN;
        for (unsigned face = 0; node && face < 2; ++face, flags = 0) {
            if (node > size || size - node < 48u)
                return false;
            links[(*count)++] = (PolLinkNode){node, (uint8_t)joint, (uint8_t)flags};
            node = vf3_title_head_word(pol + node + 0x2c);
        }
    }
    return true;
}

static bool load_title_model(SDL_Renderer *renderer, const vf3_asset_pack *pack,
    vf3_fighter_raster *raster, unsigned costume, bool body, bool fight,
    uint32_t face_mask, vf3_fighter_view *view)
{
    char pol[16], tex[16];
    const char *prefix = body ? "ROB" : "MKAO";
    const char *suffix = title_costumes[costume].suffix;
    snprintf(pol, sizeof pol, "%s_%s.POL", prefix, suffix);
    snprintf(tex, sizeof tex, "%s_%s.TEX", prefix, suffix);
    loaded_asset assets[2] = {{0}};
    bool loaded = false;
    if (vf3_port_asset_load(pack, pol, &assets[0]) == 0 &&
        vf3_port_asset_load(pack, tex, &assets[1]) == 0 && assets[0].size <= UINT32_MAX) {
        const uint32_t size = (uint32_t)assets[0].size;
        if (body) {
            PolLinkNode links[POL_FIGHTER_LINK_COUNT + TITLE_CLOTH_NODES];
            uint32_t count = POL_FIGHTER_LINK_COUNT;
            const bool changed = !fight && title_costumes[costume].kind == OPENING_AOI;
            loaded = pol_fighter_links(assets[0].data, size, changed ? OPENING_BODY : 0, links) == 0 &&
                (!fight || append_fight_cloth_links(assets[0].data, size, costume, links, &count)) &&
                vf3_fighter_view_init_linked(renderer, assets[0].data, size, assets[1].data,
                    assets[1].size, raster, links, count, view) == 0;
        } else {
            loaded = vf3_fighter_view_init_faces(renderer, assets[0].data, size,
                assets[1].data, assets[1].size, raster, face_mask, view) == 0;
        }
    }
    vf3_port_assets_release(assets, SDL_arraysize(assets));
    if (!loaded)
        SDL_SetError("cannot load %s and %s", pol, tex);
    if (loaded && title_costumes[costume].kind == TITLE_DURAL_KIND) {
        /* Retail draws the whole of Dural in her own 64x64 texture, environment
         * mapped from the normals, including the meshes whose file names no
         * texture (docs/re/port_engine.md). */
        for (uint32_t i = 0; i < view->scene.mesh_count; ++i) {
            view->scene.meshes[i].texture_index = 0;
            view->scene.meshes[i].normal_texcoord = 1;
        }
    }
    return loaded;
}

bool vf3_port_costume_load(SDL_Renderer *renderer, const vf3_asset_pack *pack,
    vf3_fighter_raster *raster, unsigned costume, uint32_t face_mask, bool fight,
    title_costume_view *view)
{
    if (costume >= TITLE_COSTUME_COUNT || !title_costumes[costume].suffix)
        return SDL_SetError("invalid fighter costume %u", costume);
    if (!load_title_model(renderer, pack, raster, costume, true, fight, 0, &view->body) ||
        (title_costumes[costume].kind != TITLE_DURAL_KIND &&
         !load_title_model(renderer, pack, raster, costume, false, false, face_mask, &view->head)))
        return false;
    view->body_start = !fight && title_costumes[costume].kind == OPENING_AOI ? OPENING_PARTS
                                                                             : title_costumes[costume].body_start;
    view->capacity = (size_t)view->body.scene.mesh_count + view->head.scene.mesh_count;
    view->draws = calloc(view->capacity, sizeof *view->draws);
    return view->draws || SDL_SetError("cannot allocate fighter mesh queue");
}

void vf3_port_costume_free(title_costume_view *view)
{
    free(view->draws);
    vf3_fighter_view_free(&view->head);
    vf3_fighter_view_free(&view->body);
}

bool vf3_title_load_cast(SDL_Renderer *renderer, const vf3_asset_pack *pack,
    vf3_fighter_raster *raster, const vf3_title_data *data, title_cast *cast)
{
    if (data->pair_count != TITLE_PAIR_COUNT || !data->placement_size)
        return SDL_SetError("rebuild vf3_assets.vfa with the opening placement records");
    if (vf3_port_asset_load(pack, "ST0C.CLI", &cast->collision) != 0 ||
        !vf3_stage_heightmap_open(&cast->terrain, 0x0c, cast->collision.data, cast->collision.size))
        return SDL_SetError("cannot load ST0C.CLI");
    if (vf3_port_asset_load(pack, "MOTHEAD.BIN", &cast->motion_events) == -2)
        return SDL_SetError("cannot load MOTHEAD.BIN");
    for (size_t pair = 0; pair < TITLE_PAIR_COUNT; ++pair) {
        loaded_asset *motion = &cast->motions[pair];
        if (vf3_port_asset_load(pack, title_motion_packs[pair], motion) != 0 ||
            motion->size > UINT32_MAX ||
            mt_parse(motion->data, (uint32_t)motion->size, &cast->mt[pair]) != 0)
            return SDL_SetError("cannot load %s", title_motion_packs[pair]);
    }
    uint32_t face_masks[TITLE_COSTUME_COUNT] = {0};
    const unsigned char *faces = cast->faces.data;
    for (size_t at = TITLE_FACE_HEADER_BYTES; at < cast->faces.size; at += 2) {
        if (faces[at + 1] != VF3_FACE_HIDDEN)
            face_masks[faces[at]] |= 1u << faces[at + 1];
    }
    for (size_t i = 0; i < SDL_arraysize(title_costumes); ++i) {
        if (!(title_cast_mask & (UINT32_C(1) << i)))
            continue;
        if (!vf3_port_costume_load(renderer, pack, raster, (unsigned)i, face_masks[i], false,
                                   &cast->costumes[i]) ||
            !load_title_cloth_view(renderer, pack, raster, &cast->cloth_parts, (unsigned)i,
                                   &cast->cloth[i]))
            return false;
    }
    return true;
}

void vf3_title_free_cast(title_cast *cast)
{
    for (size_t i = 0; i < SDL_arraysize(cast->costumes); ++i) {
        vf3_port_costume_free(&cast->costumes[i]);
        vf3_fighter_view_free(&cast->cloth[i].view);
    }
    vf3_port_assets_release(cast->motions, SDL_arraysize(cast->motions));
    vf3_port_assets_release(&cast->collision, 1);
    vf3_port_assets_release(&cast->motion_events, 1);
    vf3_port_assets_release(&cast->head_parts, 1);
    vf3_port_assets_release(&cast->cloth_parts, 1);
    vf3_port_assets_release(&cast->shadows, 1);
    vf3_port_assets_release(&cast->faces, 1);
    free(cast->travel_data);
}

