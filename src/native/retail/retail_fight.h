/* The game's own fight, in readable C: commands, motions, hits and throws.
 *
 * It runs on the files of the user's disc.  Load them once per pair of
 * fighters and stage, start a round, then step it once per 1/60 second with a
 * pad byte for each side.  Every routine behind it is compared with the
 * original program by retail_fight_test. */
#ifndef VF3_NATIVE_RETAIL_FIGHT_H
#define VF3_NATIVE_RETAIL_FIGHT_H

#include "matrix.h"
#include "retail_ram.h"
#include "terrain_height.h"

#include <stdbool.h>
#include <stddef.h>

/* The pad byte.  Left and right are the screen's; the fight turns them into
 * forward and back. */
enum {
    VF3_PAD_PUNCH = 0x01, VF3_PAD_KICK = 0x02, VF3_PAD_GUARD = 0x04, VF3_PAD_ESCAPE = 0x08,
    VF3_PAD_DOWN = 0x10, VF3_PAD_UP = 0x20, VF3_PAD_RIGHT = 0x40, VF3_PAD_LEFT = 0x80
};

enum { VF3_RETAIL_JOINTS = 18, VF3_RETAIL_HEALTH = 200 };

typedef struct {
    const void *data;
    size_t size;
} vf3_retail_file;

typedef struct {
    vf3_retail_file program; /* 1ST_READ.BIN */
    vf3_retail_file mothead; /* MOTHEAD.BIN */
    vf3_retail_file pack;    /* MTaaabbb.BIN of the pair */
    vf3_retail_file ground;  /* STxx.CLI */
    uint8_t stage;           /* its number */
} vf3_retail_files;

/* One fighter as the picture needs it. */
typedef struct {
    float joints[VF3_RETAIL_JOINTS][16]; /* in the world */
    vf3_native_hand_blend hands[2];
    float position[3], ground;
    uint32_t state, flags, flags2, traits;
    int16_t face_angle;
    uint16_t angle;
    uint16_t motion, frame, length;
    uint8_t action, face; /* the head's slot for the face */
    int health;
    bool down, out; /* lost by health, by leaving the ring */
} vf3_retail_view;

/* A piece that hangs from a fighter, by the program's number (fighter_pieces.h). */
typedef struct {
    uint32_t model;
    float matrix[16]; /* in the world */
} vf3_retail_piece;
enum { VF3_RETAIL_PIECES = 160 };

/* The points of a fighter's loose panels, one panel after the other in the order
 * of vf3_fighter_cloth_find: position and normal, in the joint each is sewn to. */
enum { VF3_RETAIL_PANELS = 4, VF3_RETAIL_CLOTH_POINTS = 250 };
typedef struct {
    unsigned panels;
    uint16_t count[VF3_RETAIL_PANELS];
    float points[VF3_RETAIL_CLOTH_POINTS][6];
} vf3_retail_cloth;

typedef struct vf3_retail_fight vf3_retail_fight;

vf3_retail_fight *vf3_retail_fight_create(void);
void vf3_retail_fight_destroy(vf3_retail_fight *fight);
/* Copies the files.  False when one is missing or too large. */
bool vf3_retail_fight_load(vf3_retail_fight *fight, const vf3_retail_files *files);
void vf3_retail_fight_sounds(vf3_retail_fight *fight,
                             void (*sound)(void *user, uint32_t request), void *user);

/* The options that reach into the fight; they hold for the rounds started after
 * it.  Without it both have VF3_RETAIL_HEALTH and the rounds 15 seconds' rules. */
typedef struct {
    uint16_t health[2];
    uint8_t time_limit, recovery; /* as in settings.h */
} vf3_retail_options;
void vf3_retail_fight_set(vf3_retail_fight *fight, const vf3_retail_options *options);
/* What the last round leaves for the next one.  In a team battle its winner
 * stays and recovers by the option; after a draw at the last point of both, both
 * start with a sliver of health. */
typedef struct {
    uint8_t number;   /* of the coming round, from 1 */
    uint8_t winner;   /* 0 or 1; 2 for nobody */
    uint16_t health;  /* what the winner had left */
    uint16_t seconds; /* left on the clock */
    bool knockout, sudden_death;
} vf3_retail_bout;
void vf3_retail_fight_after(vf3_retail_fight *fight, const vf3_retail_bout *last, bool team);
/* The next rounds are training: blows are counted and cost no health. */
void vf3_retail_fight_training(vf3_retail_fight *fight, bool on);

/* Both fighters by their number in the game, 0 (Akira) to 12, and their
 * costumes, which are that number or one of 13 to 25. */
void vf3_retail_fight_round(vf3_retail_fight *fight, const uint8_t kinds[2],
                            const uint8_t costumes[2], unsigned ticks);
/* ROB_xxx.POL of the costume that `side` wears in the coming rounds, where its
 * loose panels are; it is copied.  Without it the fighter has none. */
bool vf3_retail_fight_costume(vf3_retail_fight *fight, unsigned side, const vf3_retail_file *body);
/* Where the camera looks, which decides the sides of the screen. */
void vf3_retail_fight_camera(vf3_retail_fight *fight, uint16_t yaw);
void vf3_retail_fight_step(vf3_retail_fight *fight, const uint8_t pads[2]);
/* Stage 11's rafts as they lie now; NULL for still ground. */
void vf3_retail_fight_rafts(vf3_retail_fight *fight,
                            const vf3_st0b_platform rafts[VF3_ST0B_PLATFORM_COUNT]);
/* The round is decided: pads are no longer read, the clock stops, and the
 * winner (0 or 1; -1 for nobody) celebrates as soon as they stand. */
void vf3_retail_fight_decide(vf3_retail_fight *fight, int winner, unsigned choice);

void vf3_retail_fight_view(const vf3_retail_fight *fight, unsigned side, vf3_retail_view *view);
/* Hair, braids, sashes, hats, masks: how many, at most VF3_RETAIL_PIECES. */
unsigned vf3_retail_fight_pieces(vf3_retail_fight *fight, unsigned side,
                                 vf3_retail_piece pieces[VF3_RETAIL_PIECES]);
void vf3_retail_fight_cloth(const vf3_retail_fight *fight, unsigned side, vf3_retail_cloth *cloth);

/* The memory and a fighter's record in it, for the CPU player and the tests. */
vf3_retail *vf3_retail_fight_memory(vf3_retail_fight *fight);
uint32_t vf3_retail_fighter(unsigned side);

#endif
