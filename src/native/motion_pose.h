#ifndef VF3_NATIVE_MOTION_POSE_H
#define VF3_NATIVE_MOTION_POSE_H

#include <stdint.h>

#include "motion.h"
#include "fighter_view.h"
#include "collision.h"
#include "matrix.h"
#include "title_records.h"

/* Which bind skeleton to pose.  The two characters' POL meshes have different
 * proportions, so their joint heights differ; the attachment selector rows
 * (and therefore the matrix indices) are the same for both. */
typedef enum {
    VF3_NATIVE_MOTION_RIG_AKIRA = 0,
    VF3_NATIVE_MOTION_RIG_JACKY = 1,
} vf3_native_motion_rig;

/* Fold one evaluated MT motion at a Q8 phase into the 18 native attachment
 * matrices that vf3_native_akira_draw() / vf3_native_wolf_draw() consume.
 * Row 0 stays the actor origin (the pelvis centre).  The field->row mapping
 * and the bind mannequins are a documented, tunable inference (see
 * motion_pose.c): the 42 pose fields group as 14 (z,y,x) turn triples that
 * drive the live attachment rows in selector order, composed through the
 * character's authored bind skeleton so the parts stay connected.
 *
 * Returns 0 on success, -1 for bad args, -2 if the motion cannot be
 * evaluated at this phase, and -3 if a matrix build fails.  On error the
 * matrices array is left in an indeterminate but non-dereferenced state. */
int vf3_native_motion_pose(
    const vf3_native_motion_stream *stream,
    int32_t phase,
    vf3_native_motion_rig rig,
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                  [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS]);

/* Same fold from an already-evaluated pose-field block (the 42 halfwords the
 * guest keeps at actor+0x1F50).  All-zero fields give the bind pose; this is
 * the entry point the preview's --zero-fields check uses and the shape a
 * future pose blend feeds. */
int vf3_native_motion_pose_fields(
    const int16_t fields[VF3_NATIVE_POSE_FIELDS],
    vf3_native_motion_rig rig,
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                  [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS]);

/* Authored stance and action poses for the standalone preview. */
int vf3_native_preview_pose(const vf3_native_fighter *fighter,
    float clock, float *height, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16]);

/* Scratch memory for the recovered pose builder. A pair of fighters can
 * share it when their poses are evaluated sequentially. */
typedef struct vf3_native_pose_workspace vf3_native_pose_workspace;
vf3_native_pose_workspace *vf3_native_pose_workspace_create(void);
void vf3_native_pose_workspace_destroy(vf3_native_pose_workspace *workspace);

typedef struct {
    uint32_t stage_flags;
    uint16_t frame, cycle, band_high, band_middle;
    uint8_t fighter_kind;
    uint16_t quantized[6];
} vf3_native_motion_post_state;

/* Apply the first pose postprocessor to an evaluated frame. The actor's two
 * cached turn triples are updated only on the frame boundaries that write them. */
int vf3_native_motion_postprocess(vf3_native_pose_workspace *workspace,
    vf3_native_motion_post_state *state, float channels[VF3_NATIVE_MOTION_CHANNELS]);

/* Reflect the evaluated pose's left and right channels in place. */
int vf3_native_motion_reflect(float channels[VF3_NATIVE_MOTION_CHANNELS]);

/* The transition uses the actor's whole and fractional frame words.
 * The loop blend takes the clamped Q8 phase and a prepared end pose.
 * Both return 1 for a blend, 0 outside its frame range, or a negative error. */
int vf3_native_motion_blend_transition(vf3_native_pose_workspace *workspace,
    uint16_t frame, uint16_t fraction, uint16_t start_frame, int16_t end_frame,
    const float previous[VF3_NATIVE_MOTION_CHANNELS], float channels[VF3_NATIVE_MOTION_CHANNELS]);
int vf3_native_motion_blend_loop(vf3_native_pose_workspace *workspace,
    uint32_t phase_q8, uint16_t start_frame, uint16_t cycle,
    const float end_pose[VF3_NATIVE_MOTION_CHANNELS], float channels[VF3_NATIVE_MOTION_CHANNELS]);

/* Sample the terminal MT frame and prepare the loop blend's base pose.
 * The cached pose has already been reflected and rotated into actor space
 * when the motion flags require those adjustments. */
int vf3_native_motion_prepare_loop(const vf3_native_motion_stream *stream, bool reflect_terminal,
    const float current[VF3_NATIVE_MOTION_CHANNELS], const float cached[VF3_NATIVE_MOTION_CHANNELS],
    float end_pose[VF3_NATIVE_MOTION_CHANNELS]);
int vf3_native_motion_align_reference(const float anchor[VF3_NATIVE_MOTION_CHANNELS],
    const float current[VF3_NATIVE_MOTION_CHANNELS], float reference[VF3_NATIVE_MOTION_CHANNELS]);

enum { VF3_NATIVE_MOTION_SEED_COUNT = 5, VF3_NATIVE_MOTION_SEED_DESCRIPTOR_SIZE = 84 };

typedef struct {
    float channels[VF3_NATIVE_MOTION_SEED_COUNT][VF3_NATIVE_MOTION_CHANNELS];
} vf3_native_motion_seed_cache;

/* Initialize the five cached frame-one poses from the actor motion descriptor
 * and the local MT and MOTHEAD assets. */
int vf3_native_motion_seed_cache_init(const MtFile *file, const void *mothead, size_t mothead_size,
    const void *descriptor, size_t descriptor_size, uint16_t cycle, vf3_native_motion_seed_cache *out);
const float *vf3_native_motion_seed_for_kind(const vf3_native_motion_seed_cache *cache, uint16_t kind);

typedef struct {
    uint32_t phase_q8;
    uint8_t flags;
    uint16_t frame, fraction, transition_start, loop_start, cycle;
    int16_t transition_end;
    const float *previous;
    const float *prepared_end;
    const vf3_native_motion_stream *loop_stream;
    const float *loop_seed;
} vf3_native_motion_blend_state;

/* Finish an already postprocessed frame. If the loop blend is active, use
 * prepared_end when supplied. Otherwise, sample loop_stream and align the
 * actor's loop_seed with that sample and the current frame. */
int vf3_native_motion_finish_frame(vf3_native_pose_workspace *workspace,
    const vf3_native_motion_blend_state *state, float channels[VF3_NATIVE_MOTION_CHANNELS],
    uint16_t fields[VF3_NATIVE_POSE_FIELDS]);

/* Clip streams borrow bytes from the MT file and their own views. Keep both
 * in place until the player and renderer finish using them. */
typedef struct {
    MtMotionView views[VF3_NATIVE_POSE_COUNT];
    vf3_native_motion_stream streams[VF3_NATIVE_POSE_COUNT];
    uint8_t strike_keys[VF3_NATIVE_POSE_COUNT];
    vf3_native_strike strikes[VF3_NATIVE_BASIC_STRIKES];
    const void *mothead;
    size_t mothead_size;
} vf3_native_motion_bank;

/* Keep the bound view, stream and MT bytes in place through playback. */
typedef struct vf3_native_move_motion {
    MtMotionView view;
    vf3_native_motion_stream stream;
    uint16_t impact_frame; /* Zero for playback at one frame per simulation tick. */
} vf3_native_move_motion;

/* Bind an individual move clip and its one-based impact frame. Use the MT
 * file paired with the motion bank so clip IDs resolve the same events. */
int vf3_native_move_motion_load(vf3_native_move_motion *motion, const MtFile *file,
                                uint16_t id, uint16_t impact_frame);

/* Bind the clip and timing from its companion motion event record. */
int vf3_native_move_motion_load_authored(vf3_native_move_motion *motion, vf3_native_strike *strike,
    const MtFile *file, uint16_t id, const void *events, size_t events_size);

typedef struct {
    float previous[VF3_NATIVE_MOTION_CHANNELS];
    float current[VF3_NATIVE_MOTION_CHANNELS];
    float transition_from[VF3_NATIVE_MOTION_CHANNELS];
    vf3_native_pose_state pose;
    uint32_t pose_frame;
    uint16_t motion_id;
    MtHeadCursor face_events;
    MtHeadCursor hand_events;
    vf3_native_hand_blend hands[2];
    uint16_t face_frame;
    uint8_t face_slot;
    unsigned blend_tick;
    int initialized;
} vf3_native_motion_player;

/* Select the authored face; the retail opening's scripted blinks are not a
 * periodic fight timer. The clock arguments remain part of the caller API. */
uint8_t vf3_native_fight_face_slot(const vf3_native_motion_player *player,
                                   unsigned round_tick, unsigned actor, bool active);
/* Only the MOTHEAD face and hand events of one motion frame, for a caller
 * whose poses come from elsewhere (the original engine). */
void vf3_native_motion_player_events(vf3_native_motion_player *player,
    const vf3_native_motion_bank *bank, uint8_t kind, uint16_t motion, uint16_t frame);

typedef struct {
    uint16_t id;
    uint8_t cycle;
    uint8_t strike_key;
} vf3_native_fight_clip;

/* Bind clips supplied by the caller. Zero IDs leave optional poses empty.
 * A zero cycle uses the timing stored in the motion record. */
int vf3_native_motion_bank_load_clips(vf3_native_motion_bank *bank, const MtFile *file,
    const vf3_native_fight_clip clips[VF3_NATIVE_POSE_COUNT]);
int vf3_native_motion_bank_load(vf3_native_motion_bank *bank, const MtFile *file,
                                uint8_t kind);
int vf3_native_motion_bank_load_events(vf3_native_motion_bank *bank, const void *data, size_t size);
int vf3_native_motion_bank_load_punch_events(vf3_native_motion_bank *bank, const void *data, size_t size);
float vf3_native_motion_step_distance(const vf3_native_motion_bank *bank,
    vf3_native_pose_state pose, uint32_t frame, unsigned *period);
/* Forward root travel of the running punch or kick between the previous and
 * the current action frame, in world units. */
float vf3_native_motion_attack_travel(const vf3_native_motion_bank *bank,
    const vf3_native_fighter *fighter);
int vf3_native_motion_player_step(vf3_native_motion_player *player,
    const vf3_native_motion_bank *bank, const vf3_native_fighter *fighter);

/* Solve the transforms and optionally return the camera references. */
/* The 28 body points the pose routine leaves for the body push-apart, and the
 * hips, around a fighter standing at origin. */
int vf3_native_fight_motion_body(vf3_native_pose_workspace *workspace,
    const vf3_native_fighter *fighter, const vf3_native_motion_player *player,
    const float origin[3], float points[28][3], float center[3]);

int vf3_native_fight_motion_pose(vf3_native_pose_workspace *workspace,
    const vf3_native_fighter *fighter, const vf3_native_motion_player *player, float fraction,
    float *height, float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16], vf3_camera_actor *camera_actor);

/* Sample the next complete tick without advancing the render player's blend.
 * When supplied, attachment_10 receives the same pose in stage coordinates. */
int vf3_native_fight_motion_capsules(vf3_native_pose_workspace *workspace,
    const vf3_native_fighter *fighter, const vf3_native_motion_bank *bank,
    const vf3_native_motion_player *player, const float origin[3], vf3_native_action strike,
    vf3_native_capsule capsules[VF3_NATIVE_CAPSULE_LIMIT], float attachment_10[3]);

/* Build the matrices from the opening actor's evaluated channels. */
void vf3_native_motion_blend_channels(const float from[VF3_NATIVE_MOTION_CHANNELS],
    const float to[VF3_NATIVE_MOTION_CHANNELS], float fraction,
    float out[VF3_NATIVE_MOTION_CHANNELS]);

int vf3_native_title_motion_pose(vf3_native_pose_workspace *workspace,
    const float channels[VF3_NATIVE_MOTION_CHANNELS], uint8_t kind,
    const float position[3], uint16_t yaw, uint32_t actor_flags,
    const vf3_title_pose_adjustments *adjustments,
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT][16]);

/* The external actor state the recovered row-0 chain reads.  The pose fields
 * themselves come from the evaluated motion; these are the actor words the
 * guest reads around them (see docs/re/motion_row0.md). */
typedef struct {
    uint16_t yaw;            /* actor +0x1E, sign-extended by the caller */
    float position[3];       /* actor +0x10, the seven-pass origin */
    uint8_t mode;            /* actor +97 */
    uint32_t flags;          /* actor +72 (word0) */
    uint32_t pose_flags;     /* actor +0x48 */
    uint32_t global_flags;   /* 0x0C29BCCC */
    int16_t arg;             /* actor +0x22E4 */
    float offset[3];         /* actor +0x208C/+0x2090/+0x2094 */
    uint8_t aim_record;      /* actor +0x1FBF: index into the aim-record table */
} vf3_native_motion_actor;

/* Recovered native row 0 of the pose orchestration (0x8C09EAF2): the root
 * orientation from pose fields 0..2 and the actor yaw, the seven-pass
 * translation, the halfword frame from fields 3..5 and the actor +0x22E4
 * argument, and the unit_triple heading/pitch from the summed actor triple.
 * `channels[0..20]` feed the seven-point transform.  Returns 0 on success,
 * -1 for bad arguments, -2 for a non-finite actor transform, -3 when the
 * seven points cannot be built, -4 when the row-0 basis is rejected. */
int vf3_native_motion_row0(const int16_t fields[VF3_NATIVE_POSE_FIELDS],
                           const vf3_native_motion_actor *actor,
                           const float channels[21], float out[16]);

/* The aim-record table the pose orchestration (0x8C09EAF2) selects from with
 * the actor byte at +0x1FBF: r11 = *(u32 *)(0x0C10DABC + byte * 4).  The table
 * and its five records are image constants (0x0C10DABC / 0x0C10D940 in
 * 1ST_READ), so the native port carries them as data.  `vf3_native_motion_aim_record`
 * returns the twelve leading floats of record `kind` (the span the aim_frame
 * builders read: the two endpoints and the two ratios), or -1 when `kind` is
 * outside the five valid entries.  See docs/re/motion_row0.md. */
int vf3_native_motion_aim_record(uint8_t kind, float out[12]);

/* The full 18-row fold with the recovered row 0 substituted for the authored
 * bind row.  The remaining rows keep the documented authored rig.  Returns
 * the same codes as vf3_native_motion_pose, plus -4 when actor is null or
 * the row-0 build fails. */
int vf3_native_motion_pose_actor(
    const vf3_native_motion_stream *stream, int32_t phase,
    vf3_native_motion_rig rig, const vf3_native_motion_actor *actor,
    float matrices[VF3_NATIVE_ATTACHMENT_COUNT]
                  [VF3_NATIVE_ATTACHMENT_MATRIX_FLOATS]);

#endif
