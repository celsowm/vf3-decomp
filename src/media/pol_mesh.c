#include "pol_mesh.h"

#include "pol.h"

#include <stdlib.h>
#include <string.h>

enum { POL_MODEL_HEADER_BYTES = 0x18, POL_MESH_HEADER_BYTES = 0x50,
       POL_POLYGON_HEADER_BYTES = 8, POL_VERTEX_A_BYTES = 0x20,
       POL_VERTEX_B_BYTES = 8 };

typedef struct {
    uint32_t file_offset;
    uint32_t vertex_index;
} PolSourceVertex;

typedef struct {
    PolScene scene;
    PolSourceVertex *sources;
    uint32_t source_count;
    uint32_t source_capacity;
    uint32_t vertex_capacity;
    uint32_t index_capacity;
    uint32_t cull_capacity;
    uint32_t mesh_capacity;
    uint32_t model_capacity;
} PolBuild;

static uint32_t rd32(const uint8_t *p)
{
    return (uint32_t)p[0] | ((uint32_t)p[1] << 8) |
           ((uint32_t)p[2] << 16) | ((uint32_t)p[3] << 24);
}

static uint16_t rd16(const uint8_t *p)
{
    return (uint16_t)((uint16_t)p[0] | ((uint16_t)p[1] << 8));
}

static float rdf32(const uint8_t *p)
{
    const uint32_t bits = rd32(p);
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

static int finite_word(uint32_t bits)
{
    return (bits & 0x7f800000u) != 0x7f800000u;
}

static int nan_word(uint32_t bits)
{
    return (bits & 0x7f800000u) == 0x7f800000u &&
           (bits & 0x007fffffu) != 0;
}

static int grow_array(void **memory, uint32_t *capacity, uint32_t needed,
                      size_t element_size)
{
    uint32_t next;
    void *grown;
    if (needed <= *capacity)
        return 1;
    if (element_size == 0 || (uint64_t)needed * element_size > SIZE_MAX)
        return 0;
    next = *capacity ? *capacity : 64u;
    while (next < needed) {
        if (next > UINT32_MAX / 2u) {
            next = needed;
            break;
        }
        next *= 2u;
    }
    if ((uint64_t)next * element_size > SIZE_MAX)
        next = needed;
    grown = realloc(*memory, (size_t)next * element_size);
    if (!grown)
        return 0;
    *memory = grown;
    *capacity = next;
    return 1;
}

static int source_find(const PolBuild *b, uint32_t file_offset,
                       uint32_t *vertex_index)
{
    uint32_t lo = 0, hi = b->source_count;
    while (lo < hi) {
        const uint32_t mid = lo + (hi - lo) / 2u;
        if (b->sources[mid].file_offset < file_offset)
            lo = mid + 1u;
        else
            hi = mid;
    }
    if (lo == b->source_count || b->sources[lo].file_offset != file_offset)
        return 0;
    *vertex_index = b->sources[lo].vertex_index;
    return 1;
}

static int source_add(PolBuild *b, uint32_t file_offset,
                      uint32_t vertex_index)
{
    if (b->source_count &&
        file_offset <= b->sources[b->source_count - 1u].file_offset)
        return 0;
    if (b->source_count == UINT32_MAX ||
        !grow_array((void **)&b->sources, &b->source_capacity,
                    b->source_count + 1u, sizeof *b->sources))
        return -1;
    b->sources[b->source_count].file_offset = file_offset;
    b->sources[b->source_count].vertex_index = vertex_index;
    ++b->source_count;
    return 1;
}

static int append_vertex(PolBuild *b, const uint8_t *data,
                         uint32_t record_offset, uint32_t *vertex_index)
{
    PolMeshVertex v = {0};
    const uint8_t *p = data + record_offset;
    const uint32_t words[8] = {
        rd32(p), rd32(p + 4), rd32(p + 8), rd32(p + 12),
        rd32(p + 16), rd32(p + 20), rd32(p + 24), rd32(p + 28)
    };
    /* A full SH-4 default-NaN triplet marks an undefined normal in the
     * tagged mesh. Keep its position and UVs and use a zero normal. */
    const int undefined_normal = words[3] == 0x7fbfffffu && words[4] == 0x7fbfffffu &&
                                 words[5] == 0x7fbfffffu;
    int map_rc;
    for (uint32_t i = 0; i < 8; ++i)
        if (!finite_word(words[i]) && !(undefined_normal && i >= 3 && i <= 5))
            return -2;
    v.x = rdf32(p);
    v.y = rdf32(p + 4);
    v.z = rdf32(p + 8);
    if (!undefined_normal) {
        v.nx = rdf32(p + 12);
        v.ny = rdf32(p + 16);
        v.nz = rdf32(p + 20);
    }
    v.u = rdf32(p + 24);
    v.v = rdf32(p + 28);
    if (b->scene.vertex_count == UINT32_MAX ||
        !grow_array((void **)&b->scene.vertices, &b->vertex_capacity,
                    b->scene.vertex_count + 1u,
                    sizeof *b->scene.vertices))
        return -3;
    *vertex_index = b->scene.vertex_count;
    b->scene.vertices[b->scene.vertex_count++] = v;
    map_rc = source_add(b, record_offset, *vertex_index);
    if (map_rc <= 0)
        return map_rc < 0 ? -3 : -2;
    return 0;
}

static int append_reference(PolBuild *b, const uint8_t *data,
                            uint32_t record_offset, uint32_t *vertex_index)
{
    const uint32_t pointer = rd32(data + record_offset + 4u);
    const uint32_t back = 0xfffffff8u - pointer;
    uint32_t target, map_rc;
    if (pointer >= 0xfffffff8u || back == 0 || back > record_offset)
        return -4;
    target = record_offset - back;
    if (!source_find(b, target, vertex_index))
        return -4;
    map_rc = source_add(b, record_offset, *vertex_index);
    if (map_rc <= 0)
        return map_rc < 0 ? -3 : -2;
    return 0;
}

static int append_triangle(PolBuild *b, uint32_t a, uint32_t c, uint32_t d, uint8_t cull)
{
    if (a == c || c == d || a == d)
        return 0;
    if (a >= b->scene.vertex_count || c >= b->scene.vertex_count || d >= b->scene.vertex_count)
        return -2;
    const uint32_t start = b->scene.index_count;
    if (start > UINT32_MAX - 3u ||
        !grow_array((void **)&b->scene.indices, &b->index_capacity, start + 3u,
                    sizeof *b->scene.indices) ||
        !grow_array((void **)&b->scene.triangle_cull, &b->cull_capacity, start / 3u + 1u,
                    sizeof *b->scene.triangle_cull))
        return -3;
    b->scene.indices[start] = a;
    b->scene.indices[start + 1u] = c;
    b->scene.indices[start + 2u] = d;
    b->scene.triangle_cull[start / 3u] = cull;
    b->scene.index_count += 3u;
    return 0;
}

static int append_mesh(PolBuild *b, const uint8_t *header,
                       uint32_t slot_index, uint32_t *mesh_index)
{
    PolMesh mesh;
    static const uint8_t float_offsets[] = {
        0x10, 0x14, 0x18, 0x1c, 0x30, 0x34, 0x38
    };
    for (size_t i = 0; i < sizeof float_offsets; ++i)
        if (!finite_word(rd32(header + float_offsets[i])))
            return -2;
    if (b->scene.mesh_count == UINT32_MAX ||
        !grow_array((void **)&b->scene.meshes, &b->mesh_capacity,
                    b->scene.mesh_count + 1u, sizeof *b->scene.meshes))
        return -3;
    memset(&mesh, 0, sizeof mesh);
    mesh.slot_index = slot_index;
    mesh.flags = rd32(header + 8);
    mesh.texture_index = rd32(header + 0x20);
    mesh.first_index = b->scene.index_count;
    mesh.center[0] = rdf32(header + 0x10);
    mesh.center[1] = rdf32(header + 0x14);
    mesh.center[2] = rdf32(header + 0x18);
    mesh.radius = rdf32(header + 0x1c);
    mesh.color[0] = rdf32(header + 0x30);
    mesh.color[1] = rdf32(header + 0x34);
    mesh.color[2] = rdf32(header + 0x38);
    *mesh_index = b->scene.mesh_count;
    b->scene.meshes[b->scene.mesh_count++] = mesh;
    return 0;
}

static int parse_mesh_data(PolBuild *b, const uint8_t *data, uint32_t size,
                           uint32_t mesh_off, uint32_t data_off,
                           uint32_t data_len, uint32_t slot_index,
                           uint32_t texture_count)
{
    const uint32_t data_end = data_off + data_len;
    uint32_t mesh_index, pos;
    int rc;
    if (data_end < data_off || data_end > size || data_len == 0)
        return -2;
    const uint32_t texture_index = rd32(data + mesh_off + 0x20);
    if (texture_index != POL_TEXTURE_NONE && texture_index >= texture_count)
        return -2;
    rc = append_mesh(b, data + mesh_off, slot_index, &mesh_index);
    if (rc != 0)
        return rc;
    for (pos = data_off; pos < data_end;) {
        if (data_end - pos < POL_POLYGON_HEADER_BYTES)
            return -2;
        const uint32_t type = rd32(data + pos);
        const uint32_t count = rd32(data + pos + 4u);
        /* Retail submits every 3D polygon with ISP cull mode 2 or 3, chosen by
         * polygon bit 0 (TA words 0x93... and 0x9b...). */
        const uint8_t cull = (uint8_t)(2u | (type & 1u));
        const uint64_t vertex_count64 = (uint64_t)count *
                                         ((type & 8u) ? 3u : 1u);
        uint32_t *polygon_vertices;
        uint32_t vertex_count;
        pos += POL_POLYGON_HEADER_BYTES;
        if (vertex_count64 > UINT32_MAX ||
            vertex_count64 > (data_end - pos) / POL_VERTEX_B_BYTES)
            return -2;
        vertex_count = (uint32_t)vertex_count64;
        if (vertex_count) {
            if ((uint64_t)vertex_count * sizeof *polygon_vertices > SIZE_MAX)
                return -3;
            polygon_vertices = (uint32_t *)malloc((size_t)vertex_count *
                                                    sizeof *polygon_vertices);
            if (!polygon_vertices)
                return -3;
        } else {
            polygon_vertices = NULL;
        }
        for (uint32_t i = 0; i < vertex_count; ++i) {
            const uint32_t remaining = data_end - pos;
            const int is_reference = remaining >= POL_VERTEX_B_BYTES &&
                                     nan_word(rd32(data + pos + 4u));
            if (is_reference) {
                rc = append_reference(b, data, pos, &polygon_vertices[i]);
                if (rc != 0) {
                    free(polygon_vertices);
                    return rc;
                }
                pos += POL_VERTEX_B_BYTES;
            } else {
                if (remaining < POL_VERTEX_A_BYTES) {
                    free(polygon_vertices);
                    return -2;
                }
                rc = append_vertex(b, data, pos, &polygon_vertices[i]);
                if (rc != 0) {
                    free(polygon_vertices);
                    return rc;
                }
                pos += POL_VERTEX_A_BYTES;
            }
        }
        if (type & 8u) {
            for (uint32_t i = 0; i < vertex_count; i += 3u) {
                rc = append_triangle(b, polygon_vertices[i],
                                     polygon_vertices[i + 1u],
                                     polygon_vertices[i + 2u], cull);
                if (rc != 0) {
                    free(polygon_vertices);
                    return rc;
                }
            }
        } else {
            for (uint32_t i = 2; i < vertex_count; ++i) {
                const uint32_t a = (i & 1u) ? polygon_vertices[i - 1u]
                                            : polygon_vertices[i - 2u];
                const uint32_t c = (i & 1u) ? polygon_vertices[i - 2u]
                                            : polygon_vertices[i - 1u];
                rc = append_triangle(b, a, c, polygon_vertices[i], cull);
                if (rc != 0) {
                    free(polygon_vertices);
                    return rc;
                }
            }
        }
        free(polygon_vertices);
    }
    if (pos != data_end)
        return -2;
    b->scene.meshes[mesh_index].index_count =
        b->scene.index_count - b->scene.meshes[mesh_index].first_index;
    return 0;
}

static int parse_model(PolBuild *b, const uint8_t *data, uint32_t size,
                       const PolSlotSpan *span, uint32_t texture_count)
{
    uint32_t pos, model_index;
    if (span->start > span->end || span->end > size ||
        span->end - span->start < POL_MODEL_HEADER_BYTES + 8u)
        return -2;
    if (b->scene.model_count == UINT32_MAX ||
        !grow_array((void **)&b->scene.models, &b->model_capacity,
                    b->scene.model_count + 1u, sizeof *b->scene.models))
        return -3;
    model_index = b->scene.model_count;
    memset(&b->scene.models[model_index], 0,
           sizeof b->scene.models[model_index]);
    b->scene.models[model_index].slot_index = span->slot_index;
    b->scene.models[model_index].file_start = span->start;
    b->scene.models[model_index].file_end = span->end;
    b->scene.models[model_index].first_mesh = b->scene.mesh_count;
    pos = span->start + POL_MODEL_HEADER_BYTES;
    while (pos <= span->end && span->end - pos >= 8u) {
        const uint32_t marker = rd32(data + pos);
        if (marker == 0) {
            pos += 8u; /* model end: zero word followed by its vertex total */
            for (; pos < span->end; ++pos)
                if (data[pos] != 0)
                    return -2;
            b->scene.models[model_index].mesh_count =
                b->scene.mesh_count - b->scene.models[model_index].first_mesh;
            ++b->scene.model_count;
            return 0;
        }
        if (span->end - pos < POL_MESH_HEADER_BYTES)
            return -2;
        {
            const uint32_t vertex_bytes = rd32(data + pos + 0x4cu);
            const uint32_t vertex_data = pos + POL_MESH_HEADER_BYTES;
            int rc;
            if (vertex_data < pos || vertex_bytes > span->end - vertex_data)
                return -2;
            rc = parse_mesh_data(b, data, size, pos, vertex_data,
                                 vertex_bytes, span->slot_index,
                                 texture_count);
            if (rc != 0)
                return rc;
            pos = vertex_data + vertex_bytes;
        }
    }
    return -2; /* tagged spans must terminate with the 8-byte model end */
}

void pol_scene_free(PolScene *scene)
{
    if (!scene)
        return;
    free(scene->vertices);
    free(scene->indices);
    free(scene->triangle_cull);
    free(scene->meshes);
    free(scene->models);
    memset(scene, 0, sizeof *scene);
}

int pol_fighter_links(const void *vdata, uint32_t size, uint32_t root,
                      PolLinkNode out[POL_FIGHTER_LINK_COUNT])
{
    const uint8_t *data = vdata;
    PolHeader header;
    if (!data || !out)
        return -1;
    if (pol_header(data, size, &header) != 0 || root >= header.slot_count ||
        header.slot_table_offset < 0x30 || header.slot_table_offset > size ||
        header.slot_count > (size - header.slot_table_offset) / 4u)
        return -2;
    const uint32_t slot = rd32(data + header.slot_table_offset + root * 4u);
    if (slot < 0x30 || (slot & 3u) || slot > size - 4u)
        return -2;
    uint32_t node = rd32(data + slot);
    uint32_t sibling = 0;
    PolLinkNode links[POL_FIGHTER_LINK_COUNT];
    static const uint8_t attachments[POL_FIGHTER_LINK_COUNT] = {
        0, 2, 3, 4, 6, 7, 8, 10, 11, 12, 13, 15, 16
    };
    for (unsigned i = 0; i < POL_FIGHTER_LINK_COUNT; ++i) {
        const uint8_t row = attachments[i];
        if (!node || (node & 3u) || size < 52u || node > size - 52u ||
            (i && node <= links[i - 1].node_offset))
            return -2;
        const uint32_t record = rd32(data + node + 4u);
        if (!record || (record & 3u) || record > size - 32u)
            return -2;

        uint8_t flags = 0;
        if (row == 2 || row == 6 || row == 10 || row == 15)
            flags |= POL_LINK_POP_BEFORE;
        if (row == 2 || row == 6)
            flags |= POL_LINK_PUSH_BEFORE;
        if (row == 0 || row == 11)
            flags |= POL_LINK_PUSH_AFTER;
        links[i] = (PolLinkNode){node, row, flags};

        if (row == 2 || row == 6 || row == 12)
            sibling = rd32(data + node + 48u);
        node = row == 4 || row == 8 || row == 13 ? sibling : rd32(data + node + 44u);
    }
    memcpy(out, links, sizeof links);
    return 0;
}

void pol_normal_texcoord(const PolMeshVertex *vertex, const float model_view[16],
                         float normal_scale, float uv[2])
{
    const float uv_scale = 0.5f / normal_scale;
    for (unsigned axis = 0; axis < 2; ++axis) {
        const float rotated = model_view[axis] * vertex->nx +
            model_view[4 + axis] * vertex->ny + model_view[8 + axis] * vertex->nz;
        const float value = (rotated + normal_scale) * uv_scale;
        uint32_t bits;
        memcpy(&bits, &value, sizeof bits);
        bits &= 0xffff0000u;
        memcpy(&uv[axis], &bits, sizeof bits);
    }
}

/* Signed indices address the current record's vertex queue. Opcode 0x11
 * carries UV halfwords scaled by command 0x0b. Opcode 0x13 supplies only
 * indices, with UVs evaluated from the source normals at draw time. */
static int parse_link_strips(PolBuild *b, const uint8_t *commands,
    uint32_t bytes, uint32_t base, const PolMeshVertex *sources,
    uint32_t source_count, const uint8_t *materials, uint32_t material_count,
    uint32_t texture_count, PolMesh prototype)
{
    if (bytes < 16u || rd32(commands) != 0x0008000eu)
        return -2;
    uint32_t pos = 16;
    while (bytes - pos >= 2u) {
        const uint16_t opcode = rd16(commands + pos);
        if (opcode == 0x8000u)
            return 0;
        if (opcode == 0) {
            pos += 2u;
            continue;
        }
        /* Shun's face resets polygon-list state before the next strip batch. */
        if (opcode == 0x0eu && bytes - pos >= 16u &&
            rd32(commands + pos) == 0x0008000eu) {
            pos += 16u;
            continue;
        }
        if (opcode == 0x1bu) {
            if (bytes - pos < 4u)
                return -2;
            const int16_t payload = (int16_t)rd16(commands + pos + 2);
            if (payload < 0 || (uint32_t)payload > bytes - pos - 4u || payload % 2)
                return -2;
            pos += 4u + (uint32_t)payload;
            continue;
        }
        /* Where a limb of Aoi's opening body has no skin there is one tiny
         * triangle without a texture, to hold the place. */
        if (bytes - pos >= 24u && rd32(commands + pos) == 0x00100002u &&
            rd16(commands + pos + 20) == 0x10u) {
            const uint32_t payload = rd16(commands + pos + 22);
            if (payload > bytes - pos - 24u || payload % 2u)
                return -2;
            pos += 24u + payload;
            continue;
        }
        /* 0x00100003 opens the cloth panels' strips; same record layout. */
        if (bytes - pos < 30u || (rd32(commands + pos) & ~1u) != 0x00100002u ||
            rd16(commands + pos + 20) != 9)
            return -2;
        const uint32_t material = rd16(commands + pos + 22);
        if (material >= material_count)
            return -2;
        PolMesh mesh = prototype;
        mesh.flags = rd32(commands + pos + 12);
        mesh.texture_index = rd32(materials + material * 12u);
        mesh.first_index = b->scene.index_count;
        if (mesh.texture_index >= texture_count)
            return -2;
        pos += 24u;
        float uv_scale = 0.0f;
        uint32_t stride = 2u;
        if (rd16(commands + pos) == 0x0bu) {
            if (bytes - pos < 10u || !rd16(commands + pos + 2) ||
                rd16(commands + pos + 4) != 0x11u)
                return -2;
            uv_scale = 1.0f / rd16(commands + pos + 2);
            stride = 6u;
            pos += 4u;
        } else if (rd16(commands + pos) != 0x13u) {
            return -2;
        }
        mesh.normal_texcoord = stride == 2u;
        const uint32_t strip_count = rd16(commands + pos + 4);
        pos += 6u;
        for (uint32_t strip = 0; strip < strip_count; ++strip) {
            if (bytes - pos < 2u)
                return -2;
            const int length = (int16_t)rd16(commands + pos);
            const uint32_t count = (uint32_t)abs(length);
            pos += 2;
            if (count == 0 || count > (bytes - pos) / stride ||
                count > UINT32_MAX - b->scene.vertex_count)
                return -2;
            const uint32_t first = b->scene.vertex_count;
            if (!grow_array((void **)&b->scene.vertices, &b->vertex_capacity,
                            first + count, sizeof *b->scene.vertices))
                return -3;
            for (uint32_t i = 0; i < count; ++i, pos += stride) {
                const int64_t index = (int64_t)base + (int16_t)rd16(commands + pos);
                if (index < 0 || index >= source_count)
                    return -2;
                PolMeshVertex vertex = sources[index];
                vertex.source = (uint16_t)index;
                if (!mesh.normal_texcoord) {
                    vertex.u = (int16_t)rd16(commands + pos + 2) * uv_scale;
                    vertex.v = (int16_t)rd16(commands + pos + 4) * uv_scale;
                }
                b->scene.vertices[b->scene.vertex_count++] = vertex;
                if (i >= 2u) {
                    const uint32_t swap = (i & 1u) ^ (length < 0);
                    /* Retail culls linked strips on the CPU (0x0C056962..0x0C056A0C);
                     * with this winding the back faces are those of ISP mode 3. */
                    const int rc = append_triangle(b, first + i - 2u + swap,
                                                  first + i - 1u - swap, first + i, 3);
                    if (rc != 0)
                        return rc;
                }
            }
        }
        mesh.index_count = b->scene.index_count - mesh.first_index;
        if (!mesh.index_count)
            return -2;
        if (b->scene.mesh_count == UINT32_MAX ||
            !grow_array((void **)&b->scene.meshes, &b->mesh_capacity,
                        b->scene.mesh_count + 1u, sizeof *b->scene.meshes))
            return -3;
        b->scene.meshes[b->scene.mesh_count++] = mesh;
    }
    return -2;
}

static int parse_link_node(PolBuild *b, const uint8_t *data, uint32_t size,
    uint32_t texture_count, const PolLinkNode *node, PolMeshVertex **sources,
    uint32_t *count, uint32_t *capacity, const uint8_t **materials,
    uint32_t *material_count, uint8_t chain)
{
    if (node->node_offset > size || size - node->node_offset < 8u)
        return -2;
    const uint32_t record = rd32(data + node->node_offset + 4u);
    if (record > size || size - record < 32u)
        return -2;
    const uint32_t vertices = rd32(data + record + 4u);
    const uint32_t vertex_count = rd32(data + record + 8u);
    const uint32_t commands = rd32(data + record + 12u);
    if (vertices > size || vertex_count > (size - vertices) / 24u ||
        commands >= vertices || vertex_count > UINT32_MAX - *count)
        return -2;
    const uint32_t base = *count;
    if (!grow_array((void **)sources, capacity, base + vertex_count, sizeof **sources))
        return -3;
    for (uint32_t i = 0; i < vertex_count; ++i) {
        const uint8_t *p = data + vertices + i * 24u;
        for (unsigned word = 0; word < 6; ++word)
            if (!finite_word(rd32(p + 4u * word)))
                return -2;
        (*sources)[base + i] = (PolMeshVertex){
            rdf32(p), rdf32(p + 4), rdf32(p + 8),
            rdf32(p + 12), rdf32(p + 16), rdf32(p + 20), 0, 0, node->attachment
        };
    }
    *count += vertex_count;
    if (base == 0) {
        if (commands < 8u)
            return -2;
        const uint32_t table = rd32(data + commands - 8u);
        *material_count = rd32(data + commands - 4u);
        if (table > size || *material_count > (size - table) / 12u)
            return -2;
        *materials = data + table;
    }
    const PolMesh mesh = {
        .slot_index = UINT32_MAX,
        .center = {rdf32(data + record + 16), rdf32(data + record + 20),
                   rdf32(data + record + 24)},
        .linked = 1,
        .attachment = node->attachment,
        .chain = chain,
    };
    return parse_link_strips(b, data + commands, vertices - commands,
                             base, *sources, *count, *materials, *material_count,
                             texture_count, mesh);
}

int pol_scene_parse_linked(const void *vdata, uint32_t size,
    const PolLinkNode *nodes, uint32_t node_count, PolScene *out)
{
    const uint8_t *data = (const uint8_t *)vdata;
    PolBuild build;
    PolHeader header;
    PolSlotSpan *spans = NULL;
    uint32_t span_count = 0;
    int rc;
    if (!data || !out || (!nodes && node_count))
        return -1;
    memset(out, 0, sizeof *out);
    memset(&build, 0, sizeof build);
    if (pol_header(data, size, &header) != 0)
        return -2;
    rc = pol_slot_spans(data, size, NULL, 0, &span_count);
    if (rc != (span_count ? -2 : 0))
        return -2;
    if ((uint64_t)span_count * sizeof *spans > SIZE_MAX)
        return -3;
    if (span_count) {
        spans = malloc((size_t)span_count * sizeof *spans);
        if (!spans)
            return -3;
    }
    rc = pol_slot_spans(data, size, spans, span_count, &span_count);
    if (rc != 0) {
        free(spans);
        return -2;
    }
    for (uint32_t i = 0; i < span_count; ++i) {
        rc = parse_model(&build, data, size, &spans[i], header.texture_count);
        if (rc != 0)
            break;
    }
    free(spans);
    free(build.sources);
    PolMeshVertex *link_sources = NULL;
    uint32_t link_count = 0, link_capacity = 0;
    uint32_t queue_stack[48];
    unsigned queue_depth = 0;
    uint32_t material_count = 0;
    const uint8_t *materials = NULL;
    uint8_t chain = 0;
    for (uint32_t i = 0; rc == 0 && i < node_count; ++i) {
        const unsigned flags = nodes[i].queue_flags;
        if (flags & POL_LINK_NEW_CHAIN) {
            chain = (uint8_t)(i ? chain + 1u : 0u);
            link_count = 0;
        }
        if (flags & POL_LINK_POP_BEFORE) {
            if (!queue_depth) {
                rc = -2;
                break;
            }
            link_count = queue_stack[--queue_depth];
        }
        if (flags & POL_LINK_PUSH_BEFORE) {
            if (queue_depth == sizeof queue_stack / sizeof queue_stack[0]) {
                rc = -2;
                break;
            }
            queue_stack[queue_depth++] = link_count;
        }
        rc = parse_link_node(&build, data, size, header.texture_count, &nodes[i],
                             &link_sources, &link_count, &link_capacity, &materials,
                             &material_count, chain);
        if (rc == 0 && (flags & POL_LINK_PUSH_AFTER)) {
            if (queue_depth == sizeof queue_stack / sizeof queue_stack[0]) {
                rc = -2;
                break;
            }
            queue_stack[queue_depth++] = link_count;
        }
    }
    free(link_sources);
    if (rc != 0) {
        pol_scene_free(&build.scene);
        return rc;
    }
    *out = build.scene;
    return 0;
}

int pol_scene_parse(const void *data, uint32_t size, PolScene *out)
{
    return pol_scene_parse_linked(data, size, NULL, 0, out);
}
