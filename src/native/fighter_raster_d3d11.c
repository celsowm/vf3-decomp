/* Compute rasterizer on the same D3D11 device as SDL's compositor. */
#define COBJMACROS
#include <d3d11.h>
#include <d3dcompiler.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "fighter_raster_d3d11.h"

static const unsigned char shader_source[] = {
#include "vf3_compute_shader.inc"
};

enum { TILE_SIZE = 16 };
enum { DRAW, SHADOW_TRIANGLE, SHADOW_CLOSE, SHADOW_APPLY, SHADOW_BEGIN };

typedef struct {
    float a[4], b[4], c[4], uv01[4], uv2[2];
    uint32_t texture_base, flags;
    float alpha[4];
    uint32_t tex_width, tex_height, type, unused;
} raster_command;

typedef struct {
    unsigned x0, y0, x1, y1;
} tile_bounds;

typedef struct {
    uint32_t begin, end;
} tile_range;

typedef struct {
    const vf3_fighter_texture *texture;
    uint32_t base;
} texture_entry;

typedef struct {
    ID3D11Buffer *buffer;
    ID3D11ShaderResourceView *view;
    size_t capacity;
} shader_buffer;

typedef struct {
    uint32_t width, height, tiles_x, fog_color;
    float density;
    uint32_t padding[3], fog_table[132];
} frame_constants;

struct vf3_d3d11_raster {
    ID3D11Device *device; /* Borrowed from SDL. */
    ID3D11DeviceContext *context;
    ID3D11ComputeShader *shader;
    ID3D11Texture2D *output;
    ID3D11UnorderedAccessView *uav;
    ID3D11Buffer *constants;
    SDL_Texture *texture;
    ID3D11Texture2D *sdl_texture; /* Borrowed from texture. */
    shader_buffer commands_gpu, tiles_gpu, refs_gpu, texels_gpu;
    raster_command *commands;
    tile_bounds *bounds;
    tile_range *tiles;
    uint32_t *refs, *texels;
    texture_entry *textures;
    size_t count, command_capacity, bounds_capacity, ref_capacity;
    size_t texel_count, texel_capacity, texture_count, texture_capacity;
    unsigned width, height, tiles_x, tiles_y;
    bool dirty_textures, failed;
};

static void release_buffer(shader_buffer *buffer)
{
    if (buffer->view) ID3D11ShaderResourceView_Release(buffer->view);
    if (buffer->buffer) ID3D11Buffer_Release(buffer->buffer);
    *buffer = (shader_buffer){0};
}

void vf3_d3d11_raster_destroy(vf3_d3d11_raster *gpu)
{
    if (!gpu) return;
    release_buffer(&gpu->commands_gpu);
    release_buffer(&gpu->tiles_gpu);
    release_buffer(&gpu->refs_gpu);
    release_buffer(&gpu->texels_gpu);
    if (gpu->constants) ID3D11Buffer_Release(gpu->constants);
    if (gpu->uav) ID3D11UnorderedAccessView_Release(gpu->uav);
    if (gpu->output) ID3D11Texture2D_Release(gpu->output);
    if (gpu->shader) ID3D11ComputeShader_Release(gpu->shader);
    if (gpu->context) ID3D11DeviceContext_Release(gpu->context);
    if (gpu->texture) SDL_DestroyTexture(gpu->texture);
    free(gpu->commands);
    free(gpu->bounds);
    free(gpu->tiles);
    free(gpu->refs);
    free(gpu->texels);
    free(gpu->textures);
    free(gpu);
}

vf3_d3d11_raster *vf3_d3d11_raster_create(SDL_Renderer *renderer, int width, int height)
{
    ID3D11Device *device = SDL_GetPointerProperty(SDL_GetRendererProperties(renderer),
        SDL_PROP_RENDERER_D3D11_DEVICE_POINTER, NULL);
    if (!device || ID3D11Device_GetFeatureLevel(device) < D3D_FEATURE_LEVEL_11_0)
        return NULL;
    vf3_d3d11_raster *gpu = calloc(1, sizeof *gpu);
    if (!gpu) return NULL;
    gpu->device = device;
    gpu->width = width;
    gpu->height = height;
    gpu->tiles_x = (width + TILE_SIZE - 1) / TILE_SIZE;
    gpu->tiles_y = (height + TILE_SIZE - 1) / TILE_SIZE;
    gpu->tiles = calloc((size_t)gpu->tiles_x * gpu->tiles_y, sizeof *gpu->tiles);
    ID3D11Device_GetImmediateContext(device, &gpu->context);

    ID3DBlob *code = NULL, *errors = NULL;
    HRESULT status = D3DCompile(shader_source, sizeof shader_source, "fighter_raster_d3d11.hlsl",
        NULL, NULL, "main", "cs_5_0", D3DCOMPILE_IEEE_STRICTNESS | D3DCOMPILE_OPTIMIZATION_LEVEL3,
        0, &code, &errors);
    if (SUCCEEDED(status))
        status = ID3D11Device_CreateComputeShader(device, ID3D10Blob_GetBufferPointer(code),
            ID3D10Blob_GetBufferSize(code), NULL, &gpu->shader);
    if (FAILED(status) && errors)
        SDL_Log("vf3port: %s", (const char *)ID3D10Blob_GetBufferPointer(errors));
    if (code) ID3D10Blob_Release(code);
    if (errors) ID3D10Blob_Release(errors);

    const D3D11_TEXTURE2D_DESC output = {
        .Width = width, .Height = height, .MipLevels = 1, .ArraySize = 1,
        .Format = DXGI_FORMAT_R8G8B8A8_UNORM, .SampleDesc = {1, 0},
        .Usage = D3D11_USAGE_DEFAULT, .BindFlags = D3D11_BIND_UNORDERED_ACCESS
    };
    const D3D11_BUFFER_DESC constants = {
        .ByteWidth = sizeof(frame_constants), .Usage = D3D11_USAGE_DEFAULT,
        .BindFlags = D3D11_BIND_CONSTANT_BUFFER
    };
    gpu->texture = SDL_CreateTexture(renderer, SDL_PIXELFORMAT_RGBA32,
                                    SDL_TEXTUREACCESS_STATIC, width, height);
    if (gpu->texture)
        gpu->sdl_texture = SDL_GetPointerProperty(SDL_GetTextureProperties(gpu->texture),
            SDL_PROP_TEXTURE_D3D11_TEXTURE_POINTER, NULL);
    if (!gpu->tiles || !gpu->sdl_texture || FAILED(status) ||
        !SDL_SetTextureBlendMode(gpu->texture, SDL_BLENDMODE_BLEND) ||
        FAILED(ID3D11Device_CreateTexture2D(device, &output, NULL, &gpu->output)) ||
        FAILED(ID3D11Device_CreateUnorderedAccessView(device,
            (ID3D11Resource *)gpu->output, NULL, &gpu->uav)) ||
        FAILED(ID3D11Device_CreateBuffer(device, &constants, NULL, &gpu->constants))) {
        vf3_d3d11_raster_destroy(gpu);
        return NULL;
    }
    gpu->dirty_textures = true;
    return gpu;
}

static void *reserve(void *data, size_t *capacity, size_t count, size_t stride)
{
    if (count <= *capacity) return data;
    const size_t max = UINT32_MAX / stride;
    if (count > max) return NULL;
    size_t size = *capacity <= max / 2 ? *capacity * 2 : max;
    if (size < count) size = count;
    void *grown = realloc(data, size * stride);
    if (grown) *capacity = size;
    return grown;
}

static raster_command *append(vf3_d3d11_raster *gpu, tile_bounds bounds, unsigned type)
{
    if (gpu->failed) return NULL;
    raster_command *commands = reserve(gpu->commands, &gpu->command_capacity,
                                       gpu->count + 1, sizeof *commands);
    if (!commands) {
        gpu->failed = true;
        return NULL;
    }
    gpu->commands = commands;
    tile_bounds *items = reserve(gpu->bounds, &gpu->bounds_capacity, gpu->count + 1, sizeof *items);
    if (!items) {
        gpu->failed = true;
        return NULL;
    }
    gpu->bounds = items;
    gpu->bounds[gpu->count] = bounds;
    raster_command *command = &gpu->commands[gpu->count++];
    *command = (raster_command){.type = type};
    return command;
}

static raster_command *triangle(vf3_d3d11_raster *gpu, SDL_FPoint a, SDL_FPoint b,
                                SDL_FPoint c, unsigned type)
{
    const float area = (b.x - a.x) * (c.y - a.y) - (b.y - a.y) * (c.x - a.x);
    if (fabsf(area) < 0.001f) return NULL;
    const int x0 = (int)fmaxf(0, floorf(fminf(a.x, fminf(b.x, c.x))));
    const int y0 = (int)fmaxf(0, floorf(fminf(a.y, fminf(b.y, c.y))));
    const int x1 = (int)fminf(gpu->width, ceilf(fmaxf(a.x, fmaxf(b.x, c.x))));
    const int y1 = (int)fminf(gpu->height, ceilf(fmaxf(a.y, fmaxf(b.y, c.y))));
    if (x0 >= x1 || y0 >= y1) return NULL;
    const tile_bounds bounds = {x0 / TILE_SIZE, y0 / TILE_SIZE,
                               (x1 - 1) / TILE_SIZE + 1, (y1 - 1) / TILE_SIZE + 1};
    raster_command *cmd = append(gpu, bounds, type);
    if (cmd) {
        cmd->a[0] = a.x; cmd->a[1] = a.y;
        cmd->b[0] = b.x; cmd->b[1] = b.y;
        cmd->c[0] = c.x; cmd->c[1] = c.y;
    }
    return cmd;
}

void vf3_d3d11_raster_forget_textures(vf3_d3d11_raster *gpu)
{
    gpu->texture_count = 0;
    gpu->texel_count = 0;
    gpu->dirty_textures = true;
}

static bool add_texture(vf3_d3d11_raster *gpu, const vf3_fighter_texture *texture,
                         uint32_t *base)
{
    for (size_t i = 0; i < gpu->texture_count; ++i) {
        if (gpu->textures[i].texture == texture) {
            *base = gpu->textures[i].base;
            return true;
        }
    }
    texture_entry *entries = reserve(gpu->textures, &gpu->texture_capacity,
                                      gpu->texture_count + 1, sizeof *entries);
    if (!entries) return false;
    gpu->textures = entries;
    const size_t count = (size_t)texture->width * texture->height;
    if (count > UINT32_MAX / sizeof(uint32_t) - gpu->texel_count)
        return false;
    uint32_t *texels = reserve(gpu->texels, &gpu->texel_capacity,
                                gpu->texel_count + count, sizeof *texels);
    if (!texels) return false;
    gpu->texels = texels;
    *base = (uint32_t)gpu->texel_count;
    memcpy(texels + *base, texture->pixels, count * sizeof *texels);
    gpu->textures[gpu->texture_count++] = (texture_entry){texture, *base};
    gpu->texel_count += count;
    gpu->dirty_textures = true;
    return true;
}

void vf3_d3d11_raster_triangle(vf3_d3d11_raster *gpu, const SDL_Vertex v[3],
    const float depth[3], const vf3_fighter_texture *texture,
    bool ignore_alpha, bool translucent, bool receives_shadow,
    unsigned mirror)
{
    raster_command *cmd = triangle(gpu, v[0].position, v[1].position, v[2].position, DRAW);
    if (!cmd) return;
    cmd->flags = (ignore_alpha ? 1 : 0) | (translucent ? 2 : 0) | (receives_shadow ? 4 : 0) |
                 (mirror & 3u) << 3;
    float *positions[] = {cmd->a, cmd->b, cmd->c};
    float *uvs[] = {cmd->uv01, cmd->uv01 + 2, cmd->uv2};
    for (unsigned i = 0; i < 3; ++i) {
        positions[i][2] = 1.0f / depth[i];
        positions[i][3] = v[i].color.r;
        uvs[i][0] = v[i].tex_coord.x;
        uvs[i][1] = v[i].tex_coord.y;
        cmd->alpha[i] = v[i].color.a;
    }
    if (texture) {
        cmd->tex_width = texture->width;
        cmd->tex_height = texture->height;
        if (!add_texture(gpu, texture, &cmd->texture_base)) gpu->failed = true;
    }
}

void vf3_d3d11_raster_clear(vf3_d3d11_raster *gpu)
{
    gpu->count = 0;
    gpu->failed = false;
}

void vf3_d3d11_raster_shadow_triangle(vf3_d3d11_raster *gpu, const float v[3][3])
{
    raster_command *cmd = triangle(gpu, (SDL_FPoint){v[0][0], v[0][1]},
        (SDL_FPoint){v[1][0], v[1][1]}, (SDL_FPoint){v[2][0], v[2][1]}, SHADOW_TRIANGLE);
    if (!cmd) return;
    cmd->a[2] = v[0][2]; cmd->b[2] = v[1][2]; cmd->c[2] = v[2][2];
}

static raster_command *append_full(vf3_d3d11_raster *gpu, unsigned type)
{
    return append(gpu, (tile_bounds){0, 0, gpu->tiles_x, gpu->tiles_y}, type);
}

void vf3_d3d11_raster_shadow_begin(vf3_d3d11_raster *gpu)
{
    append_full(gpu, SHADOW_BEGIN);
}

void vf3_d3d11_raster_shadow_close(vf3_d3d11_raster *gpu, bool exclude)
{
    raster_command *cmd = append_full(gpu, SHADOW_CLOSE);
    if (cmd) cmd->flags = exclude;
}

void vf3_d3d11_raster_shadow_apply(vf3_d3d11_raster *gpu, float factor)
{
    raster_command *cmd = append_full(gpu, SHADOW_APPLY);
    if (cmd) cmd->alpha[0] = factor;
}

static bool upload(vf3_d3d11_raster *gpu, shader_buffer *buffer, const void *data,
                   size_t count, UINT stride)
{
    const size_t required = count ? count : 1;
    if (required > buffer->capacity) {
        size_t capacity = buffer->capacity * 2;
        if (capacity < required || capacity > UINT32_MAX / stride) capacity = required;
        if (capacity > UINT32_MAX / stride) return false;
        release_buffer(buffer);
        const D3D11_BUFFER_DESC desc = {
            .ByteWidth = (UINT)(capacity * stride), .Usage = D3D11_USAGE_DEFAULT,
            .BindFlags = D3D11_BIND_SHADER_RESOURCE,
            .MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED, .StructureByteStride = stride
        };
        D3D11_SHADER_RESOURCE_VIEW_DESC view = {.Format = DXGI_FORMAT_UNKNOWN,
            .ViewDimension = D3D11_SRV_DIMENSION_BUFFER};
        view.Buffer.NumElements = (UINT)capacity;
        if (FAILED(ID3D11Device_CreateBuffer(gpu->device, &desc, NULL, &buffer->buffer)) ||
            FAILED(ID3D11Device_CreateShaderResourceView(gpu->device,
                (ID3D11Resource *)buffer->buffer, &view, &buffer->view))) {
            release_buffer(buffer);
            return false;
        }
        buffer->capacity = capacity;
    }
    if (count) {
        const D3D11_BOX range = {0, 0, 0, (UINT)(count * stride), 1, 1};
        ID3D11DeviceContext_UpdateSubresource(gpu->context, (ID3D11Resource *)buffer->buffer,
                                            0, &range, data, 0, 0);
    }
    return true;
}

static bool build_tile_lists(vf3_d3d11_raster *gpu, size_t *ref_count)
{
    const size_t tile_count = (size_t)gpu->tiles_x * gpu->tiles_y;
    memset(gpu->tiles, 0, tile_count * sizeof *gpu->tiles);
    uint64_t total = 0;
    for (size_t i = 0; i < gpu->count; ++i) {
        const tile_bounds b = gpu->bounds[i];
        total += (uint64_t)(b.x1 - b.x0) * (b.y1 - b.y0);
        for (unsigned y = b.y0; y < b.y1; ++y)
            for (unsigned x = b.x0; x < b.x1; ++x)
                ++gpu->tiles[y * gpu->tiles_x + x].end;
    }
    if (total > UINT32_MAX / sizeof *gpu->refs) return false;
    *ref_count = (size_t)total;
    if (!total) return true;
    uint32_t *refs = reserve(gpu->refs, &gpu->ref_capacity, *ref_count, sizeof *refs);
    if (!refs) return false;
    gpu->refs = refs;
    uint32_t offset = 0;
    for (size_t i = 0; i < tile_count; ++i) {
        const uint32_t size = gpu->tiles[i].end;
        gpu->tiles[i].begin = gpu->tiles[i].end = offset;
        offset += size;
    }
    for (size_t i = 0; i < gpu->count; ++i) {
        const tile_bounds b = gpu->bounds[i];
        for (unsigned y = b.y0; y < b.y1; ++y)
            for (unsigned x = b.x0; x < b.x1; ++x)
                refs[gpu->tiles[y * gpu->tiles_x + x].end++] = (uint32_t)i;
    }
    return true;
}

bool vf3_d3d11_raster_draw(vf3_d3d11_raster *gpu, SDL_Renderer *renderer,
    const vf3_fighter_fog_state *fog)
{
    size_t refs;
    if (gpu->failed || !build_tile_lists(gpu, &refs) ||
        !upload(gpu, &gpu->commands_gpu, gpu->commands, gpu->count, sizeof *gpu->commands) ||
        !upload(gpu, &gpu->tiles_gpu, gpu->tiles, (size_t)gpu->tiles_x * gpu->tiles_y, sizeof *gpu->tiles) ||
        !upload(gpu, &gpu->refs_gpu, gpu->refs, refs, sizeof *gpu->refs) ||
        (gpu->dirty_textures && !upload(gpu, &gpu->texels_gpu, gpu->texels,
                                        gpu->texel_count, sizeof *gpu->texels)))
        return SDL_SetError("cannot upload D3D11 raster commands");
    gpu->dirty_textures = false;
    frame_constants constants = {.width = gpu->width, .height = gpu->height, .tiles_x = gpu->tiles_x};
    if (fog) {
        constants.fog_color = fog->colour;
        constants.density = ldexpf((float)(fog->density >> 8) / 128.0f, (int8_t)(fog->density & 0xffu));
        for (unsigned i = 0; i < SDL_arraysize(fog->table); ++i) constants.fog_table[i] = fog->table[i];
    }

    ID3D11DeviceContext *context = gpu->context;
    ID3D11ShaderResourceView *views[] = {gpu->commands_gpu.view, gpu->tiles_gpu.view,
                                        gpu->refs_gpu.view, gpu->texels_gpu.view};
    ID3D11DeviceContext_UpdateSubresource(context, (ID3D11Resource *)gpu->constants,
                                        0, NULL, &constants, 0, 0);
    ID3D11DeviceContext_CSSetShader(context, gpu->shader, NULL, 0);
    ID3D11DeviceContext_CSSetShaderResources(context, 0, SDL_arraysize(views), views);
    ID3D11DeviceContext_CSSetConstantBuffers(context, 0, 1, &gpu->constants);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0, 1, &gpu->uav, NULL);
    ID3D11DeviceContext_Dispatch(context, gpu->tiles_x, gpu->tiles_y, 1);
    ID3D11UnorderedAccessView *no_uav = NULL;
    ID3D11Buffer *no_buffer = NULL;
    memset(views, 0, sizeof views);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0, 1, &no_uav, NULL);
    ID3D11DeviceContext_CSSetShaderResources(context, 0, SDL_arraysize(views), views);
    ID3D11DeviceContext_CSSetConstantBuffers(context, 0, 1, &no_buffer);
    ID3D11DeviceContext_CSSetShader(context, NULL, NULL, 0);
    ID3D11DeviceContext_CopyResource(context, (ID3D11Resource *)gpu->sdl_texture,
                                    (ID3D11Resource *)gpu->output);
    return SDL_RenderTexture(renderer, gpu->texture, NULL, NULL);
}
