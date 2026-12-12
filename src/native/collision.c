/* Finite capsule contact geometry for the native fight runtime.
 *
 * VF3's readable hitbox_overlap routine scans 28 capsule pairs per fighter,
 * after applying character participation masks and radius scaling. This
 * module ports the geometric query behind that scan into ordinary C data.
 * Actor layout, per-character masks and radius-table selection remain in the
 * caller, so the standalone path has no guest memory dependency.
 */
#include "collision.h"
#include "matrix.h"

#include <math.h>
#include <string.h>

#include "collision_tables.inc"

#define ACTOR_PROFILE_FLAG UINT32_C(0x00800000)
#define RADIUS_GROWTH_FILTER UINT32_C(0xFEF7E7CF)
#define RADIUS_GROWTH_FACTOR 1.2f

float vf3_native_capsule_radius(uint8_t kind, size_t capsule)
{
    if (kind >= VF3_NATIVE_CAPSULE_KIND_COUNT || capsule >= VF3_NATIVE_CAPSULE_LIMIT)
        return 0.0f;
    return vf3_native_collision_radii[kind][capsule];
}

static float dot3(const float a[3], const float b[3])
{
    return a[0] * b[0] + a[1] * b[1] + a[2] * b[2];
}

static float clamp01(float value)
{
    if (value < 0.0f) return 0.0f;
    if (value > 1.0f) return 1.0f;
    return value;
}

static int valid_capsule(const vf3_native_capsule *capsule)
{
    if (!capsule || !isfinite(capsule->radius) || capsule->radius < 0.0f)
        return 0;
    for (size_t axis = 0; axis < 3; ++axis)
        if (!isfinite(capsule->first[axis]) ||
            !isfinite(capsule->second[axis]))
            return 0;
    return 1;
}

int vf3_native_capsule_apply_actor_profile(
    vf3_native_capsule capsules[VF3_NATIVE_CAPSULE_LIMIT],
    uint8_t radius_kind, uint8_t mask_kind,
    uint32_t actor_flags, uint32_t actor_word76, uint8_t radius_mode)
{
    vf3_native_capsule prepared[VF3_NATIVE_CAPSULE_LIMIT];
    uint32_t growth_mask = 0;
    uint32_t distance_mask = 0;

    if (!capsules || radius_kind >= VF3_NATIVE_CAPSULE_KIND_COUNT ||
        mask_kind >= VF3_NATIVE_CAPSULE_KIND_COUNT)
        return -1;
    for (size_t i = 0; i < VF3_NATIVE_CAPSULE_LIMIT; ++i)
        if (!valid_capsule(&capsules[i]))
            return -1;

    if (actor_flags & ACTOR_PROFILE_FLAG) {
        const uint32_t type_mask = vf3_native_collision_masks[mask_kind];
        growth_mask = type_mask & RADIUS_GROWTH_FILTER;
        if (!(actor_word76 & 32u))
            distance_mask = type_mask;
    }

    memcpy(prepared, capsules, sizeof prepared);
    for (size_t i = 0; i < VF3_NATIVE_CAPSULE_LIMIT; ++i) {
        const uint32_t bit = UINT32_C(0x80000000) >> i;
        if (!(radius_mode & 2u)) {
            float radius = vf3_native_collision_radii[radius_kind][i];
            if (growth_mask & bit)
                radius *= RADIUS_GROWTH_FACTOR;
            if (i == 2 && (actor_flags & ACTOR_PROFILE_FLAG))
                radius *= RADIUS_GROWTH_FACTOR;
            prepared[i].radius = radius;
        }
        prepared[i].distance_excluded = (distance_mask & bit) != 0;
    }

    memcpy(capsules, prepared, sizeof prepared);
    return 0;
}

/* Squared distance between two closed line segments. Handles point capsules
 * and parallel segments without dividing by a zero-length denominator. */
static float segment_distance_squared(const vf3_native_capsule *a,
                                      const vf3_native_capsule *b)
{
    float d1[3], d2[3], r[3];
    for (size_t axis = 0; axis < 3; ++axis) {
        d1[axis] = a->second[axis] - a->first[axis];
        d2[axis] = b->second[axis] - b->first[axis];
        r[axis] = a->first[axis] - b->first[axis];
    }

    const float aa = dot3(d1, d1);
    const float ee = dot3(d2, d2);
    const float ff = dot3(d2, r);
    float s = 0.0f, t = 0.0f;

    if (aa <= 0.0f && ee <= 0.0f) {
        /* Both capsules reduce to spheres. */
    } else if (aa <= 0.0f) {
        t = clamp01(ff / ee);
    } else {
        const float cc = dot3(d1, r);
        if (ee <= 0.0f) {
            s = clamp01(-cc / aa);
        } else {
            const float bb = dot3(d1, d2);
            const float denominator = aa * ee - bb * bb;
            if (denominator > 0.0f)
                s = clamp01((bb * ff - cc * ee) / denominator);
            t = (bb * s + ff) / ee;
            if (t < 0.0f) {
                t = 0.0f;
                s = clamp01(-cc / aa);
            } else if (t > 1.0f) {
                t = 1.0f;
                s = clamp01((bb - cc) / aa);
            }
        }
    }

    float delta[3];
    for (size_t axis = 0; axis < 3; ++axis)
        delta[axis] = r[axis] + s * d1[axis] - t * d2[axis];
    return dot3(delta, delta);
}

int vf3_native_capsule_collide(
    const vf3_native_capsule *a, size_t a_count,
    const vf3_native_capsule *b, size_t b_count,
    vf3_native_collision_result *out)
{
    vf3_native_collision_result result;
    int found_pair = 0;

    if (!out || a_count > VF3_NATIVE_CAPSULE_LIMIT ||
        b_count > VF3_NATIVE_CAPSULE_LIMIT ||
        (a_count && !a) || (b_count && !b))
        return -1;
    for (size_t i = 0; i < a_count; ++i)
        if (!valid_capsule(&a[i])) return -1;
    for (size_t j = 0; j < b_count; ++j)
        if (!valid_capsule(&b[j])) return -1;

    memset(&result, 0, sizeof result);
    result.minimum_surface_gap = 0.0f;
    for (size_t i = 0; i < a_count; ++i) {
        if (!a[i].enabled) continue;
        for (size_t j = 0; j < b_count; ++j) {
            if (!b[j].enabled) continue;
            const float radius = a[i].radius + b[j].radius;
            const float distance_squared = segment_distance_squared(&a[i], &b[j]);
            if (!a[i].distance_excluded && !b[j].distance_excluded) {
                const float surface_gap = sqrtf(distance_squared) - radius;
                if (!found_pair || surface_gap < result.minimum_surface_gap) {
                    result.minimum_surface_gap = surface_gap;
                    found_pair = 1;
                }
            }
            if (distance_squared > radius * radius) continue;
            result.a_hits[i] |= (uint32_t)1u << j;
            result.b_hits[j] |= (uint32_t)1u << i;
            ++result.overlap_pairs;
        }
    }

    if (!found_pair)
        result.minimum_surface_gap = 0.0f;
    *out = result;
    return 0;
}

void vf3_native_pose_capsules(vf3_native_capsule capsules[VF3_NATIVE_CAPSULE_LIMIT],
    const vf3_native_fighter *fighter, const float origin[3],
    const float joints[][16], vf3_native_action strike)
{
    /* Image radius indices are paired here with the visible rig's joints.
     * This is the preview match's subset of segments. */
    static const struct {
        uint8_t first, second, radius;
        vf3_native_action strike;
    } segments[] = {
        {0, 1, 0, VF3_NATIVE_IDLE}, {1, 1, 2, VF3_NATIVE_IDLE},
        {3, 4, 4, VF3_NATIVE_IDLE}, {4, 5, 5, VF3_NATIVE_ACTION_PUNCH},
        {7, 8, 9, VF3_NATIVE_IDLE}, {8, 9, 10, VF3_NATIVE_ACTION_PUNCH},
        {12, 13, 15, VF3_NATIVE_IDLE}, {13, 14, 17, VF3_NATIVE_ACTION_KICK},
        {15, 16, 22, VF3_NATIVE_IDLE}, {16, 17, 24, VF3_NATIVE_ACTION_KICK},
        {5, 5, 6, VF3_NATIVE_ACTION_THROW}, {9, 9, 11, VF3_NATIVE_ACTION_THROW},
        {14, 14, 19, VF3_NATIVE_ACTION_KICK}, {17, 17, 26, VF3_NATIVE_ACTION_KICK},
    };
    memset(capsules, 0, VF3_NATIVE_CAPSULE_LIMIT * sizeof *capsules);
    if (fighter->fighter_kind >= VF3_NATIVE_CAPSULE_KIND_COUNT)
        return;

    for (size_t i = 0; i < sizeof segments / sizeof segments[0]; ++i) {
        const vf3_native_action limb = segments[i].strike;
        const int point = segments[i].first == segments[i].second;
        const int hand = point && limb == VF3_NATIVE_ACTION_THROW;
        const int foot = point && limb == VF3_NATIVE_ACTION_KICK;
        if (strike != VF3_NATIVE_IDLE && strike != limb &&
            !(strike == VF3_NATIVE_ACTION_PUNCH && hand))
            continue;
        vf3_native_capsule *capsule = &capsules[segments[i].radius];
        capsule->enabled = 1;
        capsule->radius = vf3_native_collision_radii[fighter->fighter_kind][segments[i].radius];
        const float *first = &joints[segments[i].first][12];
        const float *second = &joints[segments[i].second][12];
        float tip[3];
        if (hand || foot) {
            /* Distal centers stay inside the visible hand and boot meshes.
             * Coordinates use ROB_AKI/WO2 slots 34, 35 and 36 bounds. */
            const int wolf = fighter->fighter_kind == 7;
            const float distal[3] = {hand ? (wolf ? 0.149528f : 0.147352f) - capsule->radius : 0.0f,
                                    foot ? -0.0988f : 0.0f,
                                    foot ? (wolf ? -0.266752f : -0.228801f) + capsule->radius : 0.0f};
            vf3_native_matrix_transform_point(joints[segments[i].second], distal, tip);
            second = tip;
        }
        for (size_t axis = 0; axis < 3; ++axis) {
            const float sign = axis == 0 ? (float)fighter->facing : 1.0f;
            capsule->first[axis] = origin[axis] + sign * first[axis];
            capsule->second[axis] = origin[axis] + sign * second[axis];
        }
    }
}
