#include "fight_camera.h"

#include "fight/c678e_tbl.h"
#include "matrix.h"

#include <math.h>
#include <string.h>

static const float turn = 6.28318530717958647692f / 65536.0f;

typedef struct {
    const float (*vertices)[2];
    unsigned edge_count;
} vf3_camera_boundary;

typedef struct {
    float ground_floor, height_distance, vertical_span, target_drop;
} vf3_camera_stage_limits;

#include "camera_profiles.inc"

void vf3_native_camera_anchors(const vf3_camera_actor actors[2], uint32_t camera_flags,
                               float anchors[2][3])
{
    const bool actor_position = ((actors[0].traits & actors[1].traits) & 4u) != 0 ||
        (camera_flags & 1u) != 0;
    const uint32_t state_difference = actors[0].state ^ actors[1].state;
    for (unsigned i = 0; i < 2; ++i) {
        const vf3_camera_actor *actor = &actors[i];
        const float *source = actor->attachment_1;
        if (actor_position && !(actor->flags & 0x08000000u))
            source = (actor->flags & 0x04000000u) ? actor->attachment_10 : actor->position;
        anchors[i][0] = source[0];
        anchors[i][1] = source[1];
        anchors[i][2] = -source[2];
        if ((actor->state & 0x2000u) &&
            ((state_difference & 0x2000u) || !(state_difference & 0x08000000u))) {
            const float correction = (actor->state & 0x08000000u) ? -.4f : .4f;
            const float angle = actor->correction_angle * turn;
            anchors[i][0] += correction * cosf(angle);
            anchors[i][2] += correction * sinf(angle);
        }
    }
}

vf3_camera_profile vf3_native_camera_normal_profile(void)
{
    return profiles[0];
}

void vf3_native_camera_adjust_profile(vf3_camera_profile *profile, uint8_t stage,
    uint32_t camera_flags, uint32_t common_actor_flags,
    const vf3_camera_profile_actor actors[2], uint32_t random_word,
    unsigned *style, float weight)
{
    const uint32_t requested = (actors[0].flags | actors[1].flags) & 0x2000u;
    bool continuing = requested != 0;
    for (unsigned i = 0; i < 2; ++i) {
        if ((actors[i].flags & 0x2000u) &&
            ((actors[i].previous_flags & 0x1000u) ||
             actors[i].frame - 64 < actors[i].previous_frame))
            continuing = false;
    }
    if (!continuing)
        *style = 0;
    else if (!*style)
        *style = random_word & 3u;

    const unsigned bank = !(common_actor_flags & 4u) ? 16u : (camera_flags & 16u) ? 8u : 0u;
    const unsigned index = (stage_camera_styles[stage & 15u][*style] + bank) / 2u;
    const vf3_camera_profile *target = &profiles[index];
    for (unsigned i = 0; i < 2; ++i)
        profile->anchor_radius[i] = fmaf(weight, target->anchor_radius[i] -
            profile->anchor_radius[i], profile->anchor_radius[i]);
    profile->eye_radius = fmaf(weight, target->eye_radius - profile->eye_radius, profile->eye_radius);
    profile->target_radius = fmaf(weight, target->target_radius - profile->target_radius, profile->target_radius);
    profile->orbit_deadband = fmaf(weight, target->orbit_deadband - profile->orbit_deadband, profile->orbit_deadband);
    profile->orbit_speed_scale = fmaf(weight, target->orbit_speed_scale - profile->orbit_speed_scale,
                                      profile->orbit_speed_scale);
    /* Bank 8 records omit these three destinations. */
    if (bank != 8u) {
        profile->eye_height_offset = fmaf(weight, target->eye_height_offset - profile->eye_height_offset,
                                         profile->eye_height_offset);
        profile->height_base = fmaf(weight, target->height_base - profile->height_base, profile->height_base);
        profile->minimum_distance = fmaf(weight, target->minimum_distance - profile->minimum_distance,
                                         profile->minimum_distance);
    }
}

static int16_t polar_turn(float x, float y)
{
    const float ax = fabsf(x), ay = fabsf(y);
    const float major = fmaxf(ax, ay);
    if (major == 0.0f)
        return 0;
    const unsigned index = (unsigned)(15000.0f * (fminf(ax, ay) / major));
    int angle = vf3_c678e_tbl[index];
    if (ax > ay)
        angle = 0x4000 - angle;
    if (y < 0.0f)
        angle = 0x8000 - angle;
    return (int16_t)(x < 0.0f ? -angle : angle);
}

static float camera_distance(float squared)
{
    return squared < 1.0e-7f ? 0.0f : sqrtf(squared);
}

static float length(const float v[3], float *inverse)
{
    const float squared = fmaf(v[2], v[2], fmaf(v[1], v[1], v[0] * v[0]));
    *inverse = squared < 1.0e-7f ? 0.0f : 1.0f / sqrtf(squared);
    return squared * *inverse;
}

static float orbit_radians(int angle)
{
    const double exact = (double)angle * 9.58729943e-5f;
    const float rounded = (float)exact;
    return fabs((double)rounded) > fabs(exact) ? nextafterf(rounded, 0.0f) : rounded;
}

void vf3_native_camera_orbit(vf3_camera_orbit *orbit, const float anchors[2][3],
                                  const float eye[3], const float target[3], bool reset,
                                  const vf3_camera_profile *profile)
{
    const float dx = anchors[1][0] - anchors[0][0];
    const float dz = anchors[1][2] - anchors[0][2];
    int reference = (int16_t)(polar_turn(-dx, dz) + 0x4000);
    if (reset) {
        *orbit = (vf3_camera_orbit){ .yaw = orbit_radians(reference) };
        return;
    }
    const int visible = polar_turn(eye[0] - target[0], target[2] - eye[2]);
    int yaw = (int)(orbit->yaw * 10430.3779f);
    float velocity = orbit->velocity;
    const bool reverse = ((reference - visible + 0x4000) & 0x8000) != 0;
    if (reverse)
        reference = (int16_t)(reference ^ 0x8000);
    if (reverse != orbit->reverse) {
        yaw = 2 * visible - yaw;
        velocity = -velocity;
    }
    const float error = (float)(int16_t)(reference - yaw) * 9.58729943e-5f;
    const float span = camera_distance(fmaf(dz, dz, dx * dx));
    const float deadband = profile->orbit_deadband;
    if (span > .399999976f && fabsf(error) > deadband) {
        const float acceleration = (copysignf(fabsf(error) - deadband, error) - velocity) * 64.0f;
        const float magnitude = fabsf(acceleration);
        const float gain = velocity * acceleration < 0.0f ? .72f : .24f;
        const float change = copysignf(fminf(magnitude, camera_distance(magnitude) * gain), acceleration);
        velocity += change * .015625f;
        velocity = copysignf(fminf(fabsf(velocity), profile->orbit_speed_scale * fabsf(error)), velocity);
    } else {
        velocity *= fabsf(error) > deadband * .32f ? .72f : 0.0f;
    }
    const int16_t step = (int16_t)(int)(velocity * 10430.3779f);
    orbit->yaw = orbit_radians((int16_t)(yaw + step));
    orbit->velocity = orbit_radians(step);
    orbit->reverse = reverse;
}

static float boundary_distance(uint8_t stage, float x, float z)
{
    if (stage == 15u)
        return fabsf(camera_distance(fmaf(z, z, x * x)) - 8.0f);
    const vf3_camera_boundary *boundary = &stage_camera_boundaries[stage];
    float nearest = 8.0f;
    for (unsigned i = 0; i < boundary->edge_count; ++i) {
        const float *a = boundary->vertices[i], *b = boundary->vertices[i + 1];
        const float dx = b[0] - a[0], dz = b[1] - a[1];
        const float length_squared = fmaf(dz, dz, dx * dx);
        const float t = length_squared > 0.0f
            ? fmaf(z - a[1], dz, (x - a[0]) * dx) / length_squared : 0.0f;
        const float px = t >= 0.0f && t <= 1.0f ? a[0] + dx * t : a[0];
        const float pz = t >= 0.0f && t <= 1.0f ? a[1] + dz * t : a[1];
        nearest = fminf(nearest, camera_distance((x - px) * (x - px) + (z - pz) * (z - pz)));
    }
    return nearest;
}

static float camera_eye_ground(uint8_t stage, float x, float z,
    vf3_camera_ground_height ground, const void *context)
{
    /* 0x8C06E1A8 supplies the camera's ground outside these arena edges. */
    switch (stage) {
    case 2:
        return z >= 1.68999982f && z <= 10.7899981f
            ? fmaf(.0659340993f, z, 2.28857112f) : 2.39999986f;
    case 4:
        return 6.79999971f + (x >= 5.0f ? fmaf(.266666651f, x, -1.33333302f) : 0.0f) +
                             (z >= 5.0f ? fmaf(.266666651f, z, -1.33333302f) : 0.0f);
    case 6:
        if (x > -6.0f && x < 5.0f && z > -7.0f && z < 5.0f)
            return ground(context, x, z);
        return 2.39999986f +
            (x < 5.0f ? 0.0f : x < 16.0f ? fmaf(.272727251f, x, -1.36363602f) : 3.0f) +
            (z < 5.0f ? 0.0f : z < 16.0f ? fmaf(.272727251f, z, -1.36363602f) : 3.0f);
    case 9:
        return fmaf(.18309854f, z, 7.59154892f);
    default:
        return ground(context, x, z);
    }
}

static void contain_eye(uint8_t stage, float eye[3], const float target[3])
{
    const vf3_camera_boundary *boundary = &stage_camera_boundaries[stage];
    const float dx = target[0] - eye[0], dz = target[2] - eye[2];
    for (unsigned i = 0; i < boundary->edge_count; ++i) {
        const float *a = boundary->vertices[i], *b = boundary->vertices[i + 1];
        const float ex = b[0] - a[0], ez = b[1] - a[1];
        const float cross = dx * ez - dz * ex;
        if (cross == 0.0f)
            continue;
        const float ax = a[0] - eye[0], az = a[1] - eye[2];
        const float t = (ax * ez - az * ex) / cross;
        const float u = (ax * dz - az * dx) / cross;
        if (t < 0.0f || t > 1.0f || u < 0.0f || u > 1.0f)
            continue;
        const float norm = camera_distance(fmaf(dz, dz, dx * dx));
        if (norm > 0.0f) {
            eye[0] += dx * t + .8f * dx / norm;
            eye[2] += dz * t + .8f * dz / norm;
        }
        return;
    }
}

static void framing_ray(const float origin[3], const float point[3], float out[3],
                        bool normalize)
{
    for (unsigned axis = 0; axis < 3; ++axis)
        out[axis] = point[axis] - origin[axis];
    float inverse;
    const float distance = length(out, &inverse);
    /* 0x8C08FCCA scales the first actor ray by distance. The second actor
     * and aim rays are normalized. */
    const float scale = normalize ? inverse : distance;
    for (unsigned axis = 0; axis < 3; ++axis)
        out[axis] *= scale;
}

static float framing_distance_scale(const vf3_camera_framing *framing,
                                    const vf3_camera_filter *camera)
{
    const int half_lens = camera->lens / 2;
    const float cutoff = cosf((float)(half_lens - 1024) * turn);
    float aim[3];
    framing_ray(camera->eye, camera->target, aim, true);
    float extension = 0.0f;
    for (unsigned actor = 0; actor < 2; ++actor) {
        float ray[3];
        framing_ray(camera->eye, framing->anchor[actor], ray, actor != 0);
        const float dot = fmaf(aim[2], ray[2], fmaf(aim[1], ray[1], aim[0] * ray[0]));
        extension += fmaxf(0.0f, cutoff - dot);
    }
    const float gain = fmaf(2.0f, extension, 1.0f);
    return gain * gain;
}

void vf3_native_camera_frame(vf3_camera_framing *framing,
                                  const vf3_camera_filter *camera,
                                  const vf3_camera_profile *profile,
                                  vf3_camera_ground_height ground, const void *context,
                                  float eye[3], float target[3])
{
    const float *a = framing->anchor[0], *b = framing->anchor[1];
    const uint8_t stage = framing->stage & 15u;
    const vf3_camera_stage_limits *limits = &camera_stage_limits[stage];
    const float dx = b[0] - a[0], dz = b[2] - a[2];
    float bias = 0.0f;
    if (framing->follow_both) {
        const float edge_a = fminf(4.0f, boundary_distance(stage, a[0], a[2]));
        const float edge_b = fminf(4.0f, boundary_distance(stage, b[0], b[2]));
        const float delta = edge_a - edge_b;
        const float span = fmaxf(1.0f, camera_distance(fmaf(dz, dz, dx * dx)));
        bias = copysignf(fminf(.4f, fminf(4.0f - edge_a, 4.0f - edge_b) *
                             fabsf(delta) / (8.0f * span)), delta);
    }
    const float weight = .5f + bias;
    const float tx = fmaf(weight, b[0], (1.0f - weight) * a[0]);
    const float tz = fmaf(weight, b[2], (1.0f - weight) * a[2]);
    framing->edge_bias = 2.0f * bias;

    const float *filtered_a = framing->filtered_anchor[0];
    const float *filtered_b = framing->filtered_anchor[1];
    const float fx = filtered_b[0] - filtered_a[0], fz = filtered_b[2] - filtered_a[2];
    const float span = camera_distance(fmaf(fz, fz, fx * fx));
    const float ground_a = fmaxf(limits->ground_floor, ground(context, filtered_a[0], filtered_a[2]));
    const float ground_b = fmaxf(limits->ground_floor, ground(context, filtered_b[0], filtered_b[2]));
    const float above_ground = filtered_a[1] > filtered_b[1] ?
        filtered_a[1] - ground_a : filtered_b[1] - ground_b;
    const float tall = fmaxf(fabsf(filtered_b[1] - filtered_a[1]),
                             fabsf(above_ground));
    const float half_lens = (float)(camera->lens / 2);
    const float horizontal = (float)(int)(half_lens * fminf(.8f, fmaf(span, .03f, .56f)));
    const float vertical = (float)(int)(half_lens * fmaxf(.48f, fmaf(tall, .0099999979f, .4f)));
    const float min_distance = profile->minimum_distance +
        ((framing->actor_kind[0] == 12 || framing->actor_kind[1] == 12) ? .4f : 0.0f);
    const float projected = fmaxf(.5f * span / tanf(horizontal * turn),
                              fminf(limits->vertical_span, .5f * tall / tanf(vertical * turn)));
    const float boundary = (4.0f - fminf(4.0f, boundary_distance(stage, tx, tz))) *
        .32f * fabsf(framing->edge_bias);
    const float scale = framing->reset ? 1.0f : framing_distance_scale(framing, camera);
    const float distance = (fmaxf(min_distance, projected) + boundary) * scale;
    const float sign = framing->reverse_orbit ? 1.0f : -1.0f;
    const int yaw = (int)(framing->yaw * 10430.3779f) +
        (int)(sign * profile->orbit_deadband * framing->edge_bias * 10430.3779f);
    eye[0] = fmaf(sinf((float)yaw * turn), distance, tx);
    eye[2] = fmaf(-cosf((float)yaw * turn), distance, tz);
    target[0] = tx;
    target[2] = tz;
    const float height = fmaf(.16f, fminf(distance, limits->height_distance), profile->height_base);
    float ground_probe[3] = {eye[0], 0.0f, eye[2]};
    if (stage != 2u && stage != 4u && stage != 6u && stage != 9u)
        contain_eye(stage, ground_probe, target);
    const float eye_floor = stage == 11 ? 0.0f : fmaxf(limits->ground_floor,
        camera_eye_ground(stage, ground_probe[0], ground_probe[2], ground, context));
    const float target_floor = stage == 11 ? 0.0f :
        fmaxf(limits->ground_floor, ground(context, target[0], target[2]));
    eye[1] = height + profile->eye_height_offset + eye_floor;
    target[1] = height + target_floor;
    if (fmaxf(0.0f, eye[1] - target[1]) <= profile->eye_height_offset)
        eye[1] = fmaxf(eye[1], target[1]);
    target[1] = fmaxf(target[1], eye[1] - limits->target_drop);
}

void vf3_native_camera_motion(vf3_camera_motion *motion, const float input[3],
                              const vf3_camera_motion_parameters *parameters,
                              uint32_t flags)
{
    if (flags & (2u | 4u))
        memcpy(motion->position, input, sizeof motion->position);

    float delta[3], inverse;
    for (unsigned axis = 0; axis < 3; ++axis)
        delta[axis] = input[axis] - motion->position[axis];
    const float distance = length(delta, &inverse);
    if (distance > parameters->radius) {
        float acceleration[3];
        for (unsigned axis = 0; axis < 3; ++axis)
            acceleration[axis] = (delta[axis] * inverse) *
                (distance - parameters->radius) - motion->velocity[axis];
        if (!(flags & 32u)) {
            float inverse_speed, inverse_acceleration;
            length(motion->velocity, &inverse_speed);
            const float magnitude = length(acceleration, &inverse_acceleration);
            const float dot = fmaf(acceleration[2] * inverse_acceleration,
                motion->velocity[2] * inverse_speed,
                fmaf(acceleration[1] * inverse_acceleration,
                    motion->velocity[1] * inverse_speed,
                    (acceleration[0] * inverse_acceleration) *
                    (motion->velocity[0] * inverse_speed)));
            const float mix = fabsf(dot);
            const float directional = dot < 0.0f ? parameters->opposing_acceleration
                                                 : parameters->aligned_acceleration;
            const float average = (parameters->aligned_acceleration +
                                   parameters->opposing_acceleration) * 0.5f;
            const float gain = fmaf(1.0f - mix, average, mix * directional);
            const float scaled = magnitude * 64.0f;
            const float scale = fminf(scaled, gain * camera_distance(scaled)) * 0.015625f;
            for (unsigned axis = 0; axis < 3; ++axis)
                acceleration[axis] = (acceleration[axis] * inverse_acceleration) * scale;
        }
        for (unsigned axis = 0; axis < 3; ++axis)
            motion->velocity[axis] += acceleration[axis];
        if (!(flags & 32u)) {
            const float limit = distance * parameters->speed_limit_scale;
            if (length(motion->velocity, &inverse) > limit)
                for (unsigned axis = 0; axis < 3; ++axis)
                    motion->velocity[axis] = (motion->velocity[axis] * inverse) * limit;
        }
    } else {
        const float damping = !(flags & 32u) &&
            distance > parameters->radius * parameters->damping_radius_scale
            ? parameters->damping : 0.0f;
        for (unsigned axis = 0; axis < 3; ++axis)
            motion->velocity[axis] *= damping;
    }
    for (unsigned axis = 0; axis < 3; ++axis)
        motion->position[axis] += motion->velocity[axis];
}

static void approach(float position[3], const float target[3], vf3_camera_gain gain)
{
    const float dx = target[0] - position[0];
    const float dy = target[1] - position[1];
    const float dz = target[2] - position[2];
    const float distance = camera_distance(fmaf(dz, dz, fmaf(dy, dy, dx * dx)));
    const float fraction = fmaxf(gain.minimum, fmaf(distance, gain.slope, gain.base));
    position[0] = fmaf(fraction, dx, position[0]);
    position[1] = fmaf(fraction, dy, position[1]);
    position[2] = fmaf(fraction, dz, position[2]);
}

static int floor_div(int value, int divisor)
{
    return (value < 0 ? value - divisor + 1 : value) / divisor;
}

static void camera_aim(vf3_camera_filter *camera, bool cinematic)
{
    const float dx = camera->target[0] - camera->eye[0];
    const float dy = camera->target[1] - camera->eye[1];
    const float dz = camera->target[2] - camera->eye[2];
    const float horizontal = cinematic ? sqrtf(fmaf(dx, dx, dz * dz))
                                       : camera_distance(fmaf(dz, dz, dx * dx));
    camera->pitch = polar_turn(dy, horizontal);
    camera->yaw = polar_turn(-dx, dz);
}

vf3_camera_filter vf3_native_camera_look_at(const float eye[3], const float target[3], uint16_t lens)
{
    vf3_camera_filter camera = { .lens = lens };
    memcpy(camera.eye, eye, sizeof camera.eye);
    memcpy(camera.target, target, sizeof camera.target);
    camera_aim(&camera, true);
    if (camera.yaw == 0)
        camera.yaw = 1;
    return camera;
}

void vf3_native_camera_cinematic_follow(vf3_camera_filter *camera, uint32_t *flags,
    unsigned phase, const float eye[3], const float target[3], uint16_t lens)
{
    float weight = phase == 3u ? .0599999987f : .099999994f;
    if (*flags & 0x10000u)
        weight = phase == 1u ? .599999964f : .099999994f;
    bool settled = true;
    for (unsigned axis = 0; axis < 3; ++axis) {
        const float delta = eye[axis] - camera->eye[axis];
        settled = settled && fabsf(delta) <= weight;
        camera->eye[axis] = fmaf(weight, delta, camera->eye[axis]);
        camera->target[axis] = fmaf(weight, target[axis] - camera->target[axis],
                                    camera->target[axis]);
    }
    if (settled)
        *flags |= 0x10000u;
    camera->lens += (int16_t)(lens - camera->lens) / 10;
    camera_aim(camera, true);
}

static bool cinematic_side_selected(const vf3_cinematic_scene *scene, uint8_t side)
{
    return scene->presentation != 11 && (scene->side_flags & (side ? 0x2000000u : 0x1000000u));
}

void vf3_native_camera_order(vf3_cinematic_camera *director, uint8_t pair[2],
                             const vf3_cinematic_scene *scene)
{
    if (!(director->flags & 0x100000u)) {
        if (!(scene->round_flags & 0x40000u) || scene->result > 2)
            return;
        pair[0] = scene->result == 2;
        pair[1] = 1 - pair[0];
    }
    director->flags &= ~0x10000u;
}

void vf3_native_camera_direct(vf3_cinematic_camera *director,
                              const vf3_cinematic_scene *scene, uint8_t side)
{
    if (director->flags & 0x100000u) {
        if (scene->wait)
            return;
        director->mode = 7;
    } else {
        if (!(scene->round_flags & 0x40000u) || (scene->result != 1 && scene->result != 2) ||
            !cinematic_side_selected(scene, side))
            return;
        director->mode = 23;
    }
    director->phase = 1;
}

static int cinematic_next_phase(vf3_cinematic_camera *director)
{
    const int phase = (int8_t)director->phase + 1;
    director->flags &= ~0x10000u;
    if (phase >= 4) {
        director->mode = 2;
        director->phase = 0;
        return phase - 1;
    }
    director->phase = (uint8_t)phase;
    return phase;
}

static void cinematic_goals(vf3_camera_filter *camera, vf3_cinematic_camera *director,
    int phase, const vf3_cinematic_actor actors[2],
    const float motion_eye[3], const float second_attachment_1[3])
{
    const vf3_cinematic_actor *first = &actors[0];
    const bool motion_ended = (first->flags & 0x33000u) ||
        ((first->motion_flags & 0x800000u) && first->motion_phase == 4);
    if (phase < 2 && motion_ended) {
        director->flags = (director->flags | 0x20000u) & ~0x10000u;
        director->phase = 2;
        phase = 2;
    } else if (phase == 2 && (director->flags & 0x20000u) && !motion_ended) {
        director->flags &= ~0x30000u;
        director->phase = 1;
        phase = 1;
    }

    const float *a = first->attachment_10;
    const float *b = actors[1].attachment_10;
    float eye[3], target[3];
    uint16_t lens;
    if (phase < 2) {
        memcpy(eye, motion_eye, sizeof eye);
        memcpy(target, second_attachment_1, sizeof target);
        eye[2] = -eye[2];
        target[2] = -target[2];
        lens = 0x3000;
    } else if (phase == 2) {
        director->flags |= 0x80000u;
        const float angle = (uint16_t)(0x7fff - first->heading) * turn;
        eye[0] = a[0] + sinf(angle);
        eye[1] = a[1] + 1.5f;
        eye[2] = cosf(angle) - a[2];
        target[0] = b[0];
        target[1] = b[1] - 0x1.333332p-2f;
        target[2] = -b[2];
        lens = 0x2800;
    } else {
        director->flags &= ~0x80000u;
        const uint16_t side_angle = first->side ? 0xc000u : 0x4000u;
        const float angle = (uint16_t)(side_angle - first->heading) * turn;
        eye[0] = fmaf(6.0f, sinf(angle), a[0]);
        eye[1] = a[1] + 12.0f;
        eye[2] = fmaf(6.0f, cosf(angle), -a[2]);
        target[0] = 0.5f * (a[0] + b[0]);
        target[1] = 0.5f * (a[1] + b[1]);
        target[2] = 0.5f * (-a[2] - b[2]);
        lens = 0x1800;
    }
    vf3_native_camera_cinematic_follow(camera, &director->flags, phase, eye, target, lens);
    const float dx = motion_eye[0] - camera->eye[0];
    const float dy = motion_eye[1] - camera->eye[1];
    const float dz = -motion_eye[2] - camera->eye[2];
    /* 0x8C0C881C compares the smoothed eye to the motion eye in every phase. */
    director->flags &= ~0x40000u;
    if (!((dz * dz + dx * dx) + dy * dy > 0x1.999998p-5f))
        director->flags |= 0x40000u;
    if (director->mode == 2)
        camera->lens_ticks = 64;
}

void vf3_native_camera_mode7(vf3_camera_filter *camera, vf3_cinematic_camera *director,
    uint32_t scene_flags, bool scene_wait, const vf3_cinematic_actor actors[2],
    const float motion_eye[3], const float second_attachment_1[3])
{
    if (director->mode != 7 || (scene_flags & 0x80001u))
        return;
    const int phase = scene_wait ? (int8_t)director->phase : cinematic_next_phase(director);
    cinematic_goals(camera, director, phase, actors, motion_eye, second_attachment_1);
}

void vf3_native_camera_mode23(vf3_camera_filter *camera, vf3_cinematic_camera *director,
    const vf3_cinematic_scene *scene, const vf3_cinematic_actor actors[2],
    const float motion_eye[3], const float second_attachment_1[3])
{
    if (director->mode != 23 || (scene->flags & 0x80001u) || scene->scene != 7)
        return;
    const int phase = cinematic_side_selected(scene, actors[0].side)
        ? cinematic_next_phase(director) : (int8_t)director->phase;
    cinematic_goals(camera, director, phase, actors, motion_eye, second_attachment_1);
}

void vf3_native_camera_filter(vf3_camera_filter *camera, const vf3_camera_goal *goal)
{
    const float lens_axis = fminf(goal->lens_limit,
        fmaxf(goal->lens_floor, goal->lens_distance)) + goal->lens_offset;
    const int desired_lens = 2 * (int)polar_turn(goal->lens_width, lens_axis);
    if (camera->lens_ticks > 0) {
        --camera->lens_ticks;
        const int change = desired_lens - (int16_t)camera->lens;
        camera->lens = (uint16_t)(camera->lens + floor_div(change, 8) + floor_div(change, 16));
    } else {
        camera->lens = (uint16_t)desired_lens;
    }
    if (goal->snap) {
        memcpy(camera->eye, goal->eye, sizeof camera->eye);
        memcpy(camera->target, goal->target, sizeof camera->target);
    } else {
        approach(camera->eye, goal->eye, goal->eye_gain);
        approach(camera->target, goal->target, goal->target_gain);
    }
    camera_aim(camera, false);
}

void vf3_native_camera_view(const vf3_camera_filter *camera, float matrix[16])
{
    const float sy = sinf((float)camera->yaw * turn);
    const float cy = cosf((float)camera->yaw * turn);
    const float sp = sinf(-(float)camera->pitch * turn);
    const float cp = cosf(-(float)camera->pitch * turn);
    const float translation[3] = {-camera->eye[0], -camera->eye[1], camera->eye[2]};
    const float basis[16] = {
        cy, -sy * sp, sy * cp, 0.0f,
        0.0f, cp, sp, 0.0f,
        -sy, -cy * sp, cy * cp, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };
    vf3_native_matrix_translate_local(basis, translation, matrix);
}
