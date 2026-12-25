/* Retail move command interpreter 0x8C0782E4 and its wrappers 0x8C078170,
 * 0x8C07829A, 0x8C07825E and 0x8C0781BA.  docs/re/moves.md. */
#include "move_script.h"

#include <fenv.h>
#include <string.h>

#define IMAGE_BASE 0x0C010000u
#define KIND_SIZES 0x0C10F658u /* bytes per record kind, MOTHEAD entries */
#define ROUND_TABLE 0x0C10BDBCu
#define WALL_SIDE_LEFT 0x4000u
#define WALL_SIDE_RIGHT 0xFFFFC000u
#define BACKTRACK_DEPTH 64u
#define STEP_LIMIT 100000u

/* One saved alternative, in the order of the guest's 32 bytes.  The half at
 * +30 is the high half of F_REACH: non-zero means only F_ALTERNATIVE is
 * restored (command 0x0D). */
enum {
    F_EDGE, F_HELD, F_PREVIOUS, F_INDEX, F_WANTED, F_REPEATS, F_ALTERNATIVE,
    F_REACH, F_WORDS
};

typedef struct {
    vf3_move_env *env;
    const vf3_move_input *input;
    uint32_t value;      /* accumulator */
    uint32_t held, edge; /* directions of the history entry being looked at */
    uint32_t previous;   /* directions of the entry that last matched */
    uint32_t wanted;     /* directions a hold command is collecting */
    int32_t repeats;     /* entries the hold command may still take */
    int32_t reach;       /* entries the program may still step back */
    uint32_t index;      /* history entry being looked at */
    unsigned depth;
    /* slot 0 takes the overwrite command 0x0C on an empty stack */
    uint32_t stack[BACKTRACK_DEPTH + 1u][F_WORDS];
} machine;

/* ---- memory ------------------------------------------------------------- */

static uint32_t image8(vf3_move_env *env, uint32_t address)
{
    const uint32_t offset = (address & 0x1FFFFFFFu) - IMAGE_BASE;
    if (offset >= env->image_size) {
        ++env->errors;
        return 0;
    }
    return env->image[offset];
}

static uint32_t image16(vf3_move_env *env, uint32_t address)
{
    const uint32_t low = image8(env, address);
    return low | image8(env, address + 1u) << 8;
}

static uint32_t image32(vf3_move_env *env, uint32_t address)
{
    const uint32_t low = image16(env, address);
    return low | image16(env, address + 2u) << 16;
}

static uint32_t record_get(vf3_move_env *env, const uint8_t *record,
                           uint32_t offset, unsigned bytes)
{
    uint32_t value = 0;
    if (offset > VF3_MOVE_ACTOR_SIZE - bytes) {
        ++env->errors;
        return 0;
    }
    for (unsigned i = 0; i < bytes; ++i) value |= (uint32_t)record[offset + i] << (8u * i);
    return value;
}

static void record_put(vf3_move_env *env, uint32_t offset, uint32_t value,
                       unsigned bytes)
{
    if (offset > VF3_MOVE_ACTOR_SIZE - bytes) {
        ++env->errors;
        return;
    }
    for (unsigned i = 0; i < bytes; ++i) env->self[offset + i] = (uint8_t)(value >> (8u * i));
}

#define SELF8(off) record_get(env, env->self, (off), 1u)
#define SELF16(off) record_get(env, env->self, (off), 2u)
#define SELF32(off) record_get(env, env->self, (off), 4u)
#define OTHER8(off) record_get(env, env->other, (off), 1u)
#define OTHER16(off) record_get(env, env->other, (off), 2u)
#define OTHER32(off) record_get(env, env->other, (off), 4u)
#define PUT8(off, v) record_put(env, (off), (v), 1u)
#define PUT16(off, v) record_put(env, (off), (v), 2u)
#define PUT32(off, v) record_put(env, (off), (v), 4u)

/* ---- small arithmetic --------------------------------------------------- */

static float as_float(uint32_t bits)
{
    float value;
    memcpy(&value, &bits, sizeof value);
    return value;
}

/* The guest subtracts rounding toward zero (FPSCR.RM = 1) and writes a
 * denormal result as zero (FPSCR.DN).  Its comparisons read the numbers as
 * they are. */
static float subtract_to_zero(float a, float b)
{
    const int mode = fegetround();
    volatile float x = a, y = b, difference;
    fesetround(FE_TOWARDZERO);
    difference = x - y;
    fesetround(mode);
    const float rounded = difference;
    uint32_t bits;
    memcpy(&bits, &rounded, sizeof bits);
    if (!(bits & 0x7F800000u)) bits &= 0x80000000u;
    return as_float(bits);
}

/* The guest's logical shift by a signed count. */
static uint32_t shld(uint32_t value, int32_t by)
{
    if (by >= 0) return value << (by & 31);
    if (!(by & 31)) return 0;
    return value >> ((~by & 31) + 1);
}

/* Bit n counted from the top, the way the program's one-byte bit numbers are. */
static uint32_t top_bit(uint32_t n)
{
    return shld(0x80000000u, -(int32_t)n);
}

/* A direction named by bit number; 23 is forward and 22 is back. */
static uint32_t direction(const vf3_move_input *input, uint32_t number)
{
    if (number == 23u) return input->forward;
    if (number == 22u) return input->back;
    return 1u << (number & 31u);
}

/* A direction set with forward (0x100) and back (0x200) filled in. */
static uint32_t directions(const vf3_move_input *input, uint32_t mask)
{
    uint32_t value = mask & 0xFFu;
    if (mask & 0x100u) value |= input->forward;
    if (mask & 0x200u) value |= input->back;
    return value;
}

/* 0x8C0AE0A4: offset of the first record of a kind in a motion's entry. */
static int motion_record(vf3_move_env *env, uint32_t id, uint32_t kind, size_t *at)
{
    id &= 0x1FFFu;
    if (!id || id >= 0x0B90u || 4u * (size_t)id > env->motion_size) return 0;
    const uint8_t *entry = env->motion + 4u * (id - 1u);
    size_t offset = 12u + ((uint32_t)entry[0] | (uint32_t)entry[1] << 8 |
                           (uint32_t)entry[2] << 16 | (uint32_t)entry[3] << 24);
    for (;;) {
        if (offset >= env->motion_size) {
            ++env->errors;
            return 0;
        }
        const uint32_t type = env->motion[offset];
        if (type == kind) {
            *at = offset;
            return 1;
        }
        if (type == 0u || type == 8u || type > 22u) return 0;
        const uint32_t size = image8(env, KIND_SIZES + type);
        if (!size) {
            ++env->errors;
            return 0;
        }
        offset += size;
    }
}

/* Commands 0x33 and 0x52: the motion asked for has an entry of kind 3 whose
 * half at +5 is not above the fighter's +0x64. */
static int can_start(vf3_move_env *env, uint32_t request)
{
    size_t at;
    if (!motion_record(env, request, 3u, &at)) return 0;
    if (at + 7u > env->motion_size) {
        ++env->errors;
        return 0;
    }
    const uint32_t needed = env->motion[at + 5u] | (uint32_t)env->motion[at + 6u] << 8;
    return !(needed > SELF16(0x64u));
}

/* ---- backtracking and the history --------------------------------------- */

static void save(const machine *m, uint32_t *frame)
{
    frame[F_EDGE] = m->edge;
    frame[F_HELD] = m->held;
    frame[F_PREVIOUS] = m->previous;
    frame[F_INDEX] = m->index;
    frame[F_WANTED] = m->wanted;
    frame[F_REPEATS] = (uint32_t)m->repeats;
    frame[F_REACH] = (uint32_t)m->reach;
}

static uint32_t restore(machine *m, const uint32_t *frame)
{
    if (!(frame[F_REACH] >> 16)) {
        m->edge = frame[F_EDGE];
        m->held = frame[F_HELD];
        m->previous = frame[F_PREVIOUS];
        m->index = frame[F_INDEX];
        m->wanted = frame[F_WANTED];
        m->repeats = (int32_t)frame[F_REPEATS];
        m->reach = (int32_t)frame[F_REACH];
    }
    return frame[F_ALTERNATIVE];
}

/* 0x8C07A5CC: look one history entry further back. */
static int step_back(machine *m)
{
    vf3_move_env *env = m->env;
    if (--m->reach < 0) return 0;
    const uint32_t end = env->history_end;
    if (m->index == end) return 0;
    m->index = (m->index - 1u) & 63u;
    m->held = SELF8(VF3_MOVE_HISTORY + 4u * m->index) & 0xF0u;
    uint32_t edge = SELF8(VF3_MOVE_HISTORY + 4u * m->index + 2u);
    if (env->game_flags & 0x0F000000u) {
        m->held &= 0x10u;
        edge &= 0x10u;
    }
    const uint32_t start = SELF8(0x1BB6u);
    if ((start <= m->index) + (start >= end) - !(end > m->index)) {
        m->edge = edge & 0xF0u;
        return 1;
    }
    m->edge = env->edge_mask & edge;
    return (edge & env->edge_test) == m->edge;
}

/* 0x8C07A51A: the entry does not match.  Non-zero: try the one before. */
static int may_step(machine *m)
{
    const uint32_t both = m->held & m->wanted;
    if (!m->wanted) return m->previous == m->held;
    if (m->wanted == m->previous) {
        if (m->repeats-- <= 0 || both != m->held) return 0;
        m->wanted = m->previous = m->held;
        return 1;
    }
    if (m->held == m->previous) return 1;
    if (!m->held) {
        m->previous = m->held;
        return 1;
    }
    if (both != m->held) return 0;
    m->wanted = m->held;
    --m->repeats;
    m->previous = m->held;
    return 1;
}

/* A direction command matched: the next ones compare with this entry, and what
 * a hold command was collecting is dropped. */
static void accept(machine *m)
{
    m->previous = m->held;
    m->wanted = 0;
    m->repeats = 0;
}

/* ---- the interpreter ---------------------------------------------------- */

#define REQUIRE(condition) do { if (!(condition)) goto fail; } while (0)

int vf3_move_script_run(vf3_move_env *env, uint32_t program,
                        const vf3_move_input *input, uint32_t *marks,
                        int32_t *result)
{
    machine m;
    uint32_t p = program;

    memset(&m, 0, sizeof m);
    m.env = env;
    m.input = input;
    m.value = input->value;
    m.held = input->held & 0xF0u;
    m.edge = input->edge & 0xF0u;
    m.index = (SELF8(VF3_MOVE_LATEST) - 1u) & 63u;
    m.reach = (int32_t)((m.index - SELF8(0x1BB6u)) & 63u);
    m.previous = m.held;

    for (unsigned steps = 0; steps < STEP_LIMIT; ++steps) {
        const uint32_t command = image8(env, p);
        switch (command) {
        case 0x00: /* end: nothing */
            *result = 0;
            return 0;
        case 0x01: /* end: stop looking */
            *result = -1;
            return 0;
        case 0x02: /* request a motion */
            PUT32(VF3_MOVE_REQUEST, image32(env, p + 1u));
            PUT16(VF3_MOVE_COUNTDOWN, 0u);
            goto request;
        case 0x03: /* request, keeping the entry of the last request */
            PUT32(VF3_MOVE_REQUEST, image32(env, p + 1u));
            goto matched;

        /* ---- directions ------------------------------------------------- */
        case 0x04: { /* these directions exactly */
            const uint32_t wanted = directions(input, image16(env, p + 1u));
            if (m.held == wanted) {
                accept(&m);
                p += 3u;
                continue;
            }
            if (m.previous == m.held) goto back;
            goto mismatch;
        }
        case 0x05: /* allow these for some entries */
            m.wanted = directions(input, image16(env, p + 1u));
            m.repeats = (int32_t)image8(env, p + 3u);
            p += 4u;
            if (m.previous != m.held) REQUIRE(!(~m.wanted & m.held));
            continue;
        case 0x06: /* one direction down */
        case 0x07: { /* one direction up */
            const uint32_t mask = direction(input, image8(env, p + 1u));
            if (((m.held & mask) != 0u) == (command == 0x06u)) {
                accept(&m);
                p += 2u;
                continue;
            }
            if (m.previous == m.held) goto back;
            goto mismatch;
        }
        case 0x08: { /* newly pressed, exactly these */
            const uint32_t wanted = directions(input, image16(env, p + 1u));
            if (!m.edge) goto back;
            REQUIRE(m.edge == wanted && m.held == wanted);
            accept(&m);
            p += 3u;
            continue;
        }
        case 0x09: /* one direction newly pressed */
            if (!(m.edge & direction(input, image8(env, p + 1u)))) goto back;
            accept(&m);
            p += 2u;
            continue;
        case 0x0A: /* limit how far back to look */
            m.reach = (int32_t)image8(env, p + 1u);
            p += 2u;
            continue;

        /* ---- control flow ----------------------------------------------- */
        case 0x0B: /* save an alternative with the whole state */
            if (m.depth >= BACKTRACK_DEPTH) goto overflow;
            ++m.depth;
            save(&m, m.stack[m.depth]);
            m.stack[m.depth][F_ALTERNATIVE] = image32(env, p + 1u);
            p += 5u;
            continue;
        case 0x0C: /* refresh the saved state */
            save(&m, m.stack[m.depth]);
            p += 1u;
            continue;
        case 0x0D: /* save an alternative that keeps the state reached */
            if (m.depth >= BACKTRACK_DEPTH) goto overflow;
            ++m.depth;
            m.stack[m.depth][F_ALTERNATIVE] = image32(env, p + 1u);
            m.stack[m.depth][F_REACH] = (m.stack[m.depth][F_REACH] & 0xFFFFu) | 0x10000u;
            p += 5u;
            continue;
        case 0x0E: /* set the program to come back to */
            PUT32(VF3_MOVE_RESUME, image32(env, p + 1u));
            p += 5u;
            continue;
        case 0x0F: /* wait for a frame of the motion */
        case 0x10: { /* the same, with another way on after it */
            const uint32_t limit = SELF16(image16(env, p + 1u)) + image16(env, p + 3u);
            const uint32_t frame = SELF16(VF3_MOVE_FRAME) + 1u;
            if (command == 0x0Fu) {
                p += 5u;
                if (frame >= limit) continue;
            } else {
                const uint32_t late = image32(env, p + 5u);
                p += 9u;
                if (frame == limit) continue;
                if (frame > limit) {
                    p = late;
                    continue;
                }
            }
            PUT16(VF3_MOVE_COUNTDOWN, limit);
            PUT32(VF3_MOVE_RESUME, p);
            goto request;
        }
        case 0x11:
            PUT32(VF3_MOVE_RESUME, p);
            PUT16(VF3_MOVE_COUNTDOWN, 0x7FFFu);
            p += 1u;
            continue;
        case 0x12:
            PUT16(VF3_MOVE_COUNTDOWN, 0u);
            PUT32(VF3_MOVE_RESUME, 0u);
            p += 1u;
            continue;
        case 0x13:
            PUT32(VF3_MOVE_PENDING, 0u);
            p += 1u;
            continue;
        case 0x14: /* jump */
            p = image32(env, p + 1u);
            continue;

        /* ---- the accumulator -------------------------------------------- */
        case 0x15:
            REQUIRE(m.value == image16(env, p + 1u) && !env->value_locked);
            p += 3u;
            continue;
        case 0x16: /* jump if equal */
            if (m.value == image16(env, p + 1u)) {
                p = image32(env, p + 3u);
                continue;
            }
            REQUIRE(!env->value_locked);
            p += 7u;
            continue;
        case 0x17:
            REQUIRE(m.value >= image16(env, p + 1u) && !env->value_locked);
            p += 3u;
            continue;
        case 0x18:
            REQUIRE(!(m.value > image16(env, p + 1u)) && !env->value_locked);
            p += 3u;
            continue;
        case 0x19: m.value = SELF32(image16(env, p + 1u)); p += 3u; continue;
        case 0x1A: m.value = SELF16(image16(env, p + 1u)); p += 3u; continue;
        case 0x1B: m.value = SELF8(image16(env, p + 1u)); p += 3u; continue;
        case 0x1C: PUT32(image16(env, p + 1u), m.value); p += 3u; continue;
        case 0x1D: PUT16(image16(env, p + 1u), m.value); p += 3u; continue;
        case 0x1E: PUT8(image16(env, p + 1u), m.value); p += 3u; continue;
        case 0x1F: m.value = image16(env, p + 1u); p += 3u; continue;
        case 0x20: m.value += image16(env, p + 1u); p += 3u; continue;
        case 0x21: { /* branch on the direction held one entry earlier */
            const uint32_t held = SELF8(VF3_MOVE_HISTORY + 4u * m.index + 1u);
            if (held & input->forward) p = image32(env, p + 1u);
            else if (held & input->back) p = image32(env, p + 5u);
            else p = image32(env, p + 9u);
            continue;
        }
        case 0x22: /* move the end of the history */
            env->history_end = (uint8_t)SELF8(image8(env, p + 1u) ? VF3_MOVE_HELD_SINCE
                                                                  : VF3_MOVE_SINCE);
            p += 2u;
            continue;
        case 0x23: { /* leave a program for later */
            const uint32_t selector = image16(env, p + 1u);
            const uint32_t half = image16(env, p + 3u);
            const uint32_t address = image32(env, p + 5u);
            if (selector) {
                PUT16(0x1BA2u, selector);
                PUT16(0x1BA6u, half);
                PUT32(0x1BACu, address);
            } else {
                PUT16(0x1BA0u, half);
                PUT32(VF3_MOVE_PENDING, address);
            }
            p += 9u;
            continue;
        }

        /* ---- tests on the caller's words and the two fighters ------------ */
        case 0x24: REQUIRE(input->allowed & top_bit(image8(env, p + 1u))); p += 2u; continue;
        case 0x25: REQUIRE(!(input->allowed & top_bit(image8(env, p + 1u)))); p += 2u; continue;
        case 0x26: REQUIRE(input->flags & top_bit(image8(env, p + 1u))); p += 2u; continue;
        case 0x27: REQUIRE(!(input->flags & top_bit(image8(env, p + 1u)))); p += 2u; continue;
        case 0x28: REQUIRE(input->state & top_bit(image8(env, p + 1u))); p += 2u; continue;
        case 0x29: REQUIRE(!(input->state & top_bit(image8(env, p + 1u)))); p += 2u; continue;
        case 0x2A: REQUIRE(OTHER32(0x48u) & top_bit(image8(env, p + 1u))); p += 2u; continue;
        case 0x2B: REQUIRE(!(OTHER32(0x48u) & top_bit(image8(env, p + 1u)))); p += 2u; continue;
        case 0x2C: REQUIRE(SELF32(0x13B8u) & top_bit(image8(env, p + 1u))); p += 2u; continue;
        case 0x2D: REQUIRE(image16(env, p + 1u) == SELF8(0x13B8u)); p += 3u; continue;
        case 0x2E: REQUIRE(SELF32(0x38u) & top_bit(image8(env, p + 1u))); p += 2u; continue;
        case 0x2F: { /* the motion's frame is not past a field plus a margin */
            const uint32_t limit = SELF16(image16(env, p + 1u)) + image8(env, p + 3u);
            REQUIRE(SELF16(VF3_MOVE_FRAME) + 1u <= limit);
            p += 4u;
            continue;
        }
        case 0x30: /* distance at least, compared as integers */
            REQUIRE((int32_t)SELF32(0x5Cu) >= (int32_t)image32(env, p + 1u));
            p += 5u;
            continue;
        case 0x31: /* distance at most */
            REQUIRE(!(as_float(SELF32(0x5Cu)) > as_float(image32(env, p + 1u))));
            p += 5u;
            continue;
        case 0x32: /* mark */
            *marks |= top_bit(image8(env, p + 1u));
            p += 2u;
            continue;
        case 0x33: { /* request a motion if the fighter may start it */
            REQUIRE(input->state & 0x08000000u);
            const uint32_t request = image32(env, p + 1u);
            REQUIRE(can_start(env, request));
            PUT32(VF3_MOVE_REQUEST, request);
            PUT16(VF3_MOVE_COUNTDOWN, 0u);
            goto request;
        }
        case 0x34:
            REQUIRE(!SELF8(0x23A5u) && !(input->state & 0x80000000u) &&
                    !(input->flags & 0x40000000u) && !(OTHER32(0x48u) & 0x988A0100u));
            p += 1u;
            continue;
        case 0x35: REQUIRE(SELF32(0x1A7Cu) & top_bit(image8(env, p + 1u))); p += 2u; continue;
        case 0x36: REQUIRE(!(SELF32(0x1A7Cu) & top_bit(image8(env, p + 1u)))); p += 2u; continue;
        case 0x37: PUT32(0x1A7Cu, SELF32(0x1A7Cu) | 0x80000000u); p += 1u; continue;
        case 0x38: /* request the motion the opponent's record names */
            PUT32(VF3_MOVE_REQUEST, 0x17004000u | OTHER16(VF3_MOVE_OTHER_ID));
            PUT16(VF3_MOVE_COUNTDOWN, 0u);
            goto request;
        case 0x39: REQUIRE(SELF8(0x201Cu) >= image8(env, p + 1u)); p += 2u; continue;
        case 0x3A: /* jump if a bit of the accumulator is set */
            p = m.value & top_bit(image8(env, p + 1u)) ? image32(env, p + 2u) : p + 6u;
            continue;
        case 0x3B:
            p = !(m.value & top_bit(image8(env, p + 1u))) ? image32(env, p + 2u) : p + 6u;
            continue;
        case 0x3C:
            p = m.value & image32(env, p + 1u) ? image32(env, p + 5u) : p + 9u;
            continue;
        case 0x3D:
            p = !(m.value & image32(env, p + 1u)) ? image32(env, p + 5u) : p + 9u;
            continue;
        case 0x3E: REQUIRE(image8(env, p + 1u) == OTHER8(VF3_MOVE_CHARACTER)); p += 2u; continue;
        case 0x3F: REQUIRE(image8(env, p + 1u) != OTHER8(VF3_MOVE_CHARACTER)); p += 2u; continue;

        /* ---- walls ------------------------------------------------------ */
        case 0x40: { /* which way the fighter faces the wall */
            REQUIRE((SELF16(0x1890u) & 0x10u) && env->wall_angle);
            const uint32_t angle = env->wall_angle(env->user, env->self);
            const int beside = angle == WALL_SIDE_LEFT || angle == WALL_SIDE_RIGHT;
            const int special = image16(env, p + 5u) == 0x140Cu;
            const uint32_t turn = beside == special ? 0x2000u : 0xFFFFA000u;
            const uint32_t difference = (uint32_t)(int16_t)SELF16(0x1Eu) - angle;
            REQUIRE(!(((difference + turn) & 0xFFFFu) > 0x4000u));
            p += 7u;
            continue;
        }
        case 0x41: /* no program uses it */
            REQUIRE(!(as_float(image32(env, p + 5u)) >
                      as_float(SELF32(image16(env, p + 5u)))));
            p += 7u;
            continue;
        case 0x42: { /* which way the opponent faces the wall */
            REQUIRE(env->wall_angle != NULL);
            const uint32_t angle = env->wall_angle(env->user, env->self);
            const uint32_t difference = (uint32_t)(int16_t)OTHER16(0x1494u) - angle;
            const int beside = angle == WALL_SIDE_LEFT || angle == WALL_SIDE_RIGHT;
            const int special = image16(env, p + 5u) == 0x140Cu;
            if (beside == special) {
                REQUIRE(OTHER8(0x1890u) & 0x10u);
                REQUIRE(!(((difference + 0x2000u) & 0xFFFFu) > 0x4000u));
            } else {
                REQUIRE(SELF8(0x1890u) & 0x10u);
                REQUIRE(!(((difference + 0xFFFFA000u) & 0xFFFFu) > 0x4000u));
            }
            p += 7u;
            continue;
        }
        case 0x43: /* no program uses it */
            REQUIRE(!(as_float(image32(env, p + 1u)) >
                      as_float(OTHER32(image16(env, p + 5u)))));
            p += 7u;
            continue;

        /* ---- the stage and more fighter tests ---------------------------- */
        case 0x44: REQUIRE(env->stage_flags & 14u); p += 1u; continue;
        case 0x45:
            REQUIRE(env->stage_flags &
                    top_bit(SELF8(0x158Cu + image8(env, p + 1u)) + 24u));
            p += 2u;
            continue;
        case 0x46: p += 2u; continue;
        case 0x47: m.value = OTHER32(image16(env, p + 1u)); p += 3u; continue;
        case 0x48: REQUIRE(SELF32(0x4Cu) & top_bit(image8(env, p + 1u))); p += 2u; continue;
        case 0x49: REQUIRE(!(SELF32(0x4Cu) & top_bit(image8(env, p + 1u)))); p += 2u; continue;
        case 0x4A: REQUIRE(OTHER32(0x4Cu) & top_bit(image8(env, p + 1u))); p += 2u; continue;
        case 0x4B: REQUIRE(!(OTHER32(0x4Cu) & top_bit(image8(env, p + 1u)))); p += 2u; continue;
        case 0x4C: { /* no program uses it */
            const float gap = subtract_to_zero(as_float(OTHER32(0x434u)),
                                               as_float(SELF32(0x434u)));
            REQUIRE(!(as_float(image32(env, p + 1u)) > gap));
            p += 5u;
            continue;
        }
        case 0x4D:
            PUT32(image8(env, p + 5u) ? 0x1BD4u : 0x1BD0u, image32(env, p + 1u));
            p += 6u;
            continue;
        case 0x4E: /* request if the opponent is one of these characters */
            if (top_bit(OTHER8(VF3_MOVE_CHARACTER)) & image32(env, p + 1u)) {
                PUT32(VF3_MOVE_REQUEST, image32(env, p + 5u));
                PUT16(VF3_MOVE_COUNTDOWN, 0u);
                goto request;
            }
            p += 9u;
            continue;
        case 0x4F:
            REQUIRE(image16(env, p + 1u) == (uint32_t)(int16_t)SELF16(0x2246u));
            p += 3u;
            continue;
        case 0x50: REQUIRE(OTHER8(0x1A22u) < SELF16(0x46u)); p += 1u; continue;
        case 0x51: REQUIRE(!(SELF8(0x23A5u) > image8(env, p + 1u))); p += 2u; continue;
        case 0x52: /* as 0x33, without the request */
            REQUIRE(input->state & 0x08000000u);
            REQUIRE(can_start(env, image32(env, p + 1u)));
            p += 5u;
            continue;
        case 0x53: /* request if the fighter is one of these characters */
            if (top_bit(SELF8(VF3_MOVE_CHARACTER)) & image32(env, p + 1u)) {
                PUT32(VF3_MOVE_REQUEST, image32(env, p + 5u));
                PUT16(VF3_MOVE_COUNTDOWN, 0u);
                goto request;
            }
            p += 9u;
            continue;
        case 0x54: { /* the round clock */
            const uint32_t length = image32(env, ROUND_TABLE + 4u * env->course) << 6;
            REQUIRE((int32_t)image16(env, p + 1u) >= (int32_t)(length - env->clock));
            p += 3u;
            continue;
        }
        case 0x55:
            if (!SELF8(0x23A5u)) {
                p += 1u;
                continue;
            }
            PUT16(VF3_MOVE_COUNTDOWN, 0x7FFEu);
            PUT32(VF3_MOVE_RESUME, p + 1u);
            goto request;
        case 0x56:
            REQUIRE(image16(env, p + 1u) == (uint32_t)(int16_t)SELF16(0x235Cu));
            p += 3u;
            continue;
        default:
            return 0;
        }

    mismatch:
        if (!may_step(&m)) goto fail;
    back:
        if (!step_back(&m)) goto fail;
        continue;
    fail:
        if (!m.depth) {
            *result = 0;
            return 0;
        }
        p = restore(&m, m.stack[m.depth]);
        --m.depth;
    }

overflow:
    ++env->errors;
    return 0;

request:
    PUT8(VF3_MOVE_SINCE, SELF8(VF3_MOVE_LATEST));
matched:;
    const uint32_t latest = SELF8(VF3_MOVE_LATEST);
    PUT8(VF3_MOVE_HELD_SINCE, latest);
    PUT8(VF3_MOVE_MATCHED, latest);
    PUT32(VF3_MOVE_MARKS, *marks);
    return 1;
}

int vf3_move_script_held(vf3_move_env *env, uint32_t program,
                         const vf3_move_input *input, uint32_t *marks,
                         int32_t *result)
{
    env->history_end = (uint8_t)SELF8(VF3_MOVE_HELD_SINCE);
    env->edge_mask = 0xF4u;
    env->edge_test = 0xFFu;
    return vf3_move_script_run(env, program, input, marks, result);
}

int vf3_move_script_next(vf3_move_env *env, uint32_t program,
                         const vf3_move_input *input, uint32_t *marks,
                         int32_t *result)
{
    env->history_end = (uint8_t)SELF8(VF3_MOVE_SINCE);
    return vf3_move_script_run(env, program, input, marks, result);
}

int vf3_move_script_fresh(vf3_move_env *env, uint32_t program,
                          const vf3_move_input *input, uint32_t *marks,
                          int32_t *result)
{
    PUT32(VF3_MOVE_RESUME, 0u);
    return vf3_move_script_next(env, program, input, marks, result);
}

int vf3_move_script_resume(vf3_move_env *env, uint32_t program,
                           const vf3_move_input *input, uint32_t *marks,
                           int32_t *result)
{
    env->edge_mask = 0xF4u;
    env->edge_test = 0xFFu;
    const uint32_t pending = SELF32(VF3_MOVE_PENDING);
    if (pending) {
        const int asked = vf3_move_script_next(env, pending, input, marks, result);
        if (asked || !program) return asked;
    }
    return vf3_move_script_fresh(env, program, input, marks, result);
}
