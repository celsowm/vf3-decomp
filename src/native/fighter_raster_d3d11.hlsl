// One thread owns each pixel. Its tile list contains the original submission
// order, including opaque shadow volumes and the CPU-sorted translucent list.
struct Command {
    float4 a, b, c; // x, y, reciprocal depth, light
    float4 uv01;
    float2 uv2;
    uint texture_base, flags;
    float4 alpha;
    uint tex_width, tex_height, type, unused;
};

StructuredBuffer<Command> commands : register(t0);
StructuredBuffer<uint2> tiles : register(t1);
StructuredBuffer<uint> refs : register(t2);
StructuredBuffer<uint> texels : register(t3);
RWTexture2D<float4> output_texture : register(u0);

cbuffer Frame : register(b0) {
    uint width, height, tiles_x, fog_color;
    float density;
    uint3 padding;
    uint4 fog_table[33];
};

float edge(float2 a, float2 b, float2 p) {
    return (b.x - a.x) * (p.y - a.y) - (b.y - a.y) * (p.x - a.x);
}

bool owns_edge(float2 a, float2 b, float winding) {
    float2 side = b - a;
    return side.y * winding < 0 || (side.y == 0 && side.x * winding > 0);
}

uint4 unpack_color(uint color) {
    return (color >> uint4(16, 8, 0, 24)) & 255;
}

uint4 sample_texture(Command cmd, float2 uv) {
    // flags bit 3 mirrors V, bit 4 mirrors U: that axis repeats every two textures.
    bool2 mirrored = bool2((cmd.flags & 16) != 0, (cmd.flags & 8) != 0);
    float2 wrapped = mirrored ? frac(uv * 0.5) * 2 : frac(uv);
    float2 pos = wrapped * float2(cmd.tex_width, cmd.tex_height) - 0.5;
    float2 floor_pos = floor(pos);
    uint2 w = uint2((pos - floor_pos) * 256 + 0.5);
    uint cross_weight = (w.x * w.y + 128) >> 8;
    uint4 weights = uint4(256 - w.x - (w.y - cross_weight),
                          w.x - cross_weight, w.y - cross_weight, cross_weight);
    uint2 mask = uint2(cmd.tex_width - 1, cmd.tex_height - 1);
    int2 first = int2(floor_pos), second = first + 1;
    int2 size = int2(cmd.tex_width, cmd.tex_height);
    first = mirrored && (first & size) != 0 ? ~first : first;
    second = mirrored && (second & size) != 0 ? ~second : second;
    uint2 lo = uint2(first) & mask;
    uint2 hi = uint2(second) & mask;
    uint top = cmd.texture_base + lo.y * cmd.tex_width;
    uint bottom = cmd.texture_base + hi.y * cmd.tex_width;
    return (unpack_color(texels[top + lo.x]) * weights.x +
            unpack_color(texels[top + hi.x]) * weights.y +
            unpack_color(texels[bottom + lo.x]) * weights.z +
            unpack_color(texels[bottom + hi.x]) * weights.w + 128) >> 8;
}

float table_fog(float reciprocal_depth) {
    float z = clamp(reciprocal_depth * density, 1.0, 255.99998);
    uint bits = asuint(z);
    uint exponent = (bits >> 23) - 127;
    float mantissa = asfloat((bits & 0x007fffff) | 0x3f800000) * 16 - 16;
    uint i = exponent * 16 + uint(mantissa);
    float a = fog_table[i >> 2][i & 3];
    float b = fog_table[(i + 1) >> 2][(i + 1) & 3];
    return (a + (b - a) * frac(mantissa)) / 255;
}

[numthreads(16, 16, 1)]
void main(uint3 dispatch : SV_DispatchThreadID, uint3 group : SV_GroupID) {
    if (dispatch.x >= width || dispatch.y >= height) return;
    float2 p = float2(dispatch.xy) + 0.5;
    uint2 tile = tiles[group.y * tiles_x + group.x];
    uint4 dst = 0;
    float depth = asfloat(0x7f800000);
    bool receives_shadow = false;
    uint shadow = 0;
    for (uint i = tile.x; i < tile.y; ++i) {
        Command cmd = commands[refs[i]];
        if (cmd.type == 2) {
            if (shadow & 2) shadow = cmd.flags ? 0 : 1;
            continue;
        }
        if (cmd.type == 3) {
            if ((shadow & 1) && receives_shadow) dst.rgb = uint3(dst.rgb * cmd.alpha.x);
            continue;
        }
        if (cmd.type == 4) {
            shadow = 0;
            continue;
        }
        precise float area = edge(cmd.a.xy, cmd.b.xy, cmd.c.xy);
        precise float3 edges = float3(edge(cmd.b.xy, cmd.c.xy, p),
                                     edge(cmd.c.xy, cmd.a.xy, p),
                                     edge(cmd.a.xy, cmd.b.xy, p));
        if (cmd.type == 1) {
            precise float3 w = edges / area;
            float winding = area > 0 ? 1 : -1;
            if ((w.x > 0 || (w.x == 0 && owns_edge(cmd.b.xy, cmd.c.xy, winding))) &&
                (w.y > 0 || (w.y == 0 && owns_edge(cmd.c.xy, cmd.a.xy, winding))) &&
                (w.z > 0 || (w.z == 0 && owns_edge(cmd.a.xy, cmd.b.xy, winding))) &&
                ((w.x * cmd.a.z + w.y * cmd.b.z + w.z * cmd.c.z) * depth > 1))
                shadow ^= 2;
            continue;
        }
        precise float inv_area = 1.0 / area;
        precise float2 w01 = edges.xy * inv_area;
        precise float w2 = 1.0 - w01.x - w01.y;
        if (w01.x < 0 || w01.y < 0 || w2 < 0) continue;
        precise float3 q = float3(w01, w2) * float3(cmd.a.z, cmd.b.z, cmd.c.z);
        precise float z = 1.0 / (q.x + q.y + q.z);
        bool translucent = (cmd.flags & 2) != 0;
        if (z > depth || (!translucent && z == depth)) continue;
        uint4 src = 255;
        if (cmd.tex_width) {
            precise float2 uv = (q.x * cmd.uv01.xy + q.y * cmd.uv01.zw + q.z * cmd.uv2) * z;
            src = sample_texture(cmd, uv);
            if (cmd.flags & 1) src.a = 255;
            if (!src.a) continue;
        }
        precise float light = (q.x * cmd.a.w + q.y * cmd.b.w + q.z * cmd.c.w) * z;
        src.rgb = uint3(src.rgb * light);
        if (density != 0) {
            precise float fog = table_fog(1.0 / z);
            src.rgb = uint3(float3(src.rgb) + (float3(unpack_color(fog_color).rgb) - src.rgb) * fog);
        }
        if (!translucent) {
            depth = z;
            receives_shadow = (cmd.flags & 4) != 0;
        }
        precise float alpha = cmd.alpha.x == cmd.alpha.y && cmd.alpha.x == cmd.alpha.z
            ? cmd.alpha.x : (q.x * cmd.alpha.x + q.y * cmd.alpha.y + q.z * cmd.alpha.z) * z;
        src.a = uint(src.a * saturate(alpha));
        if (src.a == 255 || dst.a == 0) {
            dst = src;
        } else {
            uint src_weight = src.a * 255;
            uint dst_weight = dst.a * (255 - src.a);
            uint weight = src_weight + dst_weight;
            dst.rgb = (src.rgb * src_weight + dst.rgb * dst_weight + weight / 2) / weight;
            dst.a = (weight + 127) / 255;
        }
    }
    output_texture[dispatch.xy] = float4(dst) / 255;
}
