/* arcade.h - the single-player ladder of the retail Normal Mode, read from
 * 1ST_READ.BIN: who is fought, in which costume, on which stage. */
#ifndef VF3_NATIVE_ARCADE_H
#define VF3_NATIVE_ARCADE_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum {
    VF3_ARCADE_FIGHTS = 9,       /* eight fighters drawn by lot, then Dural */
    VF3_ARCADE_DURAL = 9,        /* fighter kind */
    VF3_ARCADE_ROUNDS = 3,       /* rounds to win a match (retail HUD) */
    VF3_ARCADE_ROUND_SECONDS = 30
};

/* 0x8C0C9CE6, the game's random number: 15 bits, *seed steps on. */
uint32_t vf3_arcade_random(uint32_t *seed);
/* 0x8C0C7558: the opponents of one run, by fighter kind. */
void vf3_arcade_ladder(uint32_t *seed, uint8_t ladder[VF3_ARCADE_FIGHTS]);
/* 0x8C0C72D4: the CPU's costume, from the player's costume and its own kind.
 * Costumes 0..12 are the first colours, kind + 13 the second. */
uint8_t vf3_arcade_costume(uint8_t player_costume, uint8_t kind);
/* The stage a fighter is fought on (table at 0x8C110951).  Dural's stage is
 * drawn at run time and is not in the table: 0. */
uint8_t vf3_arcade_stage(uint8_t kind);
/* 0x8C0C9CC0, the game's other draw from the same seed.  Its multiplier and
 * increment are game state (0x0C29BD78, 0x0C29BD7C); the captured fights all
 * hold 69069 and 1. */
uint32_t vf3_arcade_draw(uint32_t *seed);
/* Dural's stage: one of sixteen for the player's costume, picked with that
 * draw (table behind 0x8C110AFC).  A value of 16 + n plays on stage n.
 * 0 when `image`, which is 1ST_READ.BIN, does not hold the table. */
uint8_t vf3_arcade_dural_stage(const uint8_t *image, size_t size,
                               uint8_t player_costume, uint32_t *seed);

/* One run through the ladder.  The order of fights and the way a match leads
 * on are retail (0x8C099DE0); the screens and their timing are the port's. */
typedef enum {
    VF3_ARCADE_OFF,
    VF3_ARCADE_FIGHTING,
    VF3_ARCADE_WON,       /* the next opponent is coming */
    VF3_ARCADE_CONTINUE,  /* counting down */
    VF3_ARCADE_GAME_OVER,
    VF3_ARCADE_ENDED      /* the Dural match is over, won or not */
} vf3_arcade_screen;

typedef enum {
    VF3_ARCADE_NOTHING,
    VF3_ARCADE_LOAD_FIGHT, /* start the match `fight` names */
    VF3_ARCADE_LEAVE       /* back to the menu */
} vf3_arcade_action;

enum {
    VF3_ARCADE_CONFIRM_TICKS = 60,   /* a screen ignores buttons this long */
    VF3_ARCADE_WON_TICKS = 300,
    VF3_ARCADE_CONTINUE_SECONDS = 10,
    VF3_ARCADE_END_TICKS = 600
};

typedef struct {
    vf3_arcade_screen screen;
    uint8_t ladder[VF3_ARCADE_FIGHTS]; /* opponents, by fighter kind */
    unsigned fight;                    /* 1..9 */
    unsigned ticks;                    /* on the current screen */
    bool won;                          /* the last match */
} vf3_arcade_run;

void vf3_arcade_run_start(vf3_arcade_run *run, uint32_t seed);
/* One field.  `match_over` and `won` describe the match on screen, `confirm`
 * is a fresh press of start or punch. */
vf3_arcade_action vf3_arcade_run_step(vf3_arcade_run *run, bool match_over, bool won,
                                      bool confirm);
/* The number the continue screen shows. */
unsigned vf3_arcade_continue_count(const vf3_arcade_run *run);

#endif
