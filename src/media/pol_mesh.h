/* Naomi-style mesh records embedded in VF3tb POL packages.
 * The reader is clean-room C and owns no input bytes. */
#ifndef VF3_POL_MESH_H
#define VF3_POL_MESH_H

#include <stdint.h>

/* A mesh may explicitly have no texture. The all-ones value is distinct from
 * every valid descriptor index and is passed through to the native renderer. */
#define POL_TEXTURE_NONE UINT32_MAX
#define POL_MATERIAL_ALPHA_BILINEAR 0x94002440u

typedef struct {
    float x, y, z;
    float nx, ny, nz;
    float u, v;
    uint8_t attachment;
    uint16_t source; /* linked vertex index within its chain */
} PolMeshVertex;

typedef struct {
    uint32_t slot_index;
    uint32_t texture_index;
    uint32_t first_index;
    uint32_t index_count;
    uint32_t flags;
    float center[3];
    float radius;
    float color[3];
    uint8_t linked;
    uint8_t attachment;
    uint8_t normal_texcoord;
    uint8_t chain; /* linked chain ordinal, counted from POL_LINK_NEW_CHAIN */
} PolMesh;

/* One node of a fighter's first display pass. A negative strip index can
 * refer to vertices from a previous node in this sequence. */
typedef struct {
    uint32_t node_offset;
    uint8_t attachment;
    uint8_t queue_flags;
} PolLinkNode;

enum {
    POL_LINK_POP_BEFORE = 1u,
    POL_LINK_PUSH_BEFORE = 2u,
    POL_LINK_PUSH_AFTER = 4u,
    /* Restart vertex and material indexing, as for a separate cloth panel. */
    POL_LINK_NEW_CHAIN = 8u,
    POL_FIGHTER_LINK_COUNT = 13u
};

/* One tagged POL slot payload. Keep this boundary after decoding: fighter
 * packages contain several independently indexed model payloads, and flattening
 * them loses the IDs needed by native part selection and pose application. */
typedef struct {
    uint32_t slot_index;
    uint32_t file_start;
    uint32_t file_end;
    uint32_t first_mesh;
    uint32_t mesh_count;
} PolModel;

typedef struct {
    PolMeshVertex *vertices;
    uint32_t vertex_count;
    uint32_t *indices;
    uint32_t index_count;
    uint8_t *triangle_cull; /* one ISP cull mode per triangle */
    PolMesh *meshes;
    uint32_t mesh_count;
    PolModel *models;
    uint32_t model_count;
} PolScene;

/* Parse every tagged model in a POL package. Vertices are shared by their
 * backward-reference records; indices describe triangle lists and strips.
 * Returns 0 on success, -1 for bad arguments, -2 for malformed data, -3 for
 * allocation failure, and -4 for an unresolved backward vertex reference. */
int pol_scene_parse(const void *data, uint32_t size, PolScene *out);
/* Read the indexed body nodes of a fighter POL, which are rooted in slot zero;
 * Aoi has a second body, for the opening, in slot 63. The
 * returned offsets can be passed to pol_scene_parse_linked. */
int pol_fighter_links(const void *data, uint32_t size, uint32_t root,
                      PolLinkNode out[POL_FIGHTER_LINK_COUNT]);
/* Compute the projected-normal UVs used by index-only fighter strips,
 * including the truncation to two halves of float32 words. */
void pol_normal_texcoord(const PolMeshVertex *vertex, const float model_view[16],
                         float normal_scale, float uv[2]);
int pol_scene_parse_linked(const void *data, uint32_t size,
                           const PolLinkNode *nodes, uint32_t node_count,
                           PolScene *out);
void pol_scene_free(PolScene *scene);

#endif
