/* Angles and distances of the fight.  Angles are 65536 to the turn.
 *
 * The console rounds toward zero; fight_begin() sets that mode for the whole
 * frame, and products the console adds in one step are written with fmaf. */
#include "fight_number.h"

#ifndef VF3_SOFT_FLOAT
#include <fenv.h>
#endif
#include <math.h>

#pragma STDC FP_CONTRACT OFF

/* 0x0C03A6E0: the sine from a continued fraction for the half angle's tangent. */
float turn_sin(uint32_t angle)
{
#ifdef VF3_SOFT_FLOAT
    float s, c;
    sine_cosine(angle, &s, &c);
    return s;
#endif
    const float half_pi = 0x1.921fb4p+0f;
    const float h = (float)(angle & 0xFFFFu) * 0x1.921fb4p+2f / 65536.0f / 2.0f;
    const int32_t quadrant = (int32_t)(h / half_pi + 0.5f);
    const float y = h - (float)quadrant * half_pi;
    const float square = y * y;
    float fraction = 0.0f;
    for (int k = 11; k >= 3; k -= 2) fraction = square / ((float)k - fraction);
    const float t = y / (1.0f - fraction);
    const float sine = t * 2.0f / fmaf(t, t, 1.0f);
    return quadrant & 1 ? -sine : sine;
}

float turn_cos(uint32_t angle)
{
    angle &= 0xFFFFu;
    if (angle > 0x8000u) angle = 0x10000u - angle;
    return turn_sin(0x4000u - angle);
}

#ifdef VF3_SOFT_FLOAT
/* The same numbers from a table of a quarter turn, which the one who sets up
 * the fight brings along. */
const float *vf3_sines;
void sine_cosine(uint32_t angle, float *sine, float *cosine)
{
    const uint32_t part = angle & 0x3FFFu;
    const float rising = vf3_sines[part], falling = vf3_sines[0x4000u - part];
    switch ((angle >> 14) & 3u) {
    case 0: *sine = rising; *cosine = falling; break;
    case 1: *sine = falling; *cosine = -rising; break;
    case 2: *sine = -rising; *cosine = -falling; break;
    default: *sine = -falling; *cosine = rising; break;
    }
}
#else
void sine_cosine(uint32_t angle, float *sine, float *cosine)
{
    /* volatile: compilers move arithmetic across a change of rounding */
    const int mode = fegetround();
    fesetround(FE_TONEAREST);
    volatile double turned = (double)(angle & 0xFFFFu);
    turned = turned * (3.14159265358979323846 / 32768.0);
    volatile float s = (float)sin(turned), c = (float)cos(turned);
    fesetround(mode);
    *sine = s;
    *cosine = c;
}
#endif

/* The direction of (x, z) from the table of slopes at 0x0C0EAF60; the original
 * returns a full word, of which callers keep what they need. */
int32_t heading(vf3_retail *g, float x, float z)
{
    if (x == 0.0f && z == 0.0f) return 0;
    const float across = fabsf(x), along = fabsf(z);
    const float slope = along > across ? across / along : along / across;
    int32_t angle = s16(g, 0x0C0EAF60u + 2u * (uint32_t)(int32_t)(slope * 0x1.d4cp+13f));
    if (across > along) angle = 0x4000 - angle;
    if (z < 0.0f) return x < 0.0f ? angle - 0x8000 : 0x8000 - angle;
    return x < 0.0f ? -angle : angle;
}

#ifdef VF3_SOFT_FLOAT
int32_t nheading(vf3_retail *g, num x, num z)
{
    if (!x && !z) return 0;
    const num across = x < 0 ? -x : x, along = z < 0 ? -z : z;
    const uint32_t slope = (uint32_t)(along > across ? vf3_scaled(across, 15000, along)
                                                     : vf3_scaled(along, 15000, across));
    int32_t angle = s16(g, 0x0C0EAF60u + 2u * slope);
    if (across > along) angle = 0x4000 - angle;
    if (z < 0) return x < 0 ? angle - 0x8000 : 0x8000 - angle;
    return x < 0 ? -angle : angle;
}
#endif

void turn_pair(uint32_t angle, float *x, float *z)
{
    const float s = turn_sin(angle), c = turn_cos(angle);
    const float from_x = *x, from_z = *z;
    *x = fmaf(from_z, s, c * from_x);
    *z = c * from_z - s * from_x;
}

float inverse_root(float square)
{
#ifdef VF3_SOFT_FLOAT
    return 1.0f / sqrtf(square);
#else
    return (float)(1.0 / sqrt((double)square));
#endif
}

/* The console's reciprocal square root; too short a vector gives 0. */
float inverse_length(float square)
{
    return 0x1.ad7f28p-24f > square ? 0.0f : inverse_root(square);
}

/* The ring's outline is a closed list of corners. */
wall_point nearest_wall(vf3_retail *g, float x, float z)
{
    wall_point wall = { 0 };
    if (stage(g) == 15u) { /* round */
        const float unit = inverse_length(fmaf(z, z, x * x));
        wall.x = x * unit * 8.0f;
        wall.z = z * unit * 8.0f;
    } else {
        uint32_t corner = u32(g, u32(g, G_VIEW) + 0x3C4u);
        uint32_t edges = u32(g, corner);
        float best = 1000.0f;
        corner += 4u;
        for (; edges; --edges, corner += 8u) {
            const float ax = f32(g, corner), az = f32(g, corner + 4u);
            const float bx = f32(g, corner + 8u), bz = f32(g, corner + 12u);
            const float dx = bx - ax, dz = bz - az;
            const float along = fmaf(dz, z - az, dx * (x - ax)) / fmaf(dz, dz, dx * dx);
            float px = bx, pz = bz;
            if (!(along < 0.0f) && !(along > 1.0f)) {
                px = dx * along + ax;
                pz = dz * along + az;
            }
            const float square = (x - px) * (x - px) + (z - pz) * (z - pz);
            const float distance = square * inverse_length(square);
            if (distance < best) {
                best = distance;
                wall.x = px;
                wall.z = pz;
            }
        }
    }
    const float dx = x - wall.x, dz = z - wall.z;
    wall.angle = (int16_t)heading(g, dx, dz);
    if (!(fmaf(dz, z, x * dx) < 0.0f)) wall.angle = (int16_t)(wall.angle ^ 0x8000);
    const float square = (wall.z - z) * (wall.z - z) + (wall.x - x) * (wall.x - x);
    wall.distance = square * inverse_length(square);
    return wall;
}

wall_point fighter_wall(vf3_retail *g, uint32_t f)
{
    return nearest_wall(g, f32(g, f + F_HIPS), -f32(g, f + F_HIPS_Z));
}

/* Height at which each stage counts as out of the ring. */
/* Where the way from one point to another leaves the ring; without a crossing
 * it gives back the start. */
int ring_crossing(vf3_retail *g, float x, float z, float to_x, float to_z, float *at_x, float *at_z)
{
    int32_t way;
    return ring_edge(g, x, z, to_x, to_z, at_x, at_z, &way);
}

/* The same, and which way that edge runs. */
int ring_edge(vf3_retail *g, float x, float z, float to_x, float to_z, float *at_x, float *at_z,
              int32_t *way)
{
    const float dz = z - to_z, dx = to_x - x, along = x * to_z - z * to_x;
    uint32_t corner = u32(g, u32(g, G_VIEW) + 0x3C4u), edges = u32(g, corner);
    float ax = f32(g, corner + 4u), az = f32(g, corner + 8u);
    *at_x = x;
    *at_z = z;
    for (corner += 12u; edges; --edges, corner += 8u) {
        const float bx = f32(g, corner), bz = f32(g, corner + 4u);
        const float ez = az - bz, ex = bx - ax, edge = ax * bz - bx * az;
        const float from = fmaf(ex, z, fmaf(ez, x, edge)), to = fmaf(ex, to_z, fmaf(ez, to_x, edge));
        if (!(from * to > 0.0f)) {
            const float a = fmaf(dx, az, fmaf(dz, ax, along)), b = fmaf(dx, bz, fmaf(dz, bx, along));
            if (!(a * b > 0.0f)) {
                *at_x = (dx * edge - along * ex) / (dz * ex - dx * ez);
                *at_z = (dz * edge - along * ez) / (dx * ez - dz * ex);
                *way = (int16_t)heading(g, ax - bx, ez);
                return 1;
            }
        }
        ax = bx;
        az = bz;
    }
    return 0;
}

float ring_floor(const vf3_retail *g)
{
    return f32(g, 0x0C10FCD4u + 4u * stage(g));
}

/* The game's floating point rounds toward zero and has no denormals. */
#if defined(VF3_SOFT_FLOAT) /* its routines round that way by themselves */
fight_float fight_float_begin(void) { return 0; }
void fight_float_end(fight_float last) { (void)last; }
#elif defined(_MSC_VER)
#include <float.h>
fight_float fight_float_begin(void)
{
    unsigned int last = 0, now;
    _controlfp_s(&last, 0, 0);
    _controlfp_s(&now, _RC_CHOP | _DN_FLUSH, _MCW_RC | _MCW_DN);
    return last;
}
void fight_float_end(fight_float last)
{
    unsigned int now;
    _controlfp_s(&now, (unsigned int)last, _MCW_RC | _MCW_DN);
}
#elif defined(__aarch64__)
fight_float fight_float_begin(void)
{
    fight_float last;
    __asm__ volatile("mrs %0, fpcr" : "=r"(last));
    __asm__ volatile("msr fpcr, %0" : : "r"((uint64_t)0x01C00000u)); /* flush, toward zero */
    return last;
}
void fight_float_end(fight_float last) { __asm__ volatile("msr fpcr, %0" : : "r"(last)); }
#elif defined(__SSE2__)
#include <immintrin.h>
fight_float fight_float_begin(void)
{
    const fight_float last = _mm_getcsr();
    _mm_setcsr(0xFFC0u); /* flush both ways, toward zero, no traps */
    return last;
}
void fight_float_end(fight_float last) { _mm_setcsr((unsigned int)last); }
#else
#include <fenv.h>
fight_float fight_float_begin(void)
{
    const int last = fegetround();
    fesetround(FE_TOWARDZERO);
    return (fight_float)last;
}
void fight_float_end(fight_float last) { fesetround((int)last); }
#endif
