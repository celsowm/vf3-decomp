#include "title_records.h"

#include <math.h>
#include <string.h>

static uint32_t read_u32(const uint8_t *bytes)
{
    return (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) |
           ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);
}

static float read_f32(const uint8_t *bytes)
{
    const uint32_t bits = read_u32(bytes);
    float value;
    memcpy(&value, &bits, sizeof bits);
    return value;
}

static uint16_t read_u16(const uint8_t *bytes)
{
    return (uint16_t)(bytes[0] | (bytes[1] << 8));
}

enum { TRAVEL_HEADER_SIZE = 12, TRAVEL_VECTOR_SIZE = 12, TRAVEL_TICK_SIZE = 24,
       EYE_ACTOR_SIZE = 10, EYE_TICK_SIZE = 20, YAW_TICK_SIZE = 4,
       POSE_HEADER_SIZE = 8, POSE_FLOAT_END = POSE_HEADER_SIZE + (VF3_TITLE_POSE_CHANNELS + 15) * 4,
       POSE_ACTOR_SIZE = POSE_FLOAT_END + (3 + 2 * 25) * 2,
       POSE_TICK_SIZE = 2 * POSE_ACTOR_SIZE, POSE_CONTEXT_SIZE = 16 };

bool vf3_title_travel_open(const void *data, size_t size, const vf3_title_data *title,
                           vf3_title_travel *out)
{
    const uint8_t *bytes = data;
    if (!bytes || !title || !out || size < TRAVEL_HEADER_SIZE ||
        memcmp(bytes, "VF3TRVL", 7) != 0 || bytes[7] < '1' || bytes[7] > '6' ||
        !title->pair_count ||
        title->pair_count != read_u32(bytes + 8) ||
        title->pair_count > (size - TRAVEL_HEADER_SIZE) / 4)
        return false;

    size_t header = TRAVEL_HEADER_SIZE + title->pair_count * 4;
    bool has_eyes = bytes[7] == '2';
    size_t yaw_ticks = 0;
    if (bytes[7] >= '3') {
        if (size - header < 4)
            return false;
        /* V3 adds a word after the pair counts. Bit 31 retains the eye track,
         * and the other bits give the length of the yaw prefix in ticks. */
        const uint32_t yaw_info = read_u32(bytes + header);
        has_eyes = (yaw_info >> 31) != 0;
        yaw_ticks = yaw_info & 0x7fffffffu;
        header += 4;
        if (!yaw_ticks || yaw_ticks > (size - header) / YAW_TICK_SIZE)
            return false;
    }
    const size_t stride = TRAVEL_TICK_SIZE + (has_eyes ? EYE_TICK_SIZE : 0);
    size_t pose_ticks = 0;
    const size_t context_stride = bytes[7] >= '6' ? 2 * POSE_CONTEXT_SIZE : 0;
    if (bytes[7] >= '4') {
        pose_ticks = read_u32(bytes + TRAVEL_HEADER_SIZE);
        if (bytes[7] >= '5') {
            if (size - header < 4)
                return false;
            pose_ticks = read_u32(bytes + header);
            header += 4;
        }
        if (!pose_ticks || pose_ticks > yaw_ticks ||
            pose_ticks > (size - header) / (POSE_TICK_SIZE + context_stride))
            return false;
    }
    const size_t context_start = size - pose_ticks * context_stride;
    const size_t pose_start = context_start - pose_ticks * POSE_TICK_SIZE;
    if (yaw_ticks > (pose_start - header) / YAW_TICK_SIZE)
        return false;
    const size_t yaw_start = pose_start - yaw_ticks * YAW_TICK_SIZE;
    size_t remaining = yaw_start - header, total_ticks = 0;
    bool yaw_on_pair_boundary = !yaw_ticks;
    bool pose_on_pair_boundary = !pose_ticks;
    for (size_t pair = 0; pair < title->pair_count; ++pair) {
        const uint32_t ticks = read_u32(bytes + TRAVEL_HEADER_SIZE + pair * 4);
        vf3_title_pair_offsets offsets;
        if (!vf3_title_data_pair_offsets(title, pair, &offsets) ||
            ticks != (uint32_t)offsets.duration + 1u || ticks > UINT16_MAX ||
            ticks > remaining / stride)
            return false;
        remaining -= ticks * stride;
        total_ticks += ticks;
        yaw_on_pair_boundary |= yaw_ticks == total_ticks;
        pose_on_pair_boundary |= pose_ticks == total_ticks;
    }
    if (remaining || !yaw_on_pair_boundary || !pose_on_pair_boundary)
        return false;
    const size_t position_end = header + total_ticks * TRAVEL_TICK_SIZE;
    for (size_t offset = header; offset < position_end; offset += 4)
        if (!isfinite(read_f32(bytes + offset)))
            return false;
    if (has_eyes)
        for (size_t offset = position_end + 8; offset < yaw_start; offset += EYE_ACTOR_SIZE)
            if (bytes[offset] > 1u || bytes[offset + 1])
                return false;
    for (size_t sample = pose_start; sample < context_start; sample += POSE_ACTOR_SIZE)
        for (size_t offset = POSE_HEADER_SIZE; offset < POSE_FLOAT_END; offset += 4)
            if (!isfinite(read_f32(bytes + sample + offset)))
                return false;

    *out = (vf3_title_travel){
        .data = bytes, .pair_count = title->pair_count, .positions = bytes + header,
        .eye_turns = has_eyes ? bytes + position_end : NULL,
        .yaw_turns = yaw_ticks ? bytes + yaw_start : NULL, .yaw_ticks = yaw_ticks,
        .poses = pose_ticks ? bytes + pose_start : NULL, .pose_ticks = pose_ticks,
        .pose_context = context_stride ? bytes + context_start : NULL,
    };
    return true;
}

uint16_t vf3_title_travel_ticks(const vf3_title_travel *travel, size_t pair)
{
    return travel && pair < travel->pair_count ?
           (uint16_t)read_u32(travel->data + TRAVEL_HEADER_SIZE + pair * 4) : 0;
}

static bool travel_tick(const vf3_title_travel *travel, size_t pair, uint16_t time,
                        unsigned actor, size_t *tick)
{
    if (actor >= 2 || !time || time > vf3_title_travel_ticks(travel, pair))
        return false;
    *tick = time - 1u;
    for (size_t previous = 0; previous < pair; ++previous)
        *tick += vf3_title_travel_ticks(travel, previous);
    return true;
}

bool vf3_title_travel_position(const vf3_title_travel *travel, size_t pair,
                               uint16_t time, unsigned actor, float position[3])
{
    size_t tick;
    if (!position || !travel_tick(travel, pair, time, actor, &tick))
        return false;
    const size_t offset = tick * TRAVEL_TICK_SIZE + actor * TRAVEL_VECTOR_SIZE;
    for (size_t axis = 0; axis < 3; ++axis)
        position[axis] = read_f32(travel->positions + offset + axis * 4);
    return true;
}

bool vf3_title_travel_yaw(const vf3_title_travel *travel, size_t pair,
                          uint16_t time, unsigned actor, uint16_t *yaw)
{
    size_t tick;
    if (!yaw || !travel_tick(travel, pair, time, actor, &tick) || tick >= travel->yaw_ticks)
        return false;
    const uint8_t *sample = travel->yaw_turns + tick * YAW_TICK_SIZE + actor * 2u;
    *yaw = read_u16(sample);
    return true;
}

bool vf3_title_travel_has_pair_poses(const vf3_title_travel *travel, size_t pair)
{
    size_t tick;
    return travel && travel_tick(travel, pair, vf3_title_travel_ticks(travel, pair), 0, &tick) &&
           tick < travel->pose_ticks;
}

bool vf3_title_travel_pose(const vf3_title_travel *travel, size_t pair,
                           uint16_t time, unsigned actor, vf3_title_pose_sample *pose)
{
    size_t tick;
    if (!pose || !travel || !travel_tick(travel, pair, time, actor, &tick) || tick >= travel->pose_ticks)
        return false;
    const uint8_t *record = travel->poses + tick * POSE_TICK_SIZE + actor * POSE_ACTOR_SIZE;
    pose->flags = read_u32(record);
    pose->motion = read_u16(record + 4);
    pose->frame = read_u16(record + 6);
    const uint8_t *values = record + POSE_HEADER_SIZE;
    for (size_t channel = 0; channel < VF3_TITLE_POSE_CHANNELS; ++channel, values += 4)
        pose->channels[channel] = read_f32(values);
    for (size_t i = 0; i < 15; ++i, values += 4)
        pose->aim.offsets[i] = read_f32(values);
    for (size_t i = 0; i < 3; ++i, values += 2)
        pose->aim.corrections[i] = read_u16(values);
    for (size_t hand = 0; hand < 2; ++hand)
        for (size_t turn = 0; turn < 25; ++turn, values += 2)
            pose->hand_turns[hand][turn] = (int16_t)read_u16(values);
    pose->aim.has_context = false;
    pose->aim.support_flags = 0;
    memset(pose->aim.basis_turns, 0, sizeof pose->aim.basis_turns);
    memset(pose->aim.facing, 0, sizeof pose->aim.facing);
    if (travel->pose_context) {
        const uint8_t *context = travel->pose_context + (tick * 2u + actor) * POSE_CONTEXT_SIZE;
        pose->aim.has_context = true;
        pose->aim.support_flags = read_u32(context);
        pose->aim.basis_turns[0] = read_u16(context + 4);
        pose->aim.basis_turns[1] = read_u16(context + 6);
        pose->aim.facing[0] = read_u32(context + 8);
        pose->aim.facing[1] = read_u32(context + 12);
    }
    return true;
}

bool vf3_title_travel_eye_turns(const vf3_title_travel *travel, size_t pair,
                               uint16_t time, unsigned actor, uint16_t turns[2][2],
                               bool *submitted)
{
    size_t tick;
    if (!turns || !submitted || !travel || !travel->eye_turns ||
        !travel_tick(travel, pair, time, actor, &tick))
        return false;
    const uint8_t *record = travel->eye_turns + tick * EYE_TICK_SIZE + actor * EYE_ACTOR_SIZE;
    for (size_t side = 0; side < 2; ++side) {
        const uint32_t word = read_u32(record + side * 4);
        turns[side][0] = (uint16_t)word;
        turns[side][1] = (uint16_t)(word >> 16);
    }
    *submitted = record[8] != 0;
    return true;
}

bool vf3_title_actor_read(const void *data, size_t size, size_t offset,
                          vf3_title_actor_record *out)
{
    if (!data || !out || offset > size || size - offset < VF3_TITLE_ACTOR_RECORD_SIZE)
        return false;

    const uint8_t *bytes = (const uint8_t *)data + offset;
    const vf3_title_actor_record record = {
        read_u32(bytes), read_u32(bytes + 4), read_u32(bytes + 8)
    };
    *out = record;
    return true;
}

bool vf3_title_camera_read(const void *data, size_t size, size_t offset,
                           vf3_title_camera_record *out)
{
    if (!data || !out || sizeof(float) != 4 || offset > size ||
        size - offset < VF3_TITLE_CAMERA_RECORD_SIZE)
        return false;

    const uint8_t *bytes = (const uint8_t *)data + offset;
    vf3_title_camera_record record;
    for (size_t axis = 0; axis < 3; ++axis) {
        record.eye[axis] = read_f32(bytes + axis * 4);
        record.target[axis] = read_f32(bytes + 12 + axis * 4);
        if (!isfinite(record.eye[axis]) || !isfinite(record.target[axis]))
            return false;
    }
    record.time = (uint16_t)((uint16_t)bytes[24] | ((uint16_t)bytes[25] << 8));
    record.mode = bytes[26];
    record.byte27 = bytes[27];
    *out = record;
    return true;
}

static float sample_axis(float start, float end, float start_tangent,
                         float end_tangent, float elapsed, float t)
{
    const float s = t - 1.0f;
    return start + (end - start) * (3.0f - 2.0f * t) * t * t +
           (end_tangent * t + start_tangent * s) * s * elapsed;
}

bool vf3_title_camera_sample(const void *data, size_t size, uint16_t time,
                             vf3_title_camera_record *out)
{
    const size_t stride = VF3_TITLE_CAMERA_RECORD_SIZE;
    vf3_title_camera_record previous, current, next, following;
    if (!out || size % stride != 0 || !vf3_title_camera_read(data, size, 0, &current) ||
        time < current.time)
        return false;

    size_t offset = 0;
    bool has_next = false;
    while ((has_next = vf3_title_camera_read(data, size, offset + stride, &next))) {
        if (next.time <= current.time)
            return false;
        if (time < next.time)
            break;
        previous = current;
        current = next;
        offset += stride;
    }
    if ((current.mode != 0 && current.mode != 2) || (!has_next && time != current.time))
        return false;
    if (current.mode == 0 || time == current.time) {
        current.time = time;
        *out = current;
        return true;
    }

    const float span = next.time - current.time;
    const float elapsed = time - current.time;
    const float t = elapsed / span;
    const bool start_tangent = offset != 0 && previous.mode != 0;
    const bool end_tangent = next.mode != 0;
    if (end_tangent && (!vf3_title_camera_read(data, size, offset + 2 * stride, &following) ||
                        following.time <= next.time))
        return false;

    const float begin_scale = 60.0f * span;
    const float end_scale = end_tangent ? 60.0f * (following.time - next.time) : 1.0f;
    for (size_t axis = 0; axis < 3; ++axis) {
        const float eye0 = current.eye[axis];
        const float target0 = current.target[axis];
        const float eye_start = start_tangent ? (next.eye[axis] - eye0) / begin_scale : 0.0f;
        const float eye_end = end_tangent ? (following.eye[axis] - next.eye[axis]) / end_scale : 0.0f;
        const float target_start = start_tangent ?
            (next.target[axis] - previous.target[axis]) / begin_scale : 0.0f;
        const float target_end = end_tangent ? (following.target[axis] - target0) / end_scale : 0.0f;
        current.eye[axis] = sample_axis(eye0, next.eye[axis], eye_start, eye_end, elapsed, t);
        current.target[axis] = sample_axis(target0, next.target[axis], target_start, target_end, elapsed, t);
    }
    current.time = time;
    *out = current;
    return true;
}

bool vf3_title_pair_read(const void *data, size_t size, size_t offset,
                         vf3_title_pair_record *out)
{
    if (!data || !out || offset > size || size - offset < VF3_TITLE_PAIR_RECORD_SIZE)
        return false;

    const uint8_t *bytes = (const uint8_t *)data + offset;
    if (bytes[0] == 0xff)
        return false;

    const vf3_title_pair_record record = {
        read_u32(bytes),
        {read_u32(bytes + 4), read_u32(bytes + 8)},
        {read_u32(bytes + 12), read_u32(bytes + 16)},
        read_u32(bytes + 20),
        read_u32(bytes + 24)
    };
    *out = record;
    return true;
}

static bool resolve_offset(uint32_t origin, size_t size, size_t stride,
                           uint32_t address, size_t *out)
{
    if (address < origin)
        return false;
    const uint32_t offset = address - origin;
    if (stride > size || offset > size - stride || offset % stride != 0)
        return false;
    *out = offset;
    return true;
}

bool vf3_title_data_pair_offsets(const vf3_title_data *data, size_t index,
                                vf3_title_pair_offsets *out)
{
    vf3_title_pair_record pair;
    vf3_title_pair_offsets offsets;
    if (!data || !out || index >= data->pair_count ||
        data->pair_count > SIZE_MAX / VF3_TITLE_PAIR_RECORD_SIZE ||
        !vf3_title_pair_read(data->pair_data, data->pair_count * VF3_TITLE_PAIR_RECORD_SIZE,
                             index * VF3_TITLE_PAIR_RECORD_SIZE, &pair) ||
        !resolve_offset(data->camera_origin, data->camera_size, VF3_TITLE_CAMERA_RECORD_SIZE,
                        pair.camera_records, &offsets.camera_offset))
        return false;

    for (size_t actor = 0; actor < 2; ++actor) {
        const uint32_t cursor = pair.actor_commands[actor];
        if (cursor > UINT32_MAX - 4u ||
            !resolve_offset(data->actor_origin, data->actor_size, VF3_TITLE_ACTOR_RECORD_SIZE,
                            cursor + 4u, &offsets.actor_offset[actor]))
            return false;
    }
    offsets.duration = (uint16_t)(pair.header >> 16);
    if (offsets.duration == 0)
        return false;
    *out = offsets;
    return true;
}

static size_t placement_span(const vf3_title_data *data, size_t index, unsigned actor,
                             size_t *start)
{
    const size_t stride = VF3_TITLE_PLACEMENT_RECORD_SIZE;
    vf3_title_pair_record pair;
    if (!data || !data->placement_data || actor >= 2 ||
        index >= data->pair_count || data->pair_count > SIZE_MAX / VF3_TITLE_PAIR_RECORD_SIZE ||
        data->actor_size > UINT32_MAX - data->actor_origin)
        return 0;
    const size_t pair_size = data->pair_count * VF3_TITLE_PAIR_RECORD_SIZE;
    const uint32_t origin = data->actor_origin + (uint32_t)data->actor_size;
    if (!vf3_title_pair_read(data->pair_data, pair_size, index * VF3_TITLE_PAIR_RECORD_SIZE, &pair) ||
        !resolve_offset(origin, data->placement_size, stride, pair.actor_aux[actor], start))
        return 0;

    size_t end = data->placement_size;
    if (actor == 0) {
        if (!resolve_offset(origin, data->placement_size, stride, pair.actor_aux[1], &end))
            return 0;
    } else if (index + 1 < data->pair_count) {
        if (!vf3_title_pair_read(data->pair_data, pair_size,
                                 (index + 1) * VF3_TITLE_PAIR_RECORD_SIZE, &pair) ||
            !resolve_offset(origin, data->placement_size, stride, pair.actor_aux[0], &end))
            return 0;
    }
    return end > *start ? (end - *start) / stride : 0;
}

size_t vf3_title_data_placement_count(const vf3_title_data *data, size_t index, unsigned actor)
{
    size_t start;
    return placement_span(data, index, actor, &start);
}

bool vf3_title_data_placement(const vf3_title_data *data, size_t index, unsigned actor,
                              unsigned row, vf3_title_placement *out)
{
    size_t offset;
    if (!out || sizeof(float) != 4 || row >= placement_span(data, index, actor, &offset))
        return false;

    const uint8_t *bytes = data->placement_data + offset + (size_t)row * VF3_TITLE_PLACEMENT_RECORD_SIZE;
    const vf3_title_placement record = {
        bytes[0], bytes[1], (uint16_t)(bytes[2] | (bytes[3] << 8)), read_u32(bytes + 4),
        {read_f32(bytes + 8), read_f32(bytes + 12), read_f32(bytes + 16)},
        read_u32(bytes + 20)
    };
    if (record.actor != actor || !isfinite(record.position[0]) ||
        !isfinite(record.position[1]) || !isfinite(record.position[2]))
        return false;
    *out = record;
    return true;
}

bool vf3_title_data_open(const void *data, size_t size, vf3_title_data *out)
{
    enum { HEADER_SIZE = 24 };
    const uint8_t *bytes = data;
    if (!bytes || !out || size < HEADER_SIZE || memcmp(bytes, "VF3TITLE", 8) != 0)
        return false;

    const uint32_t camera_origin = read_u32(bytes + 8);
    const uint32_t camera_count = read_u32(bytes + 12);
    const uint32_t actor_count = read_u32(bytes + 16);
    const uint32_t pair_count = read_u32(bytes + 20);
    size_t remaining = size - HEADER_SIZE;
    if (!camera_count || camera_count > remaining / VF3_TITLE_CAMERA_RECORD_SIZE)
        return false;
    const size_t camera_size = (size_t)camera_count * VF3_TITLE_CAMERA_RECORD_SIZE;
    remaining -= camera_size;
    if (!actor_count || actor_count > remaining / VF3_TITLE_ACTOR_RECORD_SIZE ||
        camera_size > UINT32_MAX - camera_origin)
        return false;
    const uint32_t actor_origin = camera_origin + (uint32_t)camera_size;
    const size_t actor_size = (size_t)actor_count * VF3_TITLE_ACTOR_RECORD_SIZE;
    remaining -= actor_size;
    if (!pair_count || pair_count > remaining / VF3_TITLE_PAIR_RECORD_SIZE ||
        actor_size > UINT32_MAX - actor_origin)
        return false;
    const size_t pair_size = (size_t)pair_count * VF3_TITLE_PAIR_RECORD_SIZE;
    const size_t placement_size = remaining - pair_size;
    if (placement_size % VF3_TITLE_PLACEMENT_RECORD_SIZE != 0)
        return false;

    const vf3_title_data view = {
        bytes + HEADER_SIZE,
        bytes + HEADER_SIZE + camera_size,
        bytes + HEADER_SIZE + camera_size + actor_size,
        camera_size, actor_size, pair_count, camera_origin, actor_origin,
        placement_size ? bytes + size - placement_size : NULL, placement_size
    };
    for (size_t index = 0; index < view.pair_count; ++index) {
        vf3_title_pair_offsets offsets;
        if (!vf3_title_data_pair_offsets(&view, index, &offsets))
            return false;
        if (placement_size) {
            for (unsigned actor = 0; actor < 2; ++actor) {
                const size_t count = vf3_title_data_placement_count(&view, index, actor);
                if (count == 0)
                    return false;
                for (unsigned row = 0; row < count; ++row) {
                    vf3_title_placement placement;
                    if (!vf3_title_data_placement(&view, index, actor, row, &placement))
                        return false;
                }
            }
        }
    }
    *out = view;
    return true;
}

bool vf3_title_data_camera_at(const vf3_title_data *data, size_t pair, uint16_t time,
                              vf3_title_camera_record *out)
{
    vf3_title_pair_offsets offsets;
    if (!vf3_title_data_pair_offsets(data, pair, &offsets) || time >= offsets.duration)
        return false;

    size_t end = data->camera_size;
    if (pair + 1 < data->pair_count) {
        vf3_title_pair_offsets next;
        if (!vf3_title_data_pair_offsets(data, pair + 1, &next))
            return false;
        end = next.camera_offset;
    }
    return end > offsets.camera_offset &&
           vf3_title_camera_sample(data->camera_data + offsets.camera_offset,
                                    end - offsets.camera_offset, time, out);
}

bool vf3_title_data_actor_at(const vf3_title_data *data, size_t pair, unsigned actor,
                             uint16_t time, vf3_title_actor_record *out, uint16_t *start_time)
{
    vf3_title_pair_offsets offsets;
    if (actor >= 2 || !out || !start_time || !vf3_title_data_pair_offsets(data, pair, &offsets) ||
        time >= offsets.duration)
        return false;

    size_t end = data->actor_size;
    if (actor == 0) {
        end = offsets.actor_offset[1];
    } else if (pair + 1 < data->pair_count) {
        vf3_title_pair_offsets next;
        if (!vf3_title_data_pair_offsets(data, pair + 1, &next))
            return false;
        end = next.actor_offset[0];
    }
    uint32_t remaining = time;
    for (size_t offset = offsets.actor_offset[actor]; offset < end; offset += VF3_TITLE_ACTOR_RECORD_SIZE) {
        vf3_title_actor_record record;
        if (!vf3_title_actor_read(data->actor_data, end, offset, &record))
            return false;
        const uint32_t delay = record.delay_word & 0xffffu;
        if (delay == 0 || delay > INT16_MAX)
            return false;
        if (remaining < delay) {
            *out = record;
            *start_time = (uint16_t)(time - remaining);
            return true;
        }
        remaining -= delay;
    }
    return false;
}
