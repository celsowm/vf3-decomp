/* Fighter-kind pose constants recovered from the retail data image.
 *
 * Kind records are 108-byte (0x6c) structures at guest address 0x0C10D3C4,
 * indexed by actor byte +0x61 (the "kind") with stride 108. Each record holds
 * 27 floats (108 bytes exactly, no padding).
 *
 * The field categorization below is an unverified interpretation; the three
 * exposed float3 vectors (POSE_VECTOR_FIRST/SECOND/AIM_B) map to record
 * indices 6-8, 9-11 and 15-17 per the orchestration's pointer offsets.
 * See docs/re/pose_record_fields.md for raw field offsets (no semantic
 * names assigned).
 *
 * The first native matchup uses fighter kinds 0 (Akira) and 7 (Jacky).
 */
#ifndef VF3_NATIVE_POSE_DATA_H
#define VF3_NATIVE_POSE_DATA_H

#include <stdint.h>
#include "matrix.h"
#include "mt.h"

#define VF3_NATIVE_POSE_KIND_WORDS 27u

/* The first native matchup uses fighter kinds 0 (Akira) and 7 (Jacky).
 * The returned words preserve the 0x6c-byte record's float layout. */
const float *vf3_native_pose_kind_words(uint8_t fighter_kind);
enum { VF3_NATIVE_TITLE_BONE_WORDS = 48 };
const float *vf3_native_title_bone_words(uint8_t kind);
const float *vf3_native_title_pose_kind_words(uint8_t kind);
const vf3_native_hand_geometry *vf3_native_title_hand_geometry(uint8_t kind);
void vf3_native_title_hands_init(uint8_t kind, vf3_native_hand_blend hands[2]);
void vf3_native_title_hands_step(uint8_t kind, vf3_native_hand_blend hands[2],
    MtHeadCursor *cursor, unsigned frame, bool hands_swapped);

/* Read one of the three float3 bases passed directly from the kind record to
 * the pose orchestration's aim-frame builders. Offsets are byte offsets in
 * the original 0x6c-byte record: 0x18, 0x24, and 0x3c. */
int vf3_native_pose_kind_vector(uint8_t fighter_kind,
                                uint32_t record_byte_offset,
                                float out[3]);

#endif
