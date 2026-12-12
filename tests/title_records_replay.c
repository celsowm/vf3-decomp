#include "title_records.h"
#include "asset_pack.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static const uint16_t pair_durations[] = {880, 660, 710, 690, 720, 770};

static int read_at(FILE *image, long offset, void *bytes, size_t size)
{
    return fseek(image, offset, SEEK_SET) == 0 && fread(bytes, 1, size, image) == size;
}

static uint32_t float_bits(float value)
{
    uint32_t bits;
    memcpy(&bits, &value, sizeof bits);
    return bits;
}

static int check_actor(FILE *image)
{
    const uint32_t ids[] = {0x7d0u, 0x754u, 0x4ccu};
    const uint32_t delays[] = {1u, 1u, 40u};
    uint8_t bytes[sizeof ids / sizeof ids[0] * VF3_TITLE_ACTOR_RECORD_SIZE];
    vf3_title_actor_record command;

    if (!read_at(image, 0x1047dcL, bytes, sizeof bytes))
        return 0;
    for (size_t index = 0; index < sizeof ids / sizeof ids[0]; ++index) {
        if (!vf3_title_actor_read(bytes, sizeof bytes, index * VF3_TITLE_ACTOR_RECORD_SIZE, &command) ||
            command.command != ids[index] || command.delay_word != delays[index] || command.operand != 1u)
            return 0;
    }
    if (vf3_title_actor_read(bytes, sizeof bytes, SIZE_MAX, &command) || command.command != ids[2] ||
        vf3_title_actor_read(bytes, sizeof bytes, sizeof bytes - VF3_TITLE_ACTOR_RECORD_SIZE + 1, &command))
        return 0;

    return read_at(image, 0x104704L, bytes, VF3_TITLE_ACTOR_RECORD_SIZE) &&
           vf3_title_actor_read(bytes, VF3_TITLE_ACTOR_RECORD_SIZE, 0, &command) &&
           command.command == 0x02000027u && command.delay_word == 3u && command.operand == 1u;
}

static int check_camera(FILE *image)
{
    /* Captured live position words at TA 177 and 178. */
    const uint32_t eye[2][3] = {{0xc1b978d5u, 0x41875810u, 0xc235a3d7u},
                                {0x3f4353f8u, 0x413a4dd3u, 0xc0e2147bu}};
    const uint16_t times[] = {1u, 30u};
    uint8_t bytes[1 + 2 * VF3_TITLE_CAMERA_RECORD_SIZE];
    vf3_title_camera_record camera;

    if (!read_at(image, 0x103ac8L, bytes + 1, sizeof bytes - 1))
        return 0;
    for (size_t index = 0; index < 2; ++index) {
        if (!vf3_title_camera_read(bytes, sizeof bytes, 1 + index * VF3_TITLE_CAMERA_RECORD_SIZE, &camera) ||
            camera.time != times[index] || camera.mode != 0u || camera.byte27 != 0u)
            return 0;
        for (size_t axis = 0; axis < 3; ++axis) {
            if (float_bits(camera.eye[axis]) != eye[index][axis])
                return 0;
        }
    }
    if (vf3_title_camera_read(bytes, sizeof bytes - 1, 1 + VF3_TITLE_CAMERA_RECORD_SIZE, &camera) ||
        camera.time != times[1] || vf3_title_camera_read(NULL, sizeof bytes, 0, &camera))
        return 0;

    return read_at(image, 0x103df4L, bytes, VF3_TITLE_CAMERA_RECORD_SIZE) &&
           vf3_title_camera_read(bytes, VF3_TITLE_CAMERA_RECORD_SIZE, 0, &camera) &&
           camera.time == 390u && camera.mode == 2u && camera.byte27 == 0u &&
           camera.target[0] == 2.792f && camera.target[1] == 9.755f && camera.target[2] == 3.682f;
}

static int check_pairs(FILE *image)
{
    const uint32_t addresses[][3] = {
        {0x0c1146e8u, 0x0c1147c0u, 0x0c113ac8u}, {0x0c1148b0u, 0x0c1149d0u, 0x0c113d30u},
        {0x0c114a90u, 0x0c114b38u, 0x0c113ed4u}, {0x0c114c34u, 0x0c114d30u, 0x0c1140e8u},
        {0x0c114e44u, 0x0c114f1cu, 0x0c114254u}, {0x0c114fe8u, 0x0c1150ccu, 0x0c114468u}
    };
    const size_t count = sizeof addresses / sizeof addresses[0];
    uint8_t list[(sizeof addresses / sizeof addresses[0] + 1) * VF3_TITLE_PAIR_RECORD_SIZE];
    vf3_title_pair_record pair;

    if (!read_at(image, 0x105b7cL, list, sizeof list))
        return 0;
    for (size_t index = 0; index < count; ++index) {
        if (!vf3_title_pair_read(list, sizeof list, index * VF3_TITLE_PAIR_RECORD_SIZE, &pair) ||
            pair.actor_commands[0] != addresses[index][0] ||
            pair.actor_commands[1] != addresses[index][1] || pair.camera_records != addresses[index][2])
            return 0;
    }

    return !vf3_title_pair_read(list, sizeof list, count * VF3_TITLE_PAIR_RECORD_SIZE, &pair) &&
           pair.camera_records == addresses[count - 1][2];
}

static int check_camera_samples(const vf3_title_data *title)
{
    const uint16_t times[] = {433, 166, 120, 76, 291};
    const float captured[][6] = {
        {-0.779485524f, 11.5061255f, 3.13878655f, 2.85658121f, 9.89296818f, 3.70108056f},
        {1.37405324f, 9.9620266f, 1.12413716f, -1.66415954f, 9.99743176f, 3.39575243f},
        {0.64890492f, 9.64183807f, 0.270614594f, -0.334591448f, 10.046196f, 3.85784292f},
        {1.99214625f, 9.76900005f, -2.66581345f, 4.91505957f, 9.01500034f, -2.63948703f},
        {1.96414375f, 10.4234581f, 6.33599615f, 2.87880468f, 10.4460154f, 6.14393282f}
    };
    float largest = 0.0f;
    for (size_t index = 0; index < sizeof times / sizeof times[0]; ++index) {
        vf3_title_camera_record camera;
        if (!vf3_title_data_camera_at(title, index + 1, times[index], &camera) ||
            camera.mode != 2 || camera.time != times[index])
            return 0;
        for (size_t axis = 0; axis < 3; ++axis) {
            largest = fmaxf(largest, fabsf(camera.eye[axis] - captured[index][axis]));
            largest = fmaxf(largest, fabsf(camera.target[axis] - captured[index][axis + 3]));
        }
    }
    printf("vf3titledata: five interpolated cameras, largest coordinate error %.9g\n", (double)largest);
    return largest <= 0.000003f;
}

static int check_camera_timeline(const vf3_title_data *title)
{
    const uint16_t first_keys[] = {1, 15, 0, 1, 10, 14};
    vf3_title_camera_record camera;
    for (size_t pair = 0; pair < sizeof pair_durations / sizeof pair_durations[0]; ++pair) {
        if ((first_keys[pair] && vf3_title_data_camera_at(title, pair, first_keys[pair] - 1, &camera)) ||
            vf3_title_data_camera_at(title, pair, pair_durations[pair], &camera))
            return 0;
        for (uint16_t time = first_keys[pair]; time < pair_durations[pair]; ++time) {
            if (!vf3_title_data_camera_at(title, pair, time, &camera) || camera.time != time) {
                fprintf(stderr, "vf3titledata: pair %zu has no camera at field %u\n", pair, time);
                return 0;
            }
        }
    }
    puts("vf3titledata: all six camera tracks cover the fields after their first key");
    return 1;
}

static int check_actor_timeline(const vf3_title_data *title)
{
    const uint16_t cue_times[] = {93, 94, 95, 98, 101, 116, 136, 202};
    const uint32_t cues[] = {0x7d0, 0x754, 0x4cc, 0x02000027, 0x840, 0x503, 0x0c00000d, 0x09000094};
    vf3_title_actor_record record;
    uint16_t start;

    for (size_t index = 0; index < sizeof cues / sizeof cues[0]; ++index) {
        if (!vf3_title_data_actor_at(title, 0, index < 3 ? 1 : 0, cue_times[index], &record, &start) ||
            start != cue_times[index] || record.command != cues[index]) {
            fprintf(stderr, "vf3titledata: actor cue mismatch at field %u\n", cue_times[index]);
            return 0;
        }
    }
    for (size_t pair = 0; pair < sizeof pair_durations / sizeof pair_durations[0]; ++pair) {
        for (unsigned actor = 0; actor < 2; ++actor) {
            for (uint16_t time = 0; time < pair_durations[pair]; ++time) {
                if (!vf3_title_data_actor_at(title, pair, actor, time, &record, &start) ||
                    start > time || (uint32_t)(time - start) >= (record.delay_word & 0xffffu)) {
                    fprintf(stderr, "vf3titledata: pair %zu actor %u has no cue at field %u\n", pair, actor, time);
                    return 0;
                }
            }
            if (vf3_title_data_actor_at(title, pair, actor, pair_durations[pair], &record, &start))
                return 0;
        }
    }
    puts("vf3titledata: actor cues cover all six pair durations");
    return 1;
}

static unsigned word(const uint8_t *bytes)
{
    return (unsigned)bytes[0] | ((unsigned)bytes[1] << 8) |
           ((unsigned)bytes[2] << 16) | ((unsigned)bytes[3] << 24);
}

static int check_placements(const vf3_title_data *title, const uint8_t *expected, size_t size)
{
    const unsigned counts[][2] = {{3, 3}, {3, 3}, {3, 3}, {3, 3}, {3, 4}, {3, 4}};
    const unsigned costumes[][2] = {{0, 20}, {4, 15}, {11, 16}, {1, 21}, {12, 19}, {10, 18}};
    if (title->placement_size != size || memcmp(title->placement_data, expected, size) != 0)
        return 0;

    size_t offset = 0;
    for (size_t pair = 0; pair < title->pair_count; ++pair) {
        for (unsigned actor = 0; actor < 2; ++actor) {
            const unsigned count = counts[pair][actor];
            vf3_title_placement placement;
            if (vf3_title_data_placement_count(title, pair, actor) != count ||
                vf3_title_data_placement(title, pair, actor, count, &placement))
                return 0;
            for (unsigned row = 0; row < count; ++row) {
                const uint8_t *bytes = expected + offset;
                if (!vf3_title_data_placement(title, pair, actor, row, &placement) ||
                    placement.actor != actor || placement.costume != bytes[1] ||
                    (row == 0 && placement.costume != costumes[pair][actor]) ||
                    placement.yaw != (word(bytes) >> 16) ||
                    placement.delay_word != word(bytes + 4) ||
                    float_bits(placement.position[0]) != word(bytes + 8) ||
                    float_bits(placement.position[1]) != word(bytes + 12) ||
                    float_bits(placement.position[2]) != word(bytes + 16) ||
                    placement.motion_request != word(bytes + 20))
                    return 0;
                offset += VF3_TITLE_PLACEMENT_RECORD_SIZE;
            }
        }
    }
    return offset == size;
}

static int check_travel(const vf3_title_data *title)
{
    enum { PAIRS = sizeof pair_durations / sizeof pair_durations[0], HEADER = 12 + PAIRS * 4 };
    size_t ticks = 0;
    for (size_t pair = 0; pair < PAIRS; ++pair)
        ticks += pair_durations[pair] + 1u;
    const size_t size = HEADER + ticks * 24;
    const size_t size_with_eyes = size + ticks * 20;
    const unsigned yaw_ticks = pair_durations[0] + 1u;
    const size_t size_with_yaw = size_with_eyes + 4 + yaw_ticks * 4;
    const size_t pose_actor_size = 8 + (63 + 15) * 4 + (3 + 2 * 25) * 2;
    const size_t size_with_poses = size_with_yaw + yaw_ticks * 2 * pose_actor_size;
    const unsigned two_pair_ticks = yaw_ticks + pair_durations[1] + 1u;
    const size_t size_v5 = size_with_eyes + 8 + two_pair_ticks * (4 + 2 * pose_actor_size);
    const size_t size_v6 = size_v5 + two_pair_ticks * 32;
    uint8_t *bytes = calloc(size_v6, 1);
    if (!bytes)
        return 0;

    memcpy(bytes, "VF3TRVL1", 8);
    bytes[8] = PAIRS;
    for (size_t pair = 0; pair < PAIRS; ++pair) {
        const unsigned count = pair_durations[pair] + 1u;
        bytes[12 + pair * 4] = (uint8_t)count;
        bytes[13 + pair * 4] = (uint8_t)(count >> 8);
    }
    /* Pair two's first step, actor one's Z = 1.0. */
    const size_t sample = HEADER + (pair_durations[0] + 1u) * 24 + 20;
    bytes[sample + 2] = 0x80;
    bytes[sample + 3] = 0x3f;
    vf3_title_travel travel;
    float position[3];
    uint16_t turns[2][2];
    uint16_t yaw;
    bool submitted;
    const int ok = vf3_title_travel_open(bytes, size, title, &travel) &&
        vf3_title_travel_ticks(&travel, 0) == pair_durations[0] + 1u &&
        vf3_title_travel_position(&travel, 0, pair_durations[0] + 1u, 1, position) &&
        position[2] == 0.0f &&
        vf3_title_travel_position(&travel, 1, 1, 1, position) &&
        position[0] == 0.0f && position[1] == 0.0f && position[2] == 1.0f &&
        !vf3_title_travel_position(&travel, 1, 0, 1, position) &&
        !vf3_title_travel_position(&travel, 1, 1, 2, position) &&
        !vf3_title_travel_eye_turns(&travel, 1, 1, 1, turns, &submitted) &&
        !vf3_title_travel_yaw(&travel, 0, 1, 1, &yaw) &&
        !vf3_title_travel_open(bytes, size - 1, title, &travel);
    bytes[sample + 3] = 0x7f;
    const int rejects_invalid = !vf3_title_travel_open(bytes, size, title, &travel);
    bytes[sample + 3] = 0x3f;
    bytes[7] = '2';
    uint8_t *eye = bytes + size + (pair_durations[0] + 1u) * 20 + 10;
    const uint8_t eye_turns[10] = {0x23, 0xf1, 0xb1, 0x03, 0xcd, 0xe9, 0x98, 0xff, 1, 0};
    memcpy(eye, eye_turns, sizeof eye_turns);
    const int reads_eyes = vf3_title_travel_open(bytes, size_with_eyes, title, &travel) &&
        vf3_title_travel_position(&travel, 1, 1, 1, position) && position[2] == 1.0f &&
        vf3_title_travel_eye_turns(&travel, 1, 1, 0, turns, &submitted) && !submitted &&
        vf3_title_travel_eye_turns(&travel, 1, 1, 1, turns, &submitted) && submitted &&
        turns[0][0] == 0xf123 && turns[0][1] == 0x03b1 &&
        turns[1][0] == 0xe9cd && turns[1][1] == 0xff98 &&
        !vf3_title_travel_eye_turns(&travel, 1, 0, 1, turns, &submitted) &&
        !vf3_title_travel_open(bytes, size_with_eyes - 1, title, &travel);
    bytes[7] = '3';
    memmove(bytes + HEADER + 4, bytes + HEADER, size_with_eyes - HEADER);
    bytes[HEADER] = (uint8_t)yaw_ticks;
    bytes[HEADER + 1] = (uint8_t)(yaw_ticks >> 8);
    bytes[HEADER + 3] = 0x80;
    bytes[size_with_yaw - 2] = 0x38;
    bytes[size_with_yaw - 1] = 0xf7;
    const int reads_yaw = vf3_title_travel_open(bytes, size_with_yaw, title, &travel) &&
        vf3_title_travel_position(&travel, 1, 1, 1, position) && position[2] == 1.0f &&
        vf3_title_travel_eye_turns(&travel, 1, 1, 1, turns, &submitted) && submitted &&
        vf3_title_travel_yaw(&travel, 0, yaw_ticks, 1, &yaw) && yaw == 0xf738 &&
        vf3_title_travel_yaw(&travel, 0, yaw_ticks, 0, &yaw) && yaw == 0 &&
        !vf3_title_travel_yaw(&travel, 1, 1, 0, &yaw) &&
        !vf3_title_travel_open(bytes, size_with_yaw - 1, title, &travel);

    bytes[7] = '4';
    uint8_t *pose = bytes + size_with_poses - pose_actor_size;
    const uint8_t pose_header[12] = {0, 0, 0, 0x20, 0x1c, 0x0b, 9, 0, 0, 0, 0x80, 0x3f};
    memcpy(pose, pose_header, sizeof pose_header);
    const size_t corrections = 8 + (63 + 15) * 4;
    pose[corrections] = 0x34;
    pose[corrections + 1] = 0x12;
    pose[pose_actor_size - 2] = 0xfe;
    pose[pose_actor_size - 1] = 0xff;
    vf3_title_pose_sample recorded;
    const int reads_pose = vf3_title_travel_open(bytes, size_with_poses, title, &travel) &&
        vf3_title_travel_pose(&travel, 0, yaw_ticks, 1, &recorded) &&
        recorded.flags == 0x20000000u && recorded.motion == 0xb1c && recorded.frame == 9 &&
        recorded.channels[0] == 1.0f && recorded.aim.corrections[0] == 0x1234 &&
        recorded.hand_turns[1][24] == -2 &&
        !vf3_title_travel_pose(&travel, 1, 1, 0, &recorded) &&
        !vf3_title_travel_pose(&travel, 0, yaw_ticks + 1, 1, &recorded) &&
        !vf3_title_travel_open(bytes, size_with_poses - 1, title, &travel);
    pose[11] = 0x7f;
    const int rejects_bad_pose = !vf3_title_travel_open(bytes, size_with_poses, title, &travel);
    memset(bytes + size_with_yaw, 0, size_v5 - size_with_yaw);
    memset(bytes + size_with_yaw - 2, 0, 2);
    memmove(bytes + HEADER + 8, bytes + HEADER + 4, size_with_eyes - HEADER);
    bytes[7] = '5';
    bytes[HEADER] = bytes[HEADER + 4] = (uint8_t)two_pair_ticks;
    bytes[HEADER + 1] = bytes[HEADER + 5] = (uint8_t)(two_pair_ticks >> 8);
    memcpy(bytes + size_v5 - pose_actor_size, pose_header, sizeof pose_header);
    const int reads_second_pose = vf3_title_travel_open(bytes, size_v5, title, &travel) &&
        vf3_title_travel_has_pair_poses(&travel, 1) &&
        !vf3_title_travel_has_pair_poses(&travel, 2) &&
        vf3_title_travel_pose(&travel, 1, pair_durations[1] + 1u, 1, &recorded) &&
        recorded.motion == 0xb1c && recorded.frame == 9 &&
        !vf3_title_travel_pose(&travel, 2, 1, 0, &recorded);
    --bytes[HEADER + 4];
    const int rejects_partial_pair = !vf3_title_travel_open(bytes, size_v5 - 2 * pose_actor_size, title, &travel);
    ++bytes[HEADER + 4];
    bytes[7] = '6';
    uint8_t *context = bytes + size_v6 - 16;
    context[2] = 2;
    context[4] = 3;
    context[8] = 7;
    const int reads_context = vf3_title_travel_open(bytes, size_v6, title, &travel) &&
        vf3_title_travel_pose(&travel, 1, pair_durations[1] + 1u, 1, &recorded) &&
        recorded.motion == 0xb1c && recorded.aim.has_context &&
        recorded.aim.support_flags == 0x20000u && recorded.aim.basis_turns[0] == 3 &&
        recorded.aim.facing[0] == 7 && !vf3_title_travel_open(bytes, size_v6 - 1, title, &travel);
    free(bytes);
    return ok && rejects_invalid && reads_eyes && reads_yaw && reads_pose && rejects_bad_pose &&
           reads_second_pose && rejects_partial_pair && reads_context;
}

static int check_archive(const char *path, const uint8_t *placements, size_t placement_size)
{
    vf3_asset_pack pack;
    if (vf3_asset_pack_open(&pack, path) != 0)
        return 0;
    size_t size;
    if (vf3_asset_pack_read(&pack, VF3_TITLE_ASSET_NAME, NULL, 0, &size) != -2) {
        vf3_asset_pack_close(&pack);
        return 0;
    }
    uint8_t *bytes = malloc(size);
    const int loaded = bytes && vf3_asset_pack_read(&pack, VF3_TITLE_ASSET_NAME, bytes, size, &size) == 0;
    vf3_asset_pack_close(&pack);

    vf3_title_data title;
    vf3_title_pair_offsets pair;
    vf3_title_camera_record camera;
    vf3_title_actor_record actor;
    int ok = loaded && vf3_title_data_open(bytes, size, &title) && title.pair_count == 6 &&
             title.camera_size == 111 * VF3_TITLE_CAMERA_RECORD_SIZE &&
             title.actor_size == 257 * VF3_TITLE_ACTOR_RECORD_SIZE &&
             vf3_title_data_pair_offsets(&title, 0, &pair) && pair.camera_offset == 0 &&
             pair.actor_offset[0] == 0 && pair.actor_offset[1] == 216 &&
             vf3_title_camera_read(title.camera_data, title.camera_size, pair.camera_offset, &camera) &&
             camera.time == 1 && float_bits(camera.eye[0]) == 0xc1b978d5u &&
             vf3_title_camera_sample(title.camera_data, 2 * VF3_TITLE_CAMERA_RECORD_SIZE, 29, &camera) &&
             camera.time == 29 && float_bits(camera.eye[0]) == 0xc1b978d5u &&
             vf3_title_camera_sample(title.camera_data, 2 * VF3_TITLE_CAMERA_RECORD_SIZE, 30, &camera) &&
             camera.time == 30 && float_bits(camera.eye[0]) == 0x3f4353f8u &&
             check_camera_samples(&title) && check_camera_timeline(&title) && check_actor_timeline(&title) &&
             check_placements(&title, placements, placement_size) && check_travel(&title) &&
             vf3_title_actor_read(title.actor_data, title.actor_size, pair.actor_offset[1] + 24, &actor) &&
             actor.command == 0x7d0u && !vf3_title_data_open(bytes, size - 1, &title);
    if (ok) {
        vf3_title_data legacy;
        const size_t first_pair = (size_t)(title.pair_data - bytes);
        ok = vf3_title_data_open(bytes, size - placement_size, &legacy) &&
             vf3_title_data_placement_count(&legacy, 0, 0) == 0;
        uint8_t camera_pointer[4];
        memcpy(camera_pointer, bytes + first_pair + 20, sizeof camera_pointer);
        memset(bytes + first_pair + 20, 0, sizeof camera_pointer);
        ok = ok && !vf3_title_data_open(bytes, size, &title);
        memcpy(bytes + first_pair + 20, camera_pointer, sizeof camera_pointer);
        memset(bytes + first_pair + 4, 0, 4);
        ok = ok && !vf3_title_data_open(bytes, size, &title);
    }
    free(bytes);
    return ok;
}

int main(int argc, char **argv)
{
    FILE *image = fopen(argc > 1 ? argv[1] : "extract/exe/1ST_READ.unsc.bin", "rb");
    if (!image) {
        fputs("vf3titledata: could not open local executable image\n", stderr);
        return 1;
    }
    const int actor_ok = check_actor(image);
    const int camera_ok = check_camera(image);
    const int pair_ok = check_pairs(image);
    uint8_t placements[38 * VF3_TITLE_PLACEMENT_RECORD_SIZE];
    const int placements_ok = argc <= 2 || read_at(image, 0x1052f8L, placements, sizeof placements);
    fclose(image);
    if (!actor_ok || !camera_ok || !pair_ok) {
        fprintf(stderr, "vf3titledata: actor records %s, camera records %s, pair records %s\n",
                actor_ok ? "pass" : "fail", camera_ok ? "pass" : "fail", pair_ok ? "pass" : "fail");
        return 1;
    }
    puts("vf3titledata: six pair records and captured actor and camera values verified");
    if (argc > 2) {
        if (!placements_ok || !check_archive(argv[2], placements, sizeof placements)) {
            fputs("vf3titledata: packed title data verification failed\n", stderr);
            return 1;
        }
        puts("vf3titledata: packed sections, 38 placements and travel-track bounds verified");
    }
    return 0;
}
