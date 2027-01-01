/* A fighter's record, 0x23A8 bytes, as the game lays it out.  The names say
 * what the fight code uses a field for; docs/re/moves.md has the flag bits. */
#ifndef VF3_NATIVE_FIGHTER_RECORD_H
#define VF3_NATIVE_FIGHTER_RECORD_H

enum {
    FIGHTER_A = 0x0C1FEFE4, FIGHTER_B = 0x0C20138C, FIGHTER_SIZE = 0x23A8,

    F_STATE = 0x00,          /* word of state bits, S_... below */
    F_SIDE = 0x04,           /* byte */
    F_X = 0x10, F_Y = 0x14, F_Z = 0x18, /* where the animation's root stands */
    F_ANGLE = 0x1E,
    F_SPEED_X = 0x24, F_SPEED_Y = 0x28, F_SPEED_Z = 0x2C,
    F_REQUEST = 0x30,        /* wanted: kind in the top byte, motion below */
    F_NEXT_REQUEST = 0x34,   /* the same for the next frame; wins over the pad */
    F_ACTION = 0x38,         /* what the fighter is doing, same form */
    F_ACTION_KIND = 0x3B,
    F_MOTION = 0x3C, F_FRAME = 0x3E, F_FRACTION = 0x40, F_RATE = 0x42,
    F_COUNT = 0x44,
    F_HEALTH = 0x46,
    F_FLAGS = 0x48,          /* the motion's flags, M_... below */
    F_FLAGS2 = 0x4C,
    F_RANGE = 0x50,          /* range and facing bits against the opponent */
    F_TABLE = 0x54,          /* the character's data */
    F_STANCES = 0x58,        /* halves: the character's basic motions */
    F_DISTANCE = 0x5C,
    F_COSTUME = 0x60, F_CHARACTER = 0x61,
    F_STEP = 0x62,           /* step of the action's handler */
    F_PHASE = 0x63,          /* of an attack: 1 startup, 2 active, 3 recovery */
    F_AIR_FRAMES = 0x64,
    F_STUN = 0x66,
    F_TAPS = 0x68,
    F_BEARING = 0x6A,        /* angle towards the opponent */
    F_HIPS = 0x430,          /* position of the hips */
    F_HIPS_Y = 0x434, F_HIPS_Z = 0x438,
    F_RUN_KEY = 0xFF4, F_RUN_FRAMES = 0xFF8, F_WALL_HIT = 0xFF9,
    F_RUN_SIDE = 0xFFC,
    F_LAUNCH_X = 0x1000, F_LAUNCH_Y = 0x1004, F_LAUNCH_Z = 0x1008,
    F_POINTS = 0x138C,       /* pointer: 28 body points, 12 bytes each */
    F_LAST_POINTS = 0x1390,  /* the same on the frame before */
    F_RADII = 0x12AC,        /* 28 floats: how thick the body is there */
    F_TOUCHED = 0x131C,      /* 28 words: which of the other's points each one meets */
    F_BODY_ANGLE = 0x1394,
    F_RECOIL = 0x1398,
    F_ROOMS = 0x14E4,        /* three reaches of a throw */
    F_PUSH_X = 0x139C, F_PUSH_Y = 0x13A0, F_PUSH_Z = 0x13A4,
    F_SHOVE_X = 0x13A8, F_SHOVE_Y = 0x13AC, F_SHOVE_Z = 0x13B0, /* one contact's push */
    F_SHOVED_X = 0x1488, F_SHOVED_Y = 0x148C, F_SHOVED_Z = 0x1490, /* their sum */
    F_THROW_MOTION = 0x13BC, F_THROW_FRAMES = 0x13BE,
    F_OVER_EDGE = 0x13D0,
    F_RESULT = 0x13D4,       /* how the last attack ended */
    F_QUEUED = 0x13F8, F_QUEUED_FRAME = 0x13FC,
    F_ATTACK_COUNT = 0x13FE, F_SEEN_ATTACK = 0x1400, F_GUARDED_ATTACK = 0x1402,
    F_LAST_FRAME = 0x1404,
    F_FOLLOW = 0x1406,       /* follow-up that waits for its frame */
    F_FACE_ANGLE = 0x1494,
    F_GROUND = 0x15DC,       /* height of the ground below */
    F_HEIGHTS = 0x15A8,      /* the same below each of the 28 points */
    F_WALL_IN = 0x1618,      /* 28 pairs: how deep a point is in the wall */
    F_WALL_ROOM = 0x16F8,    /* ... and how far it is from it */
    F_WALL_DEPTH = 0x17D8,   /* 28 floats: F_WALL_IN's length, squared */
    F_GROUND_KINDS = 0x185C, /* 28 words: what is below each point */
    F_CONTACTS = 0x14D8,     /* body points that touch the ground */
    F_RING = 0x1890,         /* where in the ring; 4 is inside */
    F_ENDED_STATE = 0x18CC,  /* state at the start of the frame */
    F_ENDED_FLAGS = 0x1930,
    F_ENDED_FRACTION = 0x193C, F_ENDED_RECOVERY = 0x1940,
    F_LENGTH = 0x1A00, F_NEXT_MOTION = 0x1A02,
    F_HEADER = 0x1A04, F_HEADER2 = 0x1A08, /* the motion's flags as in the file */
    F_STARTUP_END = 0x1A0C, F_ACTIVE_END = 0x1A0E, F_RECOVERY_END = 0x1A10,
    F_JUMP_START = 0x1A12, F_JUMP_TOP = 0x1A14, F_JUMP_LAND = 0x1A16,
    F_MOTION_A = 0x1A18, F_MOTION_B = 0x1A1A,
    F_JUMP_HEIGHT = 0x1A1C,
    F_HIT_PART = 0x1A20, F_HIT_CLASS = 0x1A21, F_DAMAGE = 0x1A22, F_LAUNCH_CLASS = 0x1A23,
    F_HIT_FLAGS = 0x1A24, F_HIT_ANGLE = 0x1A28,
    F_TURN = 0x1A2A,
    F_HIT_SOUND = 0x1A2C, F_JUMP_FLAGS = 0x1A2D,
    F_SCRIPT = 0x1A30, F_SCRIPT_START = 0x1A34,
    F_RANGE_BITS = 0x1A38, F_RANGE_TIMER = 0x1A40,
    F_LATE_FRAME = 0x1A42,
    F_FOLLOWS = 0x1A60, F_FOLLOW_COUNT = 0x1A64,
    F_RISE = 0x1A68,
    F_FOLLOW_MOTION = 0x1A84,
    F_PAD = 0x1B80, F_HISTORY_END = 0x1B82, F_LATEST = 0x1B83, F_SINCE = 0x1B84,
    F_MARKS = 0x1B88, F_RESUME = 0x1B98,
    F_HISTORY = 0x1C00,
    F_BLEND = 0x1FBC,
    F_PARTS = 0x2000, F_STUN_AFTER = 0x2006, F_DRUNK = 0x201C,
    F_OUT_OF_REACH = 0x207C, /* points of a strike that miss this fighter */
    F_JUGGLE_HITS = 0x201D, F_LAUNCHES = 0x201E,
    F_RATE_LOCK = 0x203A,
    F_BASE_DAMAGE = 0x2082,
    F_WALL_TOP = 0x2270,
    F_RING_STATE = 0x2277,

    /* What the two share. */
    PAIR_DEPTH = 0x30, PAIR_COUNT = 0x34, PAIR_X = 0x38, PAIR_Z = 0x3C
};

/* F_STATE */
#define S_MIRRORED 0x02000000u  /* the motion plays left for right */
#define S_UPDATED  0x01000000u  /* went through its first update */
#define S_HELPLESS 0x08000000u  /* stunned, falling or thrown */
#define S_RISING   0x10000000u
#define S_AIRBORNE 0x20000000u
#define S_ENDED    0x80000000u  /* the motion ended this frame */
#define S_LAST     0x00002000u  /* ... and nothing follows it */
#define S_KO       0x04000000u
#define S_RING_OUT 0x00008000u
#define S_LANDED   0x00040000u

/* F_FLAGS */
#define M_BUSY     0x80000000u  /* takes no new command */
#define M_STARTUP  0x40000000u
#define M_RECOVERY 0x20000000u
#define M_CROUCH   0x10000000u
#define M_JUMP     0x08000000u
#define M_MOVES    0x04000000u  /* the next motion starts from the hips */
#define M_TURNS    0x02000000u
#define M_RESTART  0x01000000u
#define M_ATTACK   0x00800000u

#endif
