#ifndef VF3_TITLE_RECORDS_H
#define VF3_TITLE_RECORDS_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define VF3_TITLE_ACTOR_RECORD_SIZE 12u
#define VF3_TITLE_CAMERA_RECORD_SIZE 28u
#define VF3_TITLE_PAIR_RECORD_SIZE 28u
#define VF3_TITLE_PLACEMENT_RECORD_SIZE 24u
#define VF3_TITLE_ASSET_NAME "TITLE_RECORDS.BIN"

typedef struct {
    uint32_t command;
    uint32_t delay_word;
    uint32_t operand;
} vf3_title_actor_record;

typedef struct {
    float eye[3];
    float target[3];
    uint16_t time;
    uint8_t mode;
    uint8_t byte27;
} vf3_title_camera_record;

typedef struct {
    uint32_t header;
    uint32_t actor_aux[2];
    uint32_t actor_commands[2];
    uint32_t camera_records;
    uint32_t scene_aux;
} vf3_title_pair_record;

typedef struct {
    uint8_t actor;
    uint8_t costume;
    uint16_t yaw;
    uint32_t delay_word;
    float position[3];
    uint32_t motion_request;
} vf3_title_placement;

typedef struct {
    const uint8_t *camera_data;
    const uint8_t *actor_data;
    const uint8_t *pair_data;
    size_t camera_size;
    size_t actor_size;
    size_t pair_count;
    uint32_t camera_origin;
    uint32_t actor_origin;
    const uint8_t *placement_data;
    size_t placement_size;
} vf3_title_data;

typedef struct {
    size_t actor_offset[2];
    size_t camera_offset;
    uint16_t duration;
} vf3_title_pair_offsets;

/* Borrow a locally recorded, per-tick world-position track for the preview.
 * Each pair starts at camera time 1 and has one XYZ sample per actor per tick. */
typedef struct {
    const uint8_t *data;
    size_t pair_count;
    const uint8_t *positions;
    const uint8_t *eye_turns;
    const uint8_t *yaw_turns;
    const uint8_t *poses;
    const uint8_t *pose_context;
    size_t pose_ticks;
    size_t yaw_ticks;
} vf3_title_travel;

enum { VF3_TITLE_POSE_CHANNELS = 63 };
typedef struct {
    float offsets[15];       /* Actor +0x208c through +0x20c4. */
    uint16_t corrections[3]; /* Actor +0x22e4, +0x22e8 and +0x22ea. */
    bool has_context;
    uint32_t support_flags;  /* Actor +0x48. */
    uint16_t basis_turns[2]; /* Actor +0x22bc and +0x22be. */
    uint32_t facing[2];      /* Heading and pitch after the facing update. */
} vf3_title_pose_adjustments;

typedef struct {
    uint32_t flags;
    uint16_t motion, frame;
    float channels[VF3_TITLE_POSE_CHANNELS];
    vf3_title_pose_adjustments aim;
    int16_t hand_turns[2][25];
} vf3_title_pose_sample;

bool vf3_title_travel_open(const void *data, size_t size, const vf3_title_data *title,
                           vf3_title_travel *out);
uint16_t vf3_title_travel_ticks(const vf3_title_travel *travel, size_t pair);
bool vf3_title_travel_position(const vf3_title_travel *travel, size_t pair,
                               uint16_t time, unsigned actor, float position[3]);
/* Report whether the actor submitted eyes and the raw Y and Z turns for each eye. */
bool vf3_title_travel_eye_turns(const vf3_title_travel *travel, size_t pair,
                               uint16_t time, unsigned actor, uint16_t turns[2][2],
                               bool *submitted);
bool vf3_title_travel_yaw(const vf3_title_travel *travel, size_t pair,
                          uint16_t time, unsigned actor, uint16_t *yaw);
bool vf3_title_travel_has_pair_poses(const vf3_title_travel *travel, size_t pair);
bool vf3_title_travel_pose(const vf3_title_travel *travel, size_t pair,
                           uint16_t time, unsigned actor, vf3_title_pose_sample *pose);

/* Read one little-endian record at the supplied byte offset. The caller
 * supplies the record span. The last possible complete record is accepted.
 * Failure leaves the output untouched. Command words and camera modes are
 * returned as stored, without assigning semantics to unknown values. */
bool vf3_title_actor_read(const void *data, size_t size, size_t offset,
                          vf3_title_actor_record *out);
bool vf3_title_camera_read(const void *data, size_t size, size_t offset,
                           vf3_title_camera_record *out);
/* Sample a bounded authored camera track at its local time. Interpolated
 * records keep the current row's mode and report the sampled time. */
bool vf3_title_camera_sample(const void *data, size_t size, uint16_t time,
                             vf3_title_camera_record *out);
/* A first byte of 0xff ends the descriptor list and returns false. The
 * six address words are returned as stored in the source image. */
bool vf3_title_pair_read(const void *data, size_t size, size_t offset,
                         vf3_title_pair_record *out);

/* Borrow the packed sections. Their original image addresses are only used
 * to resolve offsets into the supplied bytes. The packed sections remain
 * owned by the caller and must outlive the view. */
bool vf3_title_data_open(const void *data, size_t size, vf3_title_data *out);
bool vf3_title_data_pair_offsets(const vf3_title_data *data, size_t index,
                                vf3_title_pair_offsets *out);
size_t vf3_title_data_placement_count(const vf3_title_data *data, size_t pair, unsigned actor);
/* Read the placement as stored, before stage-height and axis conversion. */
bool vf3_title_data_placement(const vf3_title_data *data, size_t pair, unsigned actor,
                              unsigned row, vf3_title_placement *out);
/* Sample the pair's authored camera after its first key and before the
 * pair ends. The pre-roll and the idle fight have separate view state. */
bool vf3_title_data_camera_at(const vf3_title_data *data, size_t pair, uint16_t time,
                              vf3_title_camera_record *out);
/* Resolve the authored command row at a local pair time. The raw command
 * can be a wait or require additional actor-state dispatch. The returned
 * time is the start of the row within the pair. */
bool vf3_title_data_actor_at(const vf3_title_data *data, size_t pair, unsigned actor,
                             uint16_t time, vf3_title_actor_record *out, uint16_t *start_time);

#endif
