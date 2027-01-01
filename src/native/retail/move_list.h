/* Every move a fighter can ask for, read from the command scripts and the
 * motion data of the user's disc.  The fight runs the same scripts
 * (fighter_script.c); this follows all their branches without a fight. */
#ifndef VF3_MOVE_LIST_H
#define VF3_MOVE_LIST_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

enum { VF3_MOVE_STEPS = 8, VF3_MOVE_WAYS = 8 };

/* Lever directions, relative to the fighter; 0 is neutral. */
enum { VF3_WAY_DOWN = 1, VF3_WAY_UP = 2, VF3_WAY_FORWARD = 4, VF3_WAY_BACK = 8,
       VF3_WAY_HELD = 0x10 };

/* One step: the lever, oldest first, then the buttons.  Each step after the
 * first is a follow-up to the motion the previous one started. */
typedef struct {
    uint8_t ways[VF3_MOVE_WAYS], way_count;
    uint8_t buttons;     /* P 1, K 2, G 4, E 8, as the pad has them */
    uint8_t context;     /* 0 standing; 1 and 2 crouching for a high and a low
                          * jump, 3 and 4 in the air of one, 5 running,
                          * 6 holding the opponent, 7 held by them */
    uint8_t not_ways;    /* directions the lever must not hold */
    bool crouching;      /* from a crouch */
    bool running;
    bool let_go;         /* K+G with G let go at once */
    bool own_wall, other_wall; /* one of them has a wall at the back or side */
    uint8_t drinks;      /* Shun Di: at least this many */
    uint32_t other_does; /* flags the opponent's motion must have */
    uint32_t reverses;   /* attacks it catches, bits of the opponent's motion */
    bool unknown;        /* has a test this reader does not explain */
    uint32_t facing, not_facing; /* tests on the pair, bit 31 - n of the situation */
    float nearer, farther;       /* distance limits, 0 for none */
    uint32_t against;    /* only these opponents, bit 31 - n for fighter n; 0 for all */
} vf3_move_step;

typedef struct {
    uint16_t motion;     /* the game's number for the animation */
    uint16_t request;    /* how it starts; the high half of the script's word */
    uint8_t step_count;
    vf3_move_step steps[VF3_MOVE_STEPS];
    uint16_t startup, active, total; /* last frame before the hit, last that hits, all */
    uint16_t damage;     /* of all its hits, without bonus */
    bool throws;
} vf3_move;

/* The plainest way to each motion that hits or throws, in motion order.
 * `fighter` is the game's number, 0 to 12.  Returns how many there are, up to
 * `limit`, or -1 when the files are not the game's. */
int vf3_move_list(const void *program, size_t program_size, const void *mothead,
                  size_t mothead_size, unsigned fighter, vf3_move *moves, int limit);

/* Every distinct way to one motion, the plainest first. */
int vf3_move_ways(const void *program, size_t program_size, const void *mothead,
                  size_t mothead_size, unsigned fighter, uint16_t motion,
                  vf3_move *moves, int limit);

/* A move's English name from the community, or NULL (move_names.c). */
const char *vf3_move_name(unsigned fighter, uint16_t motion);

#endif
