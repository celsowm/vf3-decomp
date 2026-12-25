/* Retail move commands, on named state.  docs/re/moves.md.
 *
 * Every fighter's moves are one byte program in 1ST_READ.BIN (root pointers at
 * 0x0C0F3A88, indexed by the character).  The interpreter at 0x8C0782E4 runs
 * it each frame against the pad history: each command tests the history, the
 * fighter or the opponent, and a failed test goes back to the last saved
 * alternative.  A program that gets through leaves a motion request in the
 * fighter record. */
#ifndef VF3_NATIVE_MOVE_SCRIPT_H
#define VF3_NATIVE_MOVE_SCRIPT_H

#include <stddef.h>
#include <stdint.h>

/* A fighter record.  The programs read and write it by offset, so it stays a
 * block of the original layout. */
#define VF3_MOVE_ACTOR_SIZE 0x23A8u

/* Fields of the record the interpreter and its callers name. */
enum {
    VF3_MOVE_REQUEST = 0x30,       /* word: kind bits | motion id */
    VF3_MOVE_FRAME = 0x3E,         /* half: frame of the running motion */
    VF3_MOVE_CHARACTER = 97,       /* byte */
    VF3_MOVE_PAD = 0x1B80,         /* byte */
    VF3_MOVE_LATEST = 0x1B83,      /* byte: newest entry of the history ring */
    VF3_MOVE_SINCE = 0x1B84,       /* byte: entry of the last request */
    VF3_MOVE_HELD_SINCE = 0x1B85,  /* byte: entry of the last match */
    VF3_MOVE_MATCHED = 0x1B86,     /* byte */
    VF3_MOVE_MARKS = 0x1B88,       /* word: marks of the program that matched */
    VF3_MOVE_COUNTDOWN = 0x1B90,   /* half: frame at which to come back */
    VF3_MOVE_RESUME = 0x1B98,      /* word: program to come back to */
    VF3_MOVE_PENDING = 0x1B9C,     /* word: program to run first */
    VF3_MOVE_HISTORY = 0x1C00,     /* 64 entries of 4 bytes */
    VF3_MOVE_OTHER_ID = 0x1A74     /* half */
};

/* What the caller hands over for one run (the guest passes these on the
 * stack).  value is changed by the program's arithmetic commands only inside
 * the run. */
typedef struct {
    uint32_t value;   /* accumulator the value commands test */
    uint32_t allowed; /* bits commands 0x24/0x25 test */
    uint32_t flags;   /* bits commands 0x26/0x27 test */
    uint32_t state;   /* bits commands 0x28/0x29, 0x33, 0x34, 0x52 test */
    uint32_t back;    /* pad bit that means "back" this frame */
    uint32_t forward; /* pad bit that means "forward" this frame */
    uint32_t held;    /* directions held now (high nibble of the pad) */
    uint32_t edge;    /* directions new this frame */
} vf3_move_input;

typedef struct {
    const uint8_t *image;  /* 1ST_READ.BIN, loaded at 0x0C010000 */
    size_t image_size;
    const uint8_t *motion; /* MOTHEAD.BIN */
    size_t motion_size;
    uint8_t *self;         /* VF3_MOVE_ACTOR_SIZE bytes, read and written */
    const uint8_t *other;  /* the opponent's record */

    /* The caller's small structure (bytes 24..27 of its r4).  The wrappers
     * below set the first three. */
    uint8_t history_end; /* oldest history entry a command may reach */
    uint8_t edge_mask;
    uint8_t edge_test;
    uint8_t value_locked; /* non-zero: the value commands fail */

    uint32_t game_flags;  /* word at 0x0C29B868 */
    uint32_t stage_flags; /* word at 0x0C29BD5C */
    uint32_t clock;       /* word at 0x0C29BCD8 */
    uint16_t course;      /* half at 0x0C11E50E */

    /* 0x0C06E8A2: direction of the nearest wall as a sign-extended 16-bit
     * angle.  Only commands 0x40 and 0x42 ask. */
    uint32_t (*wall_angle)(void *user, const uint8_t *self);
    void *user;

    unsigned errors; /* reads or writes outside what was given, or a limit */
} vf3_move_env;

/* 0x8C0782E4.  Returns 1 when the program made a request, 0 otherwise.  When
 * it ends without one, *result (if the program's end writes it) is 0 or -1.
 * marks is the caller's word that command 0x32 adds bits to. */
int vf3_move_script_run(vf3_move_env *env, uint32_t program,
                        const vf3_move_input *input, uint32_t *marks,
                        int32_t *result);

/* 0x8C078170: history reaches back to the last match, edge mask 0xF4. */
int vf3_move_script_held(vf3_move_env *env, uint32_t program,
                         const vf3_move_input *input, uint32_t *marks,
                         int32_t *result);
/* 0x8C07829A: history reaches back to the last request. */
int vf3_move_script_next(vf3_move_env *env, uint32_t program,
                         const vf3_move_input *input, uint32_t *marks,
                         int32_t *result);
/* 0x8C07825E: as above, forgetting any program waiting on the countdown. */
int vf3_move_script_fresh(vf3_move_env *env, uint32_t program,
                          const vf3_move_input *input, uint32_t *marks,
                          int32_t *result);
/* 0x8C0781BA: the pending program first, then program if it is not zero. */
int vf3_move_script_resume(vf3_move_env *env, uint32_t program,
                           const vf3_move_input *input, uint32_t *marks,
                           int32_t *result);

#endif
