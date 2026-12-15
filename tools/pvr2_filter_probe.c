/* Verify the software filter against a hardware D3D11 sampler on Windows. */
#define COBJMACROS
#include <windows.h>
#include <d3d11.h>
#include <d3dcompiler.h>
#include <math.h>
#include <stdio.h>

#include "render/pvr_filter.h"

enum { GRID_SIZE = 1024, SAMPLES = GRID_SIZE * GRID_SIZE, CHANNELS = 4 };

static const uint32_t texels[] = {0x7f843300u, 0x89dce145u, 0x456789cdu, 0xff0c8821u};

static unsigned compare_samples(const float *samples)
{
    unsigned differences = 0;
    for (unsigned y = 0; y < GRID_SIZE; ++y) {
        for (unsigned x = 0; x < GRID_SIZE; ++x) {
            unsigned weights[4];
            vf3_pvr_filter_weights((x + 2u) / 4u, (y + 2u) / 4u, weights);
            for (unsigned c = 0; c < CHANNELS; ++c) {
                uint32_t sum = 0;
                for (unsigned k = 0; k < 4; ++k)
                    sum += weights[k] * ((texels[k] >> (8u * c)) & 0xffu);
                const unsigned index = (y * GRID_SIZE + x) * CHANNELS + c;
                const uint32_t gpu = (uint32_t)(samples[index] * 65535.0f + 0.5f);
                differences += gpu != vf3_pvr_filter_unorm16(sum);
            }
        }
    }
    return differences;
}

/* A point sampler has no weights to compare: find how far below a texel
 * boundary a coordinate may sit and still select the upper texel.  Sample i
 * lies (i - POINT_STEPS) / 65536 texels from the boundary below texel 128 of
 * a 256-texel row whose texels hold their own index. */
enum { POINT_WIDTH = 256, POINT_STEPS = 512, POINT_SAMPLES = 2 * POINT_STEPS };

#define CHECK(call) do { \
    const HRESULT result = (call); \
    if (FAILED(result)) { \
        fprintf(stderr, "%s at line %d failed with 0x%08lx\n", #call, __LINE__, (unsigned long)result); \
        goto cleanup; \
    } \
} while (0)


#define RELEASE(object) do { if (object) IUnknown_Release((IUnknown *)(object)); } while (0)

static int probe_point_boundary(ID3D11Device *device, ID3D11DeviceContext *context)
{
    static const char shader[] =
        "Texture2D<float4> tex : register(t0); SamplerState sampler0 : register(s0);"
        "RWStructuredBuffer<float4> output : register(u0);"
        "[numthreads(16,1,1)] void sample_point(uint3 thread : SV_DispatchThreadID) {"
        "  float u = (128.0 + (float(thread.x) - 512.0) / 65536.0) / 256.0;"
        "  output[thread.x] = tex.SampleLevel(sampler0, float2(u, 0.5), 0);"
        "}";
    ID3DBlob *bytecode = NULL;
    ID3D11ComputeShader *compute = NULL;
    ID3D11Texture2D *texture = NULL;
    ID3D11ShaderResourceView *texture_view = NULL;
    ID3D11SamplerState *sampler = NULL;
    ID3D11Buffer *output = NULL, *staging = NULL;
    ID3D11UnorderedAccessView *output_view = NULL;
    uint32_t row[POINT_WIDTH];
    int status = 2;

    for (unsigned i = 0; i < POINT_WIDTH; ++i) row[i] = 0xff000000u | i;
    CHECK(D3DCompile(shader, sizeof shader - 1, NULL, NULL, NULL, "sample_point", "cs_5_0",
                     D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &bytecode, NULL));
    CHECK(ID3D11Device_CreateComputeShader(device, ID3D10Blob_GetBufferPointer(bytecode),
                                          ID3D10Blob_GetBufferSize(bytecode), NULL, &compute));
    const D3D11_TEXTURE2D_DESC texture_desc = {
        .Width = POINT_WIDTH, .Height = 1, .MipLevels = 1, .ArraySize = 1,
        .Format = DXGI_FORMAT_R8G8B8A8_UNORM, .SampleDesc = {1, 0},
        .Usage = D3D11_USAGE_IMMUTABLE, .BindFlags = D3D11_BIND_SHADER_RESOURCE,
    };
    const D3D11_SUBRESOURCE_DATA initial = {.pSysMem = row, .SysMemPitch = sizeof row};
    CHECK(ID3D11Device_CreateTexture2D(device, &texture_desc, &initial, &texture));
    CHECK(ID3D11Device_CreateShaderResourceView(device, (ID3D11Resource *)texture, NULL, &texture_view));
    const D3D11_SAMPLER_DESC sampler_desc = {
        .Filter = D3D11_FILTER_MIN_MAG_MIP_POINT,
        .AddressU = D3D11_TEXTURE_ADDRESS_CLAMP, .AddressV = D3D11_TEXTURE_ADDRESS_CLAMP,
        .AddressW = D3D11_TEXTURE_ADDRESS_CLAMP, .MaxLOD = D3D11_FLOAT32_MAX,
    };
    CHECK(ID3D11Device_CreateSamplerState(device, &sampler_desc, &sampler));
    const D3D11_BUFFER_DESC output_desc = {
        .ByteWidth = POINT_SAMPLES * CHANNELS * sizeof(float), .Usage = D3D11_USAGE_DEFAULT,
        .BindFlags = D3D11_BIND_UNORDERED_ACCESS, .MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED,
        .StructureByteStride = CHANNELS * sizeof(float),
    };
    CHECK(ID3D11Device_CreateBuffer(device, &output_desc, NULL, &output));
    const D3D11_UNORDERED_ACCESS_VIEW_DESC view_desc = {
        .Format = DXGI_FORMAT_UNKNOWN, .ViewDimension = D3D11_UAV_DIMENSION_BUFFER,
        .Buffer = {.NumElements = POINT_SAMPLES},
    };
    CHECK(ID3D11Device_CreateUnorderedAccessView(device, (ID3D11Resource *)output,
                                                &view_desc, &output_view));
    ID3D11DeviceContext_CSSetShader(context, compute, NULL, 0);
    ID3D11DeviceContext_CSSetShaderResources(context, 0, 1, &texture_view);
    ID3D11DeviceContext_CSSetSamplers(context, 0, 1, &sampler);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0, 1, &output_view, NULL);
    ID3D11DeviceContext_Dispatch(context, POINT_SAMPLES / 16, 1, 1);
    ID3D11UnorderedAccessView *unbound = NULL;
    ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0, 1, &unbound, NULL);
    const D3D11_BUFFER_DESC staging_desc = {
        .ByteWidth = output_desc.ByteWidth, .Usage = D3D11_USAGE_STAGING, .CPUAccessFlags = D3D11_CPU_ACCESS_READ,
    };
    CHECK(ID3D11Device_CreateBuffer(device, &staging_desc, NULL, &staging));
    ID3D11DeviceContext_CopyResource(context, (ID3D11Resource *)staging, (ID3D11Resource *)output);
    D3D11_MAPPED_SUBRESOURCE mapped;
    CHECK(ID3D11DeviceContext_Map(context, (ID3D11Resource *)staging, 0, D3D11_MAP_READ, 0, &mapped));
    const float *samples = mapped.pData;
    unsigned first = POINT_SAMPLES, model = 0;
    for (unsigned i = 0; i < POINT_SAMPLES; ++i) {
        const unsigned texel = (unsigned)(samples[i * CHANNELS] * 255.0f + 0.5f);
        if (first == POINT_SAMPLES && texel == 128u) first = i;
        model += texel != (unsigned)floorf(128.0f + ((float)i - POINT_STEPS) / 65536.0f);
    }
    ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)staging, 0);
    printf("Point boundary: upper texel from %d/65536 texel; model differs in %u / %u samples\n",
           (int)first - POINT_STEPS, model, (unsigned)POINT_SAMPLES);
    status = model != 0;

cleanup:
    RELEASE(staging);
    RELEASE(output_view);
    RELEASE(output);
    RELEASE(sampler);
    RELEASE(texture_view);
    RELEASE(texture);
    RELEASE(compute);
    RELEASE(bytecode);
    return status;
}

int main(void)
{
    static const char shader[] =
        "Texture2D<float4> tex : register(t0); SamplerState sampler0 : register(s0);"
        "RWStructuredBuffer<float4> output : register(u0);"
        "[numthreads(16,16,1)] void sample_texture(uint3 thread : SV_DispatchThreadID) {"
        "  float2 uv = (float2(thread.xy) / 1024.0 + 0.5) * 0.5;"
        "  output[thread.y * 1024u + thread.x] = tex.SampleLevel(sampler0, uv, 0);"
        "}";
    ID3D11Device *device = NULL;
    ID3D11DeviceContext *context = NULL;
    ID3DBlob *bytecode = NULL, *errors = NULL;
    ID3D11ComputeShader *compute = NULL;
    ID3D11Texture2D *texture = NULL;
    ID3D11ShaderResourceView *texture_view = NULL;
    ID3D11SamplerState *sampler = NULL;
    ID3D11Buffer *output = NULL, *staging = NULL;
    ID3D11UnorderedAccessView *output_view = NULL;
    int status = 2;

    CHECK(D3D11CreateDevice(NULL, D3D_DRIVER_TYPE_HARDWARE, NULL, 0, NULL, 0,
                           D3D11_SDK_VERSION, &device, NULL, &context));
    CHECK(D3DCompile(shader, sizeof shader - 1, NULL, NULL, NULL, "sample_texture", "cs_5_0",
                     D3DCOMPILE_OPTIMIZATION_LEVEL3, 0, &bytecode, &errors));
    CHECK(ID3D11Device_CreateComputeShader(device, ID3D10Blob_GetBufferPointer(bytecode),
                                          ID3D10Blob_GetBufferSize(bytecode), NULL, &compute));

    const D3D11_TEXTURE2D_DESC texture_desc = {
        .Width = 2, .Height = 2, .MipLevels = 1, .ArraySize = 1,
        .Format = DXGI_FORMAT_R8G8B8A8_UNORM, .SampleDesc = {1, 0},
        .Usage = D3D11_USAGE_IMMUTABLE, .BindFlags = D3D11_BIND_SHADER_RESOURCE,
    };
    const D3D11_SUBRESOURCE_DATA initial = {.pSysMem = texels, .SysMemPitch = 2 * sizeof(uint32_t)};
    CHECK(ID3D11Device_CreateTexture2D(device, &texture_desc, &initial, &texture));
    CHECK(ID3D11Device_CreateShaderResourceView(device, (ID3D11Resource *)texture, NULL, &texture_view));
    const D3D11_SAMPLER_DESC sampler_desc = {
        .Filter = D3D11_FILTER_MIN_MAG_LINEAR_MIP_POINT,
        .AddressU = D3D11_TEXTURE_ADDRESS_CLAMP, .AddressV = D3D11_TEXTURE_ADDRESS_CLAMP,
        .AddressW = D3D11_TEXTURE_ADDRESS_CLAMP, .MaxLOD = D3D11_FLOAT32_MAX,
    };
    CHECK(ID3D11Device_CreateSamplerState(device, &sampler_desc, &sampler));

    const D3D11_BUFFER_DESC output_desc = {
        .ByteWidth = SAMPLES * CHANNELS * sizeof(float), .Usage = D3D11_USAGE_DEFAULT,
        .BindFlags = D3D11_BIND_UNORDERED_ACCESS, .MiscFlags = D3D11_RESOURCE_MISC_BUFFER_STRUCTURED,
        .StructureByteStride = CHANNELS * sizeof(float),
    };
    CHECK(ID3D11Device_CreateBuffer(device, &output_desc, NULL, &output));
    const D3D11_UNORDERED_ACCESS_VIEW_DESC view_desc = {
        .Format = DXGI_FORMAT_UNKNOWN, .ViewDimension = D3D11_UAV_DIMENSION_BUFFER,
        .Buffer = {.NumElements = SAMPLES},
    };
    CHECK(ID3D11Device_CreateUnorderedAccessView(device, (ID3D11Resource *)output,
                                                &view_desc, &output_view));
    ID3D11DeviceContext_CSSetShader(context, compute, NULL, 0);
    ID3D11DeviceContext_CSSetShaderResources(context, 0, 1, &texture_view);
    ID3D11DeviceContext_CSSetSamplers(context, 0, 1, &sampler);
    ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0, 1, &output_view, NULL);
    ID3D11DeviceContext_Dispatch(context, GRID_SIZE / 16, GRID_SIZE / 16, 1);
    ID3D11UnorderedAccessView *unbound = NULL;
    ID3D11DeviceContext_CSSetUnorderedAccessViews(context, 0, 1, &unbound, NULL);

    const D3D11_BUFFER_DESC staging_desc = {
        .ByteWidth = output_desc.ByteWidth, .Usage = D3D11_USAGE_STAGING, .CPUAccessFlags = D3D11_CPU_ACCESS_READ,
    };
    CHECK(ID3D11Device_CreateBuffer(device, &staging_desc, NULL, &staging));
    ID3D11DeviceContext_CopyResource(context, (ID3D11Resource *)staging, (ID3D11Resource *)output);
    D3D11_MAPPED_SUBRESOURCE mapped;
    CHECK(ID3D11DeviceContext_Map(context, (ID3D11Resource *)staging, 0, D3D11_MAP_READ, 0, &mapped));
    const unsigned differences = compare_samples(mapped.pData);
    ID3D11DeviceContext_Unmap(context, (ID3D11Resource *)staging, 0);
    printf("Bilinear UNORM16 comparison: %u / %u channels differ\n", differences, SAMPLES * CHANNELS);
    status = probe_point_boundary(device, context);
    if (status != 2) status |= differences != 0;

cleanup:
    if (status == 2 && errors) fputs(ID3D10Blob_GetBufferPointer(errors), stderr);
    RELEASE(staging);
    RELEASE(output_view);
    RELEASE(output);
    RELEASE(sampler);
    RELEASE(texture_view);
    RELEASE(texture);
    RELEASE(compute);
    RELEASE(errors);
    RELEASE(bytecode);
    RELEASE(context);
    RELEASE(device);
    return status;
}
