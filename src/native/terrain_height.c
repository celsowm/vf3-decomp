/* Native terrain height lookup, including the stage-11 correction. */
#include "terrain_height.h"
#include "terrain_wrap.h"
#include "terrain_flat.h"
#include "terrain_ext.h"
#include "aim_math.h"
#include "matrix.h"
#include "sin_cos.h"
#include <fenv.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

#define R(n) (a->r[n])
#define F(n) (a->fr[n])
static float rd(vf3_native_aim *a,uint32_t p) { return vf3_aim_fbits(vf3_aim_u32(a,p)); }
static void wr(vf3_native_aim *a,uint32_t p,float f) { vf3_aim_set_u32(a,p,vf3_aim_ubits(f)); }
static float finish(vf3_native_aim *a,float f)
{
    uint32_t u=vf3_aim_ubits(f);
    if((a->fpscr&0x40000u)&&!(u&0x7f800000u)&&(u&0x7fffffu)) u&=0x80000000u;
    return vf3_aim_fbits(u);
}
static float bin(vf3_native_aim *a,float x,float y,char op)
{
    int old=fegetround();fesetround((a->fpscr&1u)?FE_TOWARDZERO:FE_TONEAREST);
    volatile float z; if(op=='*') z=x*y; else if(op=='+') z=x+y; else z=x-y;
    fesetround(old);return finish(a,z);
}
static float mac(vf3_native_aim *a,float x,float y,float z)
{
    int old=fegetround();fesetround((a->fpscr&1u)?FE_TOWARDZERO:FE_TONEAREST);
    volatile float r=fmaf(x,y,z);fesetround(old);return finish(a,r);
}
static uint32_t trunc_guest(float x)
{
    if(isnan(x)||x < -2147483648.0) return 0x80000000u;
    if((double)x>=2147483648.0) return 0x7fffffffu;
    return (uint32_t)(int32_t)x;
}
static float from_int(vf3_native_aim *a,uint32_t x)
{
    int old=fegetround();fesetround((a->fpscr&1u)?FE_TOWARDZERO:FE_TONEAREST);
    volatile int32_t in=(int32_t)x;volatile float out=(float)in;fesetround(old);return out;
}

void vf3_native_terrain_height(vf3_native_aim *a)
{
    uint32_t sp=R(15),pr=a->pr,f=sp-48,s14=R(14),s13=R(13);
    uint32_t x=f+8,z=f+4,t0=f,t12=f+12,t16=f+16,res=f+20;
    vf3_aim_set_u32(a,sp-4,s14);vf3_aim_set_u32(a,sp-8,s13);vf3_aim_set_u32(a,sp-12,pr);
    R(15)=f;wr(a,x,F(4));wr(a,z,F(5));
    R(5)=x;R(3)=0x0c29b880u;R(6)=z;R(2)=0x0c1b9610u;
    R(0)=vf3_aim_u8(a,R(3));R(14)=vf3_aim_u32(a,R(2));R(13)=R(0)&15u;R(0)&=255u;R(4)=R(13);
    a->pr=0x8c068e38u;vf3_native_terrain_wrap(a);R(15)=f;
    uint32_t table=R(14);
    if (!table) {
        F(5)=rd(a,z);R(4)=f+24;F(4)=rd(a,x);R(0)=8;
        a->pr=0x8c068e4au;vf3_native_terrain_flat(a);R(15)=f;R(0)=20;wr(a,res,F(0));
    } else {
        F(4)=rd(a,0x0c068fd0u);R(0)=8;F(3)=rd(a,x);if(!(F(3)>F(4))) wr(a,x,F(4));
        F(3)=rd(a,z);if(!(F(3)>F(4))) wr(a,z,F(4));
        F(4)=rd(a,0x0c068fd4u);F(3)=rd(a,x);if(!(F(4)>F(3))) wr(a,x,F(4));
        F(3)=rd(a,z);if(!(F(4)>F(3))) wr(a,z,F(4));
        F(5)=rd(a,0x0c068fd8u);F(4)=rd(a,0x0c068fdcu);F(2)=rd(a,x);F(3)=F(4);R(3)=7;F(0)=F(5);
        F(3)=mac(a,F(0),F(2),F(3));R(1)=127;a->fpul=trunc_guest(F(3));wr(a,t0,F(3));
        F(2)=rd(a,z);R(2)=0x3f80;F(4)=mac(a,F(0),F(2),F(4));R(4)=a->fpul;F(6)=F(4);
        a->fpul=trunc_guest(F(6));F(4)=rd(a,t0);R(5)=a->fpul;a->fpul=R(4);R(4)&=R(1);
        F(3)=from_int(a,a->fpul);a->fpul=R(5);R(5)<<=R(3)&31u;R(5)&=R(2);F(2)=from_int(a,a->fpul);R(4)|=R(5);
        F(4)=bin(a,F(4),F(3),'-');F(5)=F(2);R(0)=R(4);F(5)=F(6);F(3)=F(2);R(0)<<=2;
        F(5)=bin(a,F(5),F(3),'-');F(3)=rd(a,table+R(0));R(0)=16;F(6)=1;F(8)=F(6);F(7)=F(6);
        F(7)=bin(a,F(7),F(4),'-');wr(a,t16,F(3));R(0)=R(4)+1;F(8)=bin(a,F(8),F(5),'-');R(0)<<=2;
        F(2)=rd(a,table+R(0));R(0)=12;wr(a,t12,F(2));R(0)=(0x80u+R(4))<<2;F(1)=rd(a,table+R(0));wr(a,t0,F(1));
        R(0)=(0x81u+R(4))<<2;F(6)=rd(a,table+R(0));R(0)=16;F(3)=rd(a,t16);R(0)=16;
        F(3)=bin(a,F(3),F(7),'*');wr(a,t16,F(3));R(0)=12;F(2)=rd(a,t12);R(0)=12;
        F(6)=bin(a,F(6),F(4),'*');F(2)=bin(a,F(2),F(4),'*');wr(a,t12,F(2));R(0)=16;F(1)=rd(a,t0);
        F(1)=bin(a,F(1),F(7),'*');wr(a,t0,F(1));F(3)=rd(a,t16);R(0)=16;F(3)=bin(a,F(3),F(8),'*');wr(a,t16,F(3));
        R(0)=12;F(2)=rd(a,t12);R(0)=12;F(2)=bin(a,F(2),F(8),'*');wr(a,t12,F(2));R(0)=20;F(1)=rd(a,t0);F(0)=F(5);
        F(2)=mac(a,F(0),F(6),F(2));F(3)=mac(a,F(0),F(1),F(3));wr(a,t0,F(3));F(4)=F(2);F(3)=bin(a,F(3),F(4),'+');wr(a,res,F(3));
        R(0)=R(13);a->sr&=~1u;
        if(R(13)==11) {
            a->sr|=1u;vf3_aim_set_u32(a,f-4,f);vf3_aim_set_u32(a,f-8,f+12);
            R(2)=0x0c087aceu;R(3)=f+12;R(15)=f-8;R(4)=f+8;R(5)=f+20;R(6)=f+4;R(7)=f+16;
            a->pr=0x0c068f82u;vf3_native_terrain_ext(a);R(15)=f;
        }
        R(0)=20;
    }
    F(0)=rd(a,res);R(15)=sp;R(14)=s14;R(13)=s13;a->pr=pr;
}

static float grid_sample(const uint8_t *grid, unsigned index)
{
    const uint8_t *sample = grid + 4u * index;
    return vf3_aim_fbits((uint32_t)sample[0] | (uint32_t)sample[1] << 8 |
                        (uint32_t)sample[2] << 16 | (uint32_t)sample[3] << 24);
}

static float st0b_grid_height(const uint8_t *grid, float x, float z)
{
    const float gx = fmaf(5.0f, x, 64.0f);
    const float gz = fmaf(5.0f, z, 64.0f);
    const unsigned ix = (unsigned)gx, iz = (unsigned)gz;
    const unsigned index = iz * 128u + ix;
    const float u = gx - (float)ix, v = gz - (float)iz;
    const float inv_u = 1.0f - u, inv_v = 1.0f - v;
    volatile float a = grid_sample(grid, index) * inv_u;
    volatile float b = grid_sample(grid, index + 1u) * u;
    const float c = grid_sample(grid, index + 128u) * inv_u;
    const float d = grid_sample(grid, index + 129u) * u;
    a *= inv_v;
    b *= inv_v;
    return fmaf(v, c, a) + fmaf(v, d, b);
}

static int within_region(float coordinate, float center, float size)
{
    /* Region selector 0x0C087A40: half extent and the retail edge tolerance. */
    const float half = size * 0.5f;
    const float upper = coordinate - (half + center);
    const float lower = coordinate - (center - half);
    return upper < 0.01f && lower > -0.01f;
}

void vf3_st0b_platforms_init(vf3_st0b_platform platforms[VF3_ST0B_PLATFORM_COUNT])
{
    /* The constructor at 0x8C087CDC copies these records from 0x0C0F5F88. */
    static const struct {
        float origin[3], size_xz[2];
    } regions[VF3_ST0B_PLATFORM_COUNT] = {
        {{0, 0x1.6e147ap+1f, 1}, {0x1.541062p+3f, 0x1.090624p+2f}},
        {{-0x1.ccccccp-1f, 0x1.651eb8p+1f, -0x1.466666p+1f}, {0x1.12d916p+3f, 0x1.a41892p+1f}},
        {{-0x1.ceb85p+2f, 0x1.6e147ap+1f, -0x1.051eb8p-1f}, {0x1.d10624p+1f, 0x1.cf8d4ep+2f}},
        {{0x1.c99998p+2f, 0x1.6e147ap+1f, 0x1.266666p+0f}, {0x1.da3d7p+1f, 0x1.090624p+2f}},
        {{0x1.866666p+2f, 0x1.6e147ap+1f, -0x1.266666p+2f}, {0x1.6fef9cp+2f, 0x1.d81062p+2f}},
        {{-0x1.633332p+2f, 0x1.6e147ap+1f, -0x1.9p+2f}, {0x1.bfae14p+2f, 0x1.060418p+2f}},
        {{0x1.0a3d7p-1f, 0x1.7d70a2p+1f, -0x1.951eb8p+2f}, {0x1.4e872ap+2f, 0x1.060418p+2f}},
        {{0, 0x1.ap+1f, 0x1.670a3cp+2f}, {0x1.1f70a2p+4f, 0x1.2e24dcp+2f}},
    };
    for (unsigned slot = 0; slot < VF3_ST0B_PLATFORM_COUNT; ++slot) {
        vf3_st0b_platform *platform = &platforms[slot];
        vf3_native_matrix_identity(platform->matrix);
        memcpy(platform->origin, regions[slot].origin, sizeof platform->origin);
        memcpy(platform->matrix + 12, platform->origin, sizeof platform->origin);
        memcpy(platform->size_xz, regions[slot].size_xz, sizeof platform->size_xz);
    }
}

void vf3_st0b_motion_init(vf3_st0b_motion *motion)
{
    memset(motion, 0, sizeof *motion);
    vf3_st0b_platforms_init(motion->platforms);
    for (unsigned slot = 0; slot < VF3_ST0B_PLATFORM_COUNT; ++slot)
        motion->regions[slot].torque_x = 1.0f;
}

static float st0b_sin(uint16_t angle)
{
    vf3_native_aim a = {.fpscr = 0x240001u, .r = {[4] = angle}};
    vf3_native_sin_u16(&a);
    return a.fr[0];
}

static float st0b_cos(uint16_t angle)
{
    float stack_word;
    vf3_native_aim a = {.ram = &stack_word, .ram_bytes = sizeof stack_word,
                        .fpscr = 0x240001u, .r = {[4] = angle, [15] = sizeof stack_word}};
    vf3_native_cos_u16(&a);
    return a.fr[0];
}

static unsigned platform_at(const vf3_st0b_platform platforms[VF3_ST0B_PLATFORM_COUNT],
                            float x, float z)
{
    for (unsigned i = 0; i < VF3_ST0B_PLATFORM_COUNT; ++i) {
        const vf3_st0b_platform *region = &platforms[i];
        if (within_region(x, region->origin[0], region->size_xz[0]) &&
            within_region(z, region->origin[2], region->size_xz[1]))
            return i;
    }
    return VF3_ST0B_PLATFORM_COUNT;
}

static void apply_vertical_force(vf3_st0b_region_motion *region, const float center[3],
    const float point[3], float reciprocal_mass, float force)
{
    /* 0x8C0878E8 integrates the force and (center - point) cross force. */
    region->vertical_speed = fmaf(reciprocal_mass, force, region->vertical_speed);
    const float x = center[0] - point[0], z = center[2] - point[2];
    const float torque_scale = reciprocal_mass * 1.5f;
    const float torque_x = fmaf(torque_scale, -(z * force), region->torque_x * region->torque_length);
    const float torque_z = fmaf(torque_scale, x * force, region->torque_z * region->torque_length);
    const float squared = fmaf(torque_z, torque_z, torque_x * torque_x);
    const float inverse = squared < 0x1.ad7f28p-24f ? 0.0f : 1.0f / sqrtf(squared);
    region->torque_x = torque_x * inverse;
    region->torque_z = torque_z * inverse;
    region->torque_length = squared * inverse;
}

static void platform_rotate(float matrix[16], const vf3_st0b_region_motion *region)
{
    /* 0x8C08779C aligns the torque axis, applies a 16-bit turn, then
     * undoes the alignment. Vertical forces keep the torque in the XZ plane. */
    const uint16_t turn = (uint16_t)(int)(512.0f * region->torque_length);
    const float sine = st0b_sin(turn);
    const float cosine = st0b_cos(turn);
    const float x = region->torque_x, z = region->torque_z;
    if (x * x < 0x1.0624dcp-10f) {
        const float signed_sine = z < 0.0f ? -sine : sine;
        matrix[0] = cosine;
        matrix[1] = -signed_sine;
        matrix[2] = 0.0f;
        matrix[4] = signed_sine;
        matrix[5] = cosine;
        matrix[6] = 0.0f;
        matrix[8] = 0.0f;
        matrix[9] = 0.0f;
        matrix[10] = 1.0f;
    } else {
        const float cross = (1.0f - cosine) * x * z;
        matrix[0] = fmaf(1.0f - cosine, x * x, cosine);
        matrix[1] = -z * sine;
        matrix[2] = cross;
        matrix[4] = z * sine;
        matrix[5] = cosine;
        matrix[6] = -x * sine;
        matrix[8] = cross;
        matrix[9] = x * sine;
        matrix[10] = fmaf(1.0f - cosine, z * z, cosine);
    }
}

void vf3_st0b_motion_step(vf3_st0b_motion *motion, const vf3_st0b_load *loads, size_t load_count)
{
    /* Corner depth feeds 0x8C0879DA's traveling wave, then buoyancy
     * feeds the same force accumulator as contacts with the raft. */
    static const float mass[VF3_ST0B_PLATFORM_COUNT] = {120, 100, 120, 90, 130, 120, 100, 110};
    static const float keel[VF3_ST0B_PLATFORM_COUNT] = {
        -0x1.333332p-2f, -0x1.147aep-2f, -0x1.147aep-2f, -0x1.eb851ep-3f,
        -0x1.147aep-2f, -0x1.147aep-2f, -0x1.147aep-2f, -0x1.851eb8p-1f
    };
    const float decay = 0x1.d70a3cp-1f;
    const int rounding = fegetround();
    fesetround(FE_TOWARDZERO);
    for (size_t i = 0; i < load_count; ++i) {
        const float *position = loads[i].position;
        const unsigned slot = platform_at(motion->platforms, position[0], position[2]);
        if (slot < VF3_ST0B_PLATFORM_COUNT) {
            const float *center = motion->platforms[slot].matrix + 12;
            const float point[3] = {position[0], position[1], 2.0f * center[2] - position[2]};
            apply_vertical_force(&motion->regions[slot], center, point, 1.0f / mass[slot],
                                 loads[i].force);
        }
    }
    for (unsigned slot = 0; slot < VF3_ST0B_PLATFORM_COUNT; ++slot) {
        vf3_st0b_platform *platform = &motion->platforms[slot];
        vf3_st0b_region_motion *region = &motion->regions[slot];
        const float half_x = platform->size_xz[0] * 0.5f;
        const float half_z = platform->size_xz[1] * 0.5f;
        float corners[4][3] = {{-half_x, keel[slot], half_z}, {-half_x, keel[slot], -half_z},
                               {half_x, keel[slot], -half_z}, {half_x, keel[slot], half_z}};
        if (slot == VF3_ST0B_PLATFORM_COUNT - 1) {
            corners[0][0] = corners[1][0] = 0.0f;
            corners[0][1] = corners[1][1] = -0x1.0f5c28p-1f;
            corners[0][2] = -0x1.2e24dcp+1f;
            corners[1][2] = 0x1.2e24dcp+1f;
            corners[2][1] = corners[3][1] = keel[slot];
            corners[2][0] = -half_x;
            corners[3][2] = corners[2][2] = 0.0f;
        }
        const float reciprocal_mass = 1.0f / mass[slot];
        for (unsigned i = 0; i < 4; ++i) {
            float point[3];
            vf3_native_matrix_transform_point(platform->matrix, corners[i], point);
            const uint16_t turn = (uint16_t)(68 * ((int)(point[0] * 100.0f) + motion->phase));
            const float surface = fmaf(0x1.47ae14p-4f, st0b_sin(turn), 0x1.5eb85p+1f);
            const float immersion = fmaxf(0.0f, surface - point[1]);
            const float depth = i == 3 ? immersion : fminf(immersion, -corners[i][1]);
            apply_vertical_force(region, platform->matrix + 12, point, reciprocal_mass, depth * 1.5f);
        }
        region->vertical_speed = fmaf(decay, region->vertical_speed, -0x1.3a92a2p-9f);
        region->torque_length *= decay;
        platform->matrix[13] += region->vertical_speed;
        platform_rotate(platform->matrix, region);
    }
    motion->phase = (uint16_t)(motion->phase - 10u);
    fesetround(rounding);
}

void vf3_platform_response_preview(vf3_st0b_platform output[VF3_ST0B_PLATFORM_COUNT],
    const vf3_st0b_platform base[VF3_ST0B_PLATFORM_COUNT], float offsets[VF3_ST0B_PLATFORM_COUNT],
    const float anchors[][2], size_t anchor_count)
{
    /* Preview model: each load adds 0.08 world units of vertical compliance.
     * The platform moves 15% of the remaining distance on each active tick. */
    const float settle_fraction = 0.15f;
    const float deflection_per_actor = 0.08f;
    unsigned loads[VF3_ST0B_PLATFORM_COUNT] = {0};
    for (size_t i = 0; i < anchor_count; ++i) {
        const unsigned slot = platform_at(base, anchors[i][0], anchors[i][1]);
        if (slot < VF3_ST0B_PLATFORM_COUNT)
            ++loads[slot];
    }
    for (unsigned slot = 0; slot < VF3_ST0B_PLATFORM_COUNT; ++slot) {
        const float target = -deflection_per_actor * loads[slot];
        offsets[slot] += settle_fraction * (target - offsets[slot]);
        output[slot] = base[slot];
        output[slot].matrix[13] += offsets[slot];
    }
}

float vf3_st0b_terrain_height(const uint8_t *grid,
    const vf3_st0b_platform platforms[VF3_ST0B_PLATFORM_COUNT], float x, float z)
{
    const int rounding = fegetround();
    fesetround(FE_TOWARDZERO);
    x = fminf(12.0f, fmaxf(-12.0f, x));
    z = fminf(12.0f, fmaxf(-12.0f, z));
    float height = st0b_grid_height(grid, x, z);
    const unsigned slot = platform_at(platforms, x, z);
    if (slot < VF3_ST0B_PLATFORM_COUNT) {
        const vf3_st0b_platform *region = &platforms[slot];
        /* 0x0C087ACE removes the base origin and negates local Z before
         * transforming the collision point with the first region matrix. */
        const float local_x = x - region->origin[0];
        const float local_y = height - region->origin[1];
        const float local_z = -(z - region->origin[2]);
        const float *m = region->matrix;
        volatile double y = (double)m[1] * local_x;
        y += (double)m[5] * local_y;
        y += (double)m[9] * local_z;
        y += m[13];
        volatile float transformed = (float)y;
        height = transformed;
    }
    fesetround(rounding);
    return height;
}
