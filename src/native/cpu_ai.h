/* Retail CPU opponent AI, on named state.  docs/re/cpu_ai_recon.md.
 *
 * The AI's output is a pad byte and a hold time.  A behaviour picks a move
 * number; each move number has two byte tables in the game image, one entry
 * per step, giving the buttons and how long to hold them. */
#ifndef VF3_NATIVE_CPU_AI_H
#define VF3_NATIVE_CPU_AI_H

#include <stddef.h>
#include <stdint.h>

/* The retail 1ST_READ image, loaded at 0x0C010000. */
typedef struct {
    const uint8_t *data;
    size_t size;
    unsigned errors; /* reads outside the image */
} vf3_cpu_ai_rom;

/* What the handlers read from a fighter (actor record offsets). */
typedef struct {
    uint8_t character;     /* +97 */
    uint16_t motion;       /* +0x3C */
    uint32_t flags72;      /* +72 */
    uint32_t flags80;      /* +80 */
    uint16_t timer100;     /* +100 */
    int16_t timer102;      /* +102 */
    float value140c;       /* +0x140C */
    float value1410;       /* +0x1410 */
    uint8_t attack_class;  /* +0x1A21 */
    uint32_t flags1a7c;    /* +0x1A7C */
    int16_t value1bce;     /* +0x1BCE */
    /* read or written only by the decision layer */
    uint32_t flags0;       /* +0: 0x40000000 mirrors the direction buttons */
    uint8_t state3b;       /* +0x3B */
    uint16_t frame62;      /* +62 */
    uint32_t flags4c;      /* +0x4C */
    float value5c;         /* +0x5C */
    int16_t angle30;       /* +30 */
    int16_t angle106;      /* +106 */
    int16_t angle1394;     /* +0x1394 */
    uint32_t flags1a04;    /* +0x1A04 */
    uint16_t length1a0c;   /* +0x1A0C */
    uint32_t word1b98;     /* +0x1B98 */
    uint8_t pad;           /* +0x1B80: the button byte; the AI's output */
    /* read by the statistics of the adaptive level only */
    uint16_t value224a;    /* +0x224A */
    int8_t flag2277;       /* +0x2277 */
} vf3_cpu_fighter;

/* brain->odds[] is the guest's +46..+61, copied from the difficulty table.
 * Most are "1 in N" chances. */
enum {
    VF3_ODDS_RELOAD = 0,   /* frames between decisions */
    VF3_ODDS_GUARD = 1,    /* +47 */
    VF3_ODDS_REACT = 2,    /* +48 */
    VF3_ODDS_ANSWER = 3,   /* +49 */
    VF3_ODDS_SPACING = 4,  /* +50 */
    VF3_ODDS_VERSUS = 5,   /* +51 */
    VF3_ODDS_PRESS = 6,    /* +52 */
    VF3_ODDS_IDLE_MIN = 8, /* +54: a count, not a chance */
    VF3_ODDS_MOVE = 9,     /* +55 */
    VF3_ODDS_NEAR = 11,    /* +57 */
    VF3_ODDS_TURN = 12,    /* +58 */
    VF3_ODDS_TIMED = 15    /* +61 */
};

/* Per-fighter AI state (guest offsets in comments). */
typedef struct {
    uint32_t flags16;     /* +16: the context's flags, kept between frames */
    uint16_t hold;        /* +20: duration of the current step */
    uint16_t countdown;   /* +22: frames until the next decision */
    uint16_t wait;        /* +24 */
    uint16_t still;       /* +28 */
    uint16_t timer30;     /* +30 */
    uint16_t idle;        /* +32 */
    uint16_t roll;        /* +34 */
    uint16_t ready;       /* +36 */
    int16_t counter;      /* +38 */
    uint16_t move;        /* +40 */
    uint8_t index;        /* +44: position in the move's sequence */
    uint8_t buttons;      /* +45 */
    uint8_t odds[16];     /* +46..+61 */
    uint8_t behaviour;    /* +64: the committed behaviour */
    uint8_t dispatched;   /* +65 */
    uint32_t behaviour_bit; /* +68 */
    uint8_t phase;        /* +72: 1 once the behaviour has started */
    uint16_t queued_move; /* +74 */
    uint16_t pick;        /* +76 */
    int8_t variant;       /* +78 */
    int8_t level;         /* +79: difficulty setting */
    uint8_t burst;        /* +0x85 */
    uint8_t long_burst;   /* +0x86 */
    /* the statistics behind the adaptive level (cpu_ai_level.c) */
    uint8_t side;         /* +0x84: the fighter counted as "foe" below */
    float combo_score;    /* +80 */
    uint32_t last_value;  /* +84: the foe's last +0x224A */
    uint32_t foe_frames[3]; /* +88: frames with +72 bit 0x4000, 0x1000, 0x20000 */
    uint32_t foe_run;     /* +100: frames of its current +0x2277 run */
    uint32_t foe_runs;    /* +104: finished runs */
    uint32_t own_frames[3]; /* +108: the same three for the other fighter */
    uint32_t own_run;     /* +120 */
    uint32_t own_runs;    /* +124 */
    float raise_bonus;    /* +128: grows with each level rise */
} vf3_cpu_brain;

/* Scratch block a behaviour and the sequence reader share. */
typedef struct {
    uint32_t flags;    /* +0: bit 0 = a sequence is running */
    uint8_t character; /* +8 */
    uint32_t flags12;  /* +12: self +72 */
    uint32_t flags16;  /* +16: opponent +72 */
    uint32_t flags20;  /* +20: self +0x4C */
    uint32_t flags24;  /* +24: opponent +0x4C */
    uint32_t flags28;  /* +28: self +80 */
    uint32_t flags32;  /* +32: self +0 */
    float value36;     /* +36: self +0x5C */
    uint32_t value44;  /* +44: behaviour number */
    uint32_t value48;  /* +48: its bit */
    uint32_t move;     /* +52: move number, times four after a lookup */
    uint32_t buttons;  /* +56 */
    uint32_t duration; /* +60 */
    uint32_t step;     /* +64 */
    vf3_cpu_fighter *self;           /* +72 */
    const vf3_cpu_fighter *opponent; /* +76 */
} vf3_cpu_context;

/* Game state outside the two records. */
typedef struct {
    vf3_cpu_ai_rom rom;
    uint32_t seed;  /* 0x0C29BD74 */
    int8_t rank;    /* 0x0C29BCEF */
    int8_t stage;   /* 0x0C29BB7A */
    int8_t course;  /* 0x0C29BB7C */
    /* gates read by the decision layer */
    uint32_t phase_flags;  /* 0x0C29B864 */
    uint32_t phase_flags4; /* 0x0C29B868 */
    uint8_t mode;          /* 0x0C29BB75: picks the behaviour table */
    uint32_t system_flags; /* 0x0C29BCCC: 0x20000 enables the mode paths */
    uint32_t stop_flags;   /* 0x0C29BCC0 */
    uint32_t control[2];   /* the words [0x0C29BBAC] and [0x0C29BBB0] point at */
    uint8_t side;          /* which fighter `self` is: 0 or 1 */
    /* difficulty selection and the adaptive level (cpu_ai_level.c) */
    uint8_t setting;       /* 0x0C11E506: the difficulty option */
    int8_t ladder_rank;    /* 0x0C29BB78 */
    int8_t adaptive_level; /* 0x0C29BB80: 0..8, used in mode 2 */
    uint8_t new_session;   /* 0x0C29BB74: 1 = clear the statistics */
    uint8_t level_raised;  /* 0x0C29BB76 */
    uint16_t value_now[2]; /* 0x0C29BB68: each side's +0x224A this frame */
    uint16_t value_best[2]; /* 0x0C29BB70: the highest so far */
    uint16_t sound;        /* out: sound the AI asks for, 0 if none */
} vf3_cpu_env;

/* The retail generator (0x8C0C9CE6). */
uint32_t vf3_cpu_random(uint32_t *seed);

/* 0x8C08D158: look up the buttons and duration of context->move's step. */
void vf3_cpu_read_step(vf3_cpu_context *context, vf3_cpu_ai_rom *rom);

/* The behaviour handlers, and the sequence advance (0x8C08D0EE). */
typedef void vf3_cpu_behaviour(vf3_cpu_brain *brain, vf3_cpu_context *context,
                               vf3_cpu_env *env);

vf3_cpu_behaviour vf3_cpu_reset;         /* 0x8C08C80E */
vf3_cpu_behaviour vf3_cpu_idle;          /* 0x8C08C82A */
vf3_cpu_behaviour vf3_cpu_react;         /* 0x8C08C82E */
vf3_cpu_behaviour vf3_cpu_random_move;   /* 0x8C08C902 */
vf3_cpu_behaviour vf3_cpu_answer;        /* 0x8C08C990 */
vf3_cpu_behaviour vf3_cpu_spacing;       /* 0x8C08CAD4 */
vf3_cpu_behaviour vf3_cpu_move_15f;      /* 0x8C08CC3E */
vf3_cpu_behaviour vf3_cpu_move_161;      /* 0x8C08CC8E and 0x8C08D3FC */
vf3_cpu_behaviour vf3_cpu_timed;         /* 0x8C08CCF0 */
vf3_cpu_behaviour vf3_cpu_two_part;      /* 0x8C08CDB4 */
vf3_cpu_behaviour vf3_cpu_versus;        /* 0x8C08CE66 */
vf3_cpu_behaviour vf3_cpu_one_of_twelve; /* 0x8C08CF2A */
vf3_cpu_behaviour vf3_cpu_move_16e;      /* 0x8C08CF90 */
vf3_cpu_behaviour vf3_cpu_close_guard;   /* 0x8C08D000 */
vf3_cpu_behaviour vf3_cpu_move_e9;       /* 0x8C08D0AA */
vf3_cpu_behaviour vf3_cpu_advance;       /* 0x8C08D0EE */
vf3_cpu_behaviour vf3_cpu_variant;       /* 0x8C08D240 */
vf3_cpu_behaviour vf3_cpu_course;        /* 0x8C08D460 */
vf3_cpu_behaviour vf3_cpu_pressure;      /* 0x8C08D512 */

/* The decision layer (cpu_ai_decide.c). */

/* 0x8C08B644 and 0x8C08B664: a new CPU task.  Clears it (0x8C08B684) and
 * loads its difficulty row (0x8C08B730) from env->setting and env->rank.
 * A few fields are left as they were, so zero the brain first for a fresh
 * task. */
void vf3_cpu_init(vf3_cpu_brain *brain, vf3_cpu_env *env);

/* 0x8C08B730 alone: a task already running takes the difficulty row of
 * env->setting and env->rank. */
void vf3_cpu_load_odds(vf3_cpu_brain *brain, vf3_cpu_env *env);

/* The first part of 0x8C08BB14: remember both sides' +0x224A. */
void vf3_cpu_track(const vf3_cpu_brain *brain, const vf3_cpu_context *context,
                   vf3_cpu_env *env);

/* 0x8C08D60A: the mode 2 statistics that raise the level. */
void vf3_cpu_rate(vf3_cpu_brain *brain, const vf3_cpu_context *context,
                  vf3_cpu_env *env);

/* 0x8C08B89C: fold the fighters' flags into the context and step the timers. */
void vf3_cpu_observe(vf3_cpu_brain *brain, vf3_cpu_context *context);

/* 0x8C08BB14: pick a behaviour, run it and write self->pad. */
void vf3_cpu_decide(vf3_cpu_brain *brain, vf3_cpu_context *context, vf3_cpu_env *env);

/* 0x8C08B7EA and 0x8C08B832: one frame of the AI for the fighter on
 * env->side (the two differ only in which fighter is `self`). */
void vf3_cpu_step(vf3_cpu_brain *brain, vf3_cpu_fighter *self,
                  const vf3_cpu_fighter *opponent, vf3_cpu_env *env);

#endif
