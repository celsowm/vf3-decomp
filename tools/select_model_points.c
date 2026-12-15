/* Export POL vertex coordinates and UV keys for select_screen_data.py. */
#include "pol_mesh.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int main(int argc, char **argv)
{
    FILE *file;
    if (argc != 2 || !(file = fopen(argv[1], "rb")))
        return 1;
    const long size = fseek(file, 0, SEEK_END) == 0 ? ftell(file) : -1;
    rewind(file);
    void *bytes = size > 0 ? malloc((size_t)size) : NULL;
    const int read = bytes && fread(bytes, 1, (size_t)size, file) == (size_t)size;
    fclose(file);
    PolScene scene = {0};
    const int parsed = read && pol_scene_parse(bytes, (uint32_t)size, &scene) == 0;
    free(bytes);
    if (!parsed)
        return 1;

    for (uint32_t i = 0; i < scene.mesh_count; ++i) {
        const PolMesh *mesh = &scene.meshes[i];
        for (uint32_t j = mesh->first_index; j < mesh->first_index + mesh->index_count; ++j) {
            const PolMeshVertex *vertex = &scene.vertices[scene.indices[j]];
            unsigned u, v;
            memcpy(&u, &vertex->u, sizeof u);
            memcpy(&v, &vertex->v, sizeof v);
            printf("%u %u %08x %.9g %.9g %.9g %.9g %.9g %.9g\n", mesh->slot_index,
                   mesh->texture_index, (u & 0xffff0000u) | (v >> 16),
                   vertex->x, vertex->y, vertex->z, vertex->nx, vertex->ny, vertex->nz);
        }
    }
    pol_scene_free(&scene);
    return 0;
}
