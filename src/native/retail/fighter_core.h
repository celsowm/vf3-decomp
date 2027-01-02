/* Inside of the fight: what its files share.  Callers use retail_fight.h. */
#ifndef VF3_NATIVE_FIGHTER_CORE_H
#define VF3_NATIVE_FIGHTER_CORE_H

#include "fighter_record.h"
#include "retail_ram.h"

/* Words of the game the fight reads. */
enum {
    G_MODE = 0x0C29B864, G_PHASE = 0x0C29B868, G_STAGE = 0x0C29B880,
    G_MOTHEAD = 0x0C29B9F4, G_PACK = 0x0C29B9F8,
    G_TASKS = 0x0C29BB84, G_PLAYER_A = 0x0C29BB94, G_PLAYER_B = 0x0C29BB98,
    G_VIEW = 0x0C29BBA4,
    G_PAUSE = 0x0C29BCC0, G_GRAVITY = 0x0C29BCC4, G_EVENTS = 0x0C29BCCC,
    G_REACH = 0x0C29BCD0, G_CLOCK = 0x0C29BCD8, G_TRAINING = 0x0C29BCED,
    G_STAGE_FLAGS = 0x0C29BD5C
};
#define DEMO 0x000C0000u /* in G_MODE and G_PHASE: nobody is fighting */

static inline uint32_t stage(const vf3_retail *g) { return u8(g, G_STAGE) & 15u; }
static inline uint32_t stance(const vf3_retail *g, uint32_t f, uint32_t at)
{
    return u16(g, u32(g, f + F_STANCES) + at);
}
static inline int32_t s32_clock(const vf3_retail *g) { return (int32_t)u32(g, G_CLOCK); }
static inline void stop_moving(vf3_retail *g, uint32_t f)
{
    for (uint32_t at = 0; at < 12u; at += 4u) {
        w32(g, f + F_SPEED_X + at, 0);
        w32(g, f + F_PUSH_X + at, 0);
    }
}

/* The Saturn looks at some slow things for one fighter in one frame and for the
 * other in the next. */
static inline int rests(const vf3_retail *g, uint32_t f)
{
#ifdef VF3_SOFT_FLOAT
    return (u16(g, u32(g, 0x0C29BBF4u) + 0x30u) + u8(g, f + F_SIDE)) & 1u;
#else
    (void)g;
    (void)f;
    return 0;
#endif
}

/* Every call into this code happens between these two. */
typedef uint64_t fight_float;
fight_float fight_float_begin(void);
void fight_float_end(fight_float last);

/* fighter_math.c */
float turn_sin(uint32_t angle);
float turn_cos(uint32_t angle);
void sine_cosine(uint32_t angle, float *sine, float *cosine); /* the processor's own */
int32_t heading(vf3_retail *g, float x, float z); /* 0x0C069624 */
void turn_pair(uint32_t angle, float *x, float *z); /* 0x0C09553C */
float inverse_root(float square);
float inverse_length(float square);
typedef struct { float x, z, distance; int32_t angle; } wall_point;
wall_point nearest_wall(vf3_retail *g, float x, float z); /* 0x0C06E8C4 */
wall_point fighter_wall(vf3_retail *g, uint32_t f);       /* 0x0C06E8A2 */
int ring_crossing(vf3_retail *g, float x, float z, float to_x, float to_z, float *at_x, float *at_z); /* 0x0C06E056 */
int ring_edge(vf3_retail *g, float x, float z, float to_x, float to_z, float *at_x, float *at_z,
              int32_t *way);
float ring_floor(const vf3_retail *g);                    /* 0x0C0BF4B2 */

/* Sums of products, rounded once as the console's vector unit does.  The
 * Saturn has routines of its own for them (VF3_SOFT_FLOAT). */
#ifdef VF3_SOFT_FLOAT
float vf3_sum2(float a, float b, float c, float d);
float vf3_sum3(float a, float b, float c, float d, float e, float f, float g);
#define sum2 vf3_sum2
#define sum3 vf3_sum3
#else
static inline float sum2(float a, float b, float c, float d)
{
    return (float)(0.0 + (double)a * b + (double)c * d);
}
static inline float sum3(float a, float b, float c, float d, float e, float f, float g)
{
    return (float)(0.0 + (double)a * b + (double)c * d + (double)e * f + g);
}
#endif

/* fighter_ground.c */
float ground_height(vf3_retail *g, float x, float z);         /* 0x0C068E0E */
float height_on_raft(vf3_retail *g, float x, float z, float height); /* 0x0C087ACE */
uint32_t ground_below(vf3_retail *g, float x, float z, float normal[3]); /* 0x0C06911C */
void probe_ring(vf3_retail *g, uint32_t f);                   /* 0x0C0CA6C6 */
void find_footing(vf3_retail *g, uint32_t f, uint32_t other); /* 0x0C0C6770 */

/* fighter_motion.c: what plays */
uint32_t motion_command(const vf3_retail *g, uint32_t motion, uint32_t command); /* 0x0C0AE0A4 */
uint32_t follow_up(const vf3_retail *g, uint32_t f, uint32_t kind);              /* 0x0C0AFB24 */
void install_motion(vf3_retail *g, uint32_t f, uint32_t other, uint32_t motion); /* 0x0C0AD390 */
void start_motion(vf3_retail *g, uint32_t f, uint32_t motion);        /* 0x0C0AD178 */
void start_reaction(vf3_retail *g, uint32_t f, uint32_t motion);      /* 0x0C0AD112 */
void blend_back(vf3_retail *g, uint32_t f, uint32_t motion);          /* 0x0C0AF91C */
void blend_along(vf3_retail *g, uint32_t f, uint32_t motion);         /* 0x0C0AF93E */
void swap_motion(vf3_retail *g, uint32_t f, uint32_t motion, int reaction); /* 0x0C0AD1AA */
uint32_t idle_choice(const vf3_retail *g, uint32_t f, uint32_t other); /* 0x0C0AA610 */

/* fighter_script.c: what happens at which frame */
void play_motion(vf3_retail *g, uint32_t f, uint32_t other);          /* 0x0C0AE0EC */

/* fighter_track.c: the animation's channels and the blend between motions */
void load_track(vf3_retail *g, uint32_t f, uint32_t motion);  /* 0x0C09D5BE */
void keep_stances(vf3_retail *g, uint32_t f);                 /* 0x0C09F070 */
void begin_blend(vf3_retail *g, uint32_t f);                  /* 0x0C09F1AC */
int32_t track_time(const vf3_retail *g, uint32_t f);          /* 0x0C09EFE6 */
void sample_pose(vf3_retail *g, uint32_t f, int32_t time);    /* 0x0C09EE18 */

/* fighter_action.c: what the fighter does */
void arbitrate(vf3_retail *g, uint32_t a, uint32_t b);       /* 0x0C0A9C3C */
void take_request(vf3_retail *g, uint32_t f, uint32_t other); /* 0x0C0A9F60 */
void run_action(vf3_retail *g, uint32_t f, uint32_t other);   /* 0x0C0AA444 */
void run_follow_up(vf3_retail *g, uint32_t f);                /* 0x0C0AF88C */
void leave_ground(vf3_retail *g, uint32_t f, uint32_t *flags);   /* 0x0C0B1032 */
void touch_ground(vf3_retail *g, uint32_t f, uint32_t *flags);   /* 0x0C0B10A8 */

/* fighter_hit.c: what a hit does */
void lose_health(vf3_retail *g, uint32_t f, uint32_t other, int32_t damage); /* 0x0C0B12AC */
void count_damage(vf3_retail *g, uint32_t f, uint32_t other, int32_t damage, uint32_t hits); /* 0x0C0B1464 */
uint32_t pick_reaction(vf3_retail *g, uint32_t attacker, uint32_t f, uint32_t level,
                       uint32_t motion, uint32_t *flags);     /* 0x0C074AFE */

/* fighter_move.c: where the body goes */
void time_landing(vf3_retail *g, uint32_t f);                 /* 0x0C0AF7DC */
void face_other(vf3_retail *g, uint32_t f, uint32_t other);   /* 0x0C0AFB62 */
void move_body(vf3_retail *g, uint32_t f);                    /* 0x0C0BF154 */
void keep_trail(vf3_retail *g, uint32_t f);                   /* 0x0C0CC5E6 */
void settle_state(vf3_retail *g, uint32_t f);                 /* 0x0C0AFF76 */
int hit_wall(vf3_retail *g, uint32_t f);                      /* 0x0C0BFEE2 */
int32_t edge_angle(vf3_retail *g, uint32_t f);                /* 0x0C0CA34C */

/* fighter_ring.c */
void check_ring(vf3_retail *g, uint32_t f);                   /* 0x0C0BF4F2 */

/* fighter_pose.c */
void pose_body(vf3_retail *g, uint32_t f, uint32_t points);   /* 0x0C09EAE2 */
void new_pose(vf3_retail *g, uint32_t f);                     /* 0x0C09EA66 */
void bend_limbs(vf3_retail *g, uint32_t f);                   /* 0x0C09532C */

/* Turns the vector at one address by the matrix at another. */
void turn_by(const vf3_retail *g, uint32_t part, uint32_t vector, float out[3]);

/* fighter_contact.c: the two bodies, the ground and the walls */
void touch_bodies(vf3_retail *g, uint32_t pair, uint32_t a, uint32_t b); /* 0x0C073AAC */
void part_bodies(vf3_retail *g, uint32_t pair, uint32_t a, uint32_t b);  /* 0x0C07413E */
void touch_ground_points(vf3_retail *g, uint32_t f);          /* 0x0C0CAB30 */
void reach_ground(vf3_retail *g, uint32_t f);                 /* 0x0C0C6EAC */
void touch_walls(vf3_retail *g, uint32_t f);                  /* 0x0C0CAFEC */
void exchange_strikes(vf3_retail *g);                         /* 0x0C074E1C */
void begin_contact(vf3_retail *g, uint32_t pair);             /* 0x0C073850 */
void run_contact(vf3_retail *g, uint32_t pair);               /* 0x0C0738EA */

/* fighter_strike.c */
void strike(vf3_retail *g, uint32_t attacker, uint32_t f);    /* 0x0C0750BE */

void strike_held(vf3_retail *g, uint32_t attacker, uint32_t f); /* 0x0C0B1134 */

/* fighter_pair.c: what the two know of each other */
void run_pair(vf3_retail *g);                                 /* 0x0C0AFEF4 */

/* fighter_frame.c */
void create_fighter(vf3_retail *g, uint32_t f);               /* 0x0C0A95B4 */
void run_fighter(vf3_retail *g, uint32_t f);                  /* 0x0C0A99A6 */

/* fighter_sound.c */
void note_sound(vf3_retail *g, uint32_t request);             /* 0x0C0C9EFE */
void play_sound(vf3_retail *g, uint32_t request);             /* 0x0C0C5D86 */
void fall_sound(vf3_retail *g, uint32_t f, unsigned kind);    /* 0x0C0C9DB6 */

#endif
