#include "move_list.h"

#include <stdlib.h>
#include <string.h>

#define PROGRAM_BASE 0x0C010000u
#define SCRIPTS 0x0C0F3A88u       /* the root script by fighter */
#define DATA_SIZES 0x0C10F658u    /* sizes of the motion data's commands */

enum { MAX_TESTS = 24, MAX_EXCLUDED = 24, SEEN_SIZE = 1 << 20, FIGHTERS = 13 };

/* What an instruction does to the walk, and its length; the 32-bit targets
 * sit at the end.  tools/move_opcodes.py measured them in the original. */
typedef enum { TEST, STOP, PUSH, FOLLOW_UP, BRANCH, JUMP, REQUEST, MAYBE } flow;
typedef struct { uint8_t flow, length; } instruction;

static const instruction instructions[0x57] = {
    [0x00] = {STOP, 1}, [0x01] = {STOP, 1}, [0x02] = {REQUEST, 5}, [0x03] = {REQUEST, 5},
    [0x04] = {TEST, 3}, [0x05] = {TEST, 4}, [0x06] = {TEST, 2}, [0x07] = {TEST, 2},
    [0x08] = {TEST, 3}, [0x09] = {TEST, 2}, [0x0A] = {TEST, 2}, [0x0B] = {PUSH, 5},
    [0x0C] = {TEST, 1}, [0x0D] = {PUSH, 5}, [0x0E] = {FOLLOW_UP, 5}, [0x0F] = {TEST, 5},
    [0x10] = {JUMP, 9}, [0x11] = {TEST, 1}, [0x12] = {TEST, 1}, [0x13] = {TEST, 1},
    [0x14] = {JUMP, 5}, [0x15] = {TEST, 3}, [0x16] = {BRANCH, 7}, [0x17] = {TEST, 3},
    [0x18] = {TEST, 3}, [0x19] = {TEST, 3}, [0x1A] = {TEST, 3}, [0x1B] = {TEST, 3},
    [0x1C] = {TEST, 3}, [0x1D] = {TEST, 3}, [0x1E] = {TEST, 3}, [0x1F] = {TEST, 3},
    [0x20] = {TEST, 3}, [0x21] = {JUMP, 13}, [0x22] = {TEST, 2}, [0x23] = {TEST, 9},
    [0x24] = {TEST, 2}, [0x25] = {TEST, 2}, [0x26] = {TEST, 2}, [0x27] = {TEST, 2},
    [0x28] = {TEST, 2}, [0x29] = {TEST, 2}, [0x2A] = {TEST, 2}, [0x2B] = {TEST, 2},
    [0x2C] = {TEST, 2}, [0x2D] = {TEST, 3}, [0x2E] = {TEST, 2}, [0x2F] = {TEST, 4},
    [0x30] = {TEST, 5}, [0x31] = {TEST, 5}, [0x32] = {TEST, 2}, [0x33] = {REQUEST, 5},
    [0x34] = {TEST, 1}, [0x35] = {TEST, 2}, [0x36] = {TEST, 2}, [0x37] = {TEST, 1},
    [0x38] = {REQUEST, 1}, [0x39] = {TEST, 2}, [0x3A] = {BRANCH, 6}, [0x3B] = {BRANCH, 6},
    [0x3C] = {BRANCH, 9}, [0x3D] = {BRANCH, 9}, [0x3E] = {TEST, 2}, [0x3F] = {TEST, 2},
    [0x40] = {TEST, 7}, [0x41] = {TEST, 7}, [0x42] = {TEST, 7}, [0x43] = {TEST, 7},
    [0x44] = {TEST, 1}, [0x45] = {TEST, 2}, [0x46] = {TEST, 2}, [0x47] = {TEST, 3},
    [0x48] = {TEST, 2}, [0x49] = {TEST, 2}, [0x4A] = {TEST, 2}, [0x4B] = {TEST, 2},
    [0x4C] = {TEST, 5}, [0x4D] = {TEST, 6}, [0x4E] = {MAYBE, 9}, [0x4F] = {TEST, 3},
    [0x50] = {TEST, 1}, [0x51] = {TEST, 2}, [0x52] = {TEST, 5}, [0x53] = {MAYBE, 9},
    [0x54] = {TEST, 3}, [0x55] = {TEST, 1}, [0x56] = {TEST, 3}
};

/* What is known of the value the script compares.  It starts as the buttons;
 * some instructions put another value there, and `pad` keeps the buttons. */
typedef struct {
    int32_t value, pad;          /* -1: not known */
    uint16_t excluded[MAX_EXCLUDED];
    uint8_t excluded_count;
    bool replaced;
} tested;

typedef struct {
    const uint8_t *program, *mothead;
    size_t program_size, mothead_size;
    vf3_move now;                /* the steps on the way here */
    unsigned fighter;
    uint64_t *seen;
    unsigned seen_count;
    /* What is found goes to one of these. */
    vf3_move *moves;
    int count, limit;
    int32_t wanted;              /* one motion, all ways; or -1 */
} walk;

static uint32_t read_bytes(const walk *w, uint32_t address, unsigned count)
{
    uint32_t value = 0;
    if (address < PROGRAM_BASE || (size_t)(address - PROGRAM_BASE) + count > w->program_size)
        return 0;
    for (unsigned i = 0; i < count; ++i)
        value |= (uint32_t)w->program[address - PROGRAM_BASE + i] << (8u * i);
    return value;
}

static uint64_t mix(uint64_t hash, uint64_t value)
{
    hash = (hash ^ value) * 0x9E3779B97F4A7C15u;
    return hash ^ hash >> 29;
}

/* True the first time a state comes up. */
static bool first_visit(walk *w, uint64_t key)
{
    key |= 1u;
    if (w->seen_count >= SEEN_SIZE * 3u / 4u) return false;
    for (uint32_t i = (uint32_t)(key >> 40); ; ++i) {
        uint64_t *slot = &w->seen[i & (SEEN_SIZE - 1u)];
        if (*slot == key) return false;
        if (!*slot) {
            *slot = key;
            ++w->seen_count;
            return true;
        }
    }
}

static uint64_t tested_hash(const tested *t)
{
    uint64_t excluded = 0;
    for (unsigned i = 0; i < t->excluded_count; ++i) excluded += mix(7u, t->excluded[i]);
    return mix(mix(mix(excluded, (uint32_t)t->value), (uint32_t)t->pad), t->replaced);
}

static bool narrow(tested *t, uint16_t value)
{
    if (t->value >= 0) return t->value == value;
    for (unsigned i = 0; i < t->excluded_count; ++i)
        if (t->excluded[i] == value) return false;
    t->value = value;
    t->excluded_count = 0;
    if (!t->replaced) t->pad = value;
    return true;
}

static bool exclude(tested *t, uint16_t value)
{
    if (t->value >= 0) return t->value != value;
    if (t->excluded_count < MAX_EXCLUDED) t->excluded[t->excluded_count++] = value;
    return true;
}

static void replace(tested *t, int32_t value)
{
    t->value = value;
    t->replaced = true;
    t->excluded_count = 0;
}

static uint8_t way_of(uint32_t lever)
{
    return (uint8_t)((lever & 0x10u ? VF3_WAY_DOWN : 0) | (lever & 0x20u ? VF3_WAY_UP : 0) |
                     (lever & 0x100u ? VF3_WAY_FORWARD : 0) | (lever & 0x200u ? VF3_WAY_BACK : 0));
}

static uint8_t way_bit(uint32_t bit)
{
    return bit == 4 ? VF3_WAY_DOWN : bit == 5 ? VF3_WAY_UP :
           bit == 22 ? VF3_WAY_BACK : bit == 23 ? VF3_WAY_FORWARD : 0;
}

/* The scripts test the lever's past from now backwards. */
static void add_way(vf3_move_step *step, uint8_t way)
{
    if (step->way_count == VF3_MOVE_WAYS) {
        step->unknown = true;
        return;
    }
    memmove(step->ways + 1, step->ways, step->way_count);
    step->ways[0] = way;
    ++step->way_count;
}

static void note_test(vf3_move_step *step, uint8_t opcode, uint32_t operand)
{
    float number;
    memcpy(&number, &operand, 4);
    switch (opcode) {
    case 0x04: case 0x08:
        if (operand & ~0x330u) step->unknown = true;
        add_way(step, way_of(operand));
        break;
    case 0x06: case 0x09:
        if (!way_bit(operand)) step->unknown = true;
        add_way(step, way_bit(operand) | VF3_WAY_HELD);
        break;
    case 0x07: step->not_ways |= way_bit(operand); break;
    case 0x26: step->facing |= 0x80000000u >> (operand & 31u); break;
    case 0x27: step->not_facing |= 0x80000000u >> (operand & 31u); break;
    case 0x30: step->farther = number; break;
    case 0x31: step->nearer = number; break;
    case 0x28:
        if (operand == 0x1D) step->running = true;
        else step->unknown = true;
        break;
    case 0x29: if (operand != 0x0B) step->unknown = true; break;
    case 0x2A: step->other_does |= 0x80000000u >> (operand & 31u); break;
    case 0x2C: step->reverses |= 0x80000000u >> (operand & 31u); break;
    case 0x39: step->drinks = (uint8_t)operand; break;
    case 0x40: step->own_wall = true; break;
    case 0x42: step->other_wall = true; break;
    case 0x3E: step->against = 0x80000000u >> (operand & 31u); break;
    case 0x24:
        if (operand == 8u) step->crouching = true;
        else step->unknown = true;
        break;
    /* Settings that cannot fail, and the time windows. */
    case 0x05: case 0x0A: case 0x0C: case 0x0F: case 0x11: case 0x12: case 0x13:
    case 0x1C: case 0x1D: case 0x1E: case 0x22: case 0x23: case 0x2F: case 0x32:
    case 0x37: case 0x46: case 0x47: case 0x4D: case 0x55:
        break;
    default: step->unknown = true;
    }
}

/* The smaller, the plainer. */
static unsigned plainness(const vf3_move *move)
{
    unsigned score = move->steps[0].context ? 100000u : 0;
    score += 10000u * (move->step_count - 1u);
    for (unsigned i = 0; i < move->step_count; ++i) {
        const vf3_move_step *step = &move->steps[i];
        unsigned buttons = 0;
        for (unsigned b = 0; b < 4; ++b) buttons += step->buttons >> b & 1u;
        for (unsigned w = 0; w < step->way_count; ++w)
            score += step->ways[w] & 15u ? 40u : 10u;
        score += 4u * buttons + step->buttons / 4u;
        score += (step->unknown ? 300u : 0) + (step->not_ways ? 2u : 0);
        score += (step->facing & 0x7FFFFFFFu ? 20u : 0) + (step->facing >> 31 ? 20u : 0) + (step->not_facing ? 30u : 0);
        score += (step->against ? 50u : 0) + (step->running ? 200u : 0) + step->drinks;
        score += step->own_wall || step->other_wall ? 200u : 0;
        score += (step->nearer > 0 ? 20u : 0) + (step->farther > 0 ? 20u : 0);
    }
    return score;
}

/* The blows of a throw are timed commands (operation 8) of the motion it puts
 * the other fighter in.  The lengths are fighter_script.c's. */
static uint16_t throw_blows(const walk *w, uint16_t motion)
{
    static const uint8_t lengths[0x2E] = {
        0, 3, 3, 13, 7, 4, 4, 4, 4, 4, 11, 10, 7, 4, 4, 7, 4, 4, 4, 7, 5, 7, 4, 5, 6, 28, 3, 4, 4,
        4, 4, 4, 8, 12, 5, 5, 5, 4, 4, 7, 7, 10, 5, 5, 3, 5
    };
    uint32_t offset;
    unsigned damage = 0;
    const size_t entry = 4u * (size_t)(motion - 1u);
    if (!motion || entry + 4u > w->mothead_size) return 0;
    memcpy(&offset, w->mothead + entry, 4);
    size_t at = (size_t)offset + 12u;
    while (at + 28u < w->mothead_size && w->mothead[at] && w->mothead[at] != 8u) {
        const uint32_t length = w->mothead[at] < 23u ?
            read_bytes(w, DATA_SIZES + w->mothead[at], 1) : 0;
        if (!length) return 0;
        at += length;
    }
    if (at >= w->mothead_size || w->mothead[at] != 8u) return 0;
    for (++at; at + 28u < w->mothead_size; at += lengths[w->mothead[at]]) {
        if (w->mothead[at] >= sizeof lengths || !lengths[w->mothead[at]]) break;
        if (w->mothead[at] == 8u) damage += w->mothead[at + 3u];
    }
    return (uint16_t)damage;
}

/* Frames, damage and whether it throws, from the motion's own commands. */
static void motion_data(const walk *w, vf3_move *move)
{
    uint32_t offset;
    const size_t entry = 4u * (size_t)(move->motion - 1u);
    move->startup = move->active = move->total = move->damage = 0;
    move->throws = false;
    if (!move->motion || entry + 4u > w->mothead_size) return;
    memcpy(&offset, w->mothead + entry, 4);
    for (size_t at = (size_t)offset + 12u; at + 22u < w->mothead_size; ) {
        const uint8_t *data = w->mothead + at;
        const uint32_t length = data[0] < 23u ? read_bytes(w, DATA_SIZES + data[0], 1) : 0;
        if (data[0] == 0 || data[0] == 8 || !length) return;
        if (data[0] == 2 && !move->total) {
            move->startup = (uint16_t)(data[1] | data[2] << 8);
            move->active = (uint16_t)(data[3] | data[4] << 8);
            move->total = (uint16_t)(data[5] | data[6] << 8);
        } else if (data[0] == 4) {
            move->damage = (uint16_t)(move->damage + data[3]);
        } else if (data[0] == 5) {
            /* the other one's motion, then the damage as it ends */
            move->throws = true;
            move->damage = (uint16_t)(move->damage + data[3] +
                                      throw_blows(w, (uint16_t)(data[1] | data[2] << 8)));
        }
        at += length;
    }
}

static bool same_way(const vf3_move *a, const vf3_move *b)
{
    return a->request == b->request && a->step_count == b->step_count &&
           !memcmp(a->steps, b->steps, a->step_count * sizeof a->steps[0]);
}

static void found(walk *w, uint32_t word, int32_t pad)
{
    vf3_move move = w->now;
    move.motion = (uint16_t)word;
    move.request = (uint16_t)(word >> 16);
    if (!move.motion || (w->wanted >= 0 && move.motion != w->wanted)) return;
    vf3_move_step *step = &move.steps[move.step_count - 1u];
    if (pad < 0) step->unknown = true;
    step->buttons = pad < 0 ? 0 : (uint8_t)pad & 15u;
    step->context = pad < 0 ? 0 : (uint8_t)(pad >> 8);
    step->let_go = pad >= 0 && (pad & 0x2Fu) == 0x26u;
    motion_data(w, &move);
    if (w->wanted < 0 && !move.damage && !move.throws) return;
    int i;
    for (i = 0; i < w->count; ++i) {
        if (w->wanted >= 0 ? same_way(&w->moves[i], &move) : w->moves[i].motion == move.motion) {
            if (w->wanted < 0 && plainness(&move) < plainness(&w->moves[i])) w->moves[i] = move;
            return;
        }
    }
    if (w->count < w->limit) w->moves[w->count++] = move;
}

/* The counters of a held fighter depend on the motion it is held in, and
 * Taka-Arashi, too big for the usual ones, has others. */
static bool held_motion(const walk *w, const tested *t, uint16_t motion)
{
    enum { TAKA = 12 };
    const bool usual = motion == 0x37A || motion == 0x3F2 || motion == 0x4D2;
    const bool heavy = motion == 0x5DA || motion == 0x5C9 || motion == 0x5E1;
    if (!t->replaced || !(usual || heavy)) return true;
    return heavy == (w->fighter == TAKA);
}

/* Instruction 33 wants the fighter off the ground, and the scripts are asked
 * about a high jump (context 1) while it still crouches for it.  The game
 * never starts what such a request names. */
static bool too_early(uint8_t opcode, const tested *t)
{
    return opcode == 0x33 && t->pad >= 0 && t->pad >> 8 == 1;
}

/* A way that waits for a frame and then requests cannot fail, so the
 * alternative kept for it is never taken. */
static bool cannot_fail(const walk *w, uint32_t pc)
{
    enum { WAIT = 0x0F, REQUEST_NOW = 0x02 };
    return read_bytes(w, pc, 1) == WAIT &&
           read_bytes(w, pc + instructions[WAIT].length, 1) == REQUEST_NOW;
}

static void visit(walk *w, uint32_t pc, tested code, uint64_t tests, uint64_t before, unsigned depth)
{
    vf3_move *now = &w->now;
    for (; depth < 4000u; ++depth) {
        if (!first_visit(w, mix(mix(mix(pc, tested_hash(&code)), tests), before))) return;
        const uint8_t opcode = (uint8_t)read_bytes(w, pc, 1);
        if (opcode >= sizeof instructions / sizeof instructions[0] || !instructions[opcode].length)
            return;
        const instruction *in = &instructions[opcode];
        const uint32_t next = pc + in->length, last = read_bytes(w, next - 4u, 4);
        const uint32_t operand = read_bytes(w, pc + 1u, in->length - 1u > 4u ? 4u : in->length - 1u);
        vf3_move_step *step = &now->steps[now->step_count - 1u];
        const vf3_move_step saved = *step;
        tested other = code;

        switch ((flow)in->flow) {
        case STOP: return;
        case REQUEST:
            if (in->length == 5 && !too_early(opcode, &code)) found(w, last, code.pad);
            return;
        case MAYBE: /* 4E only against some fighters, 53 only by some */
            if (opcode == 0x4E) step->against = operand;
            if (opcode == 0x4E || operand & 0x80000000u >> w->fighter) found(w, last, code.pad);
            *step = saved;
            pc = next;
            continue;
        case JUMP:
            /* 21 picks one of three at random. */
            for (uint32_t at = opcode == 0x21 ? pc + 1u : next - 4u; at < next - 4u; at += 4u) {
                visit(w, read_bytes(w, at, 4), code, tests, before, depth + 1u);
                *step = saved;
            }
            pc = last;
            continue;
        case PUSH:
            visit(w, next, code, tests, before, depth + 1u);
            *step = saved;
            if (cannot_fail(w, next)) return;
            pc = last;
            continue;
        case FOLLOW_UP:
            if (now->step_count < VF3_MOVE_STEPS && code.pad >= 0) {
                step->buttons = (uint8_t)code.pad & 15u;
                step->context = (uint8_t)(code.pad >> 8);
                step->let_go = (code.pad & 0x2Fu) == 0x26u;
                now->steps[now->step_count++] = (vf3_move_step){0};
                visit(w, last, (tested){ .value = -1, .pad = -1 }, 1u,
                      mix(mix(before, tests), (uint32_t)code.pad), depth + 1u);
                --now->step_count;
                *step = saved;
            }
            pc = next;
            continue;
        case BRANCH:
            if (opcode == 0x16) {
                if (held_motion(w, &code, (uint16_t)operand) && narrow(&other, (uint16_t)operand))
                    visit(w, last, other, tests, before, depth + 1u);
                *step = saved;
                if (!exclude(&code, (uint16_t)operand)) return;
                pc = next;
                continue;
            }
            step->unknown = true;
            visit(w, last, code, mix(tests, pc * 2u + 1u), before, depth + 1u);
            *step = saved;
            step->unknown = true;
            tests = mix(tests, pc * 2u);
            pc = next;
            continue;
        case TEST: break;
        }
        if (opcode == 0x15) {
            if (!narrow(&code, (uint16_t)operand)) return;
        } else if (opcode == 0x19 || opcode == 0x1A || opcode == 0x1B) {
            replace(&code, -1);
        } else if (opcode == 0x1F) {
            replace(&code, (uint16_t)operand);
        } else if (opcode == 0x20) {
            replace(&code, code.value < 0 ? -1 : (code.value + (int32_t)operand) & 0xFFFF);
        } else {
            note_test(step, opcode, operand);
            if (memcmp(&saved, step, sizeof saved)) tests = mix(mix(tests, opcode), operand);
        }
        pc = next;
    }
}

static int by_motion(const void *a, const void *b)
{
    return (int)((const vf3_move *)a)->motion - (int)((const vf3_move *)b)->motion;
}

static int by_plainness(const void *a, const void *b)
{
    const unsigned x = plainness(a), y = plainness(b);
    return x < y ? -1 : x > y;
}

static int list(walk w, unsigned fighter)
{
    /* Shun Di's scripts while drunk. */
    static const uint32_t more_roots[] = { 0x0C03340Du, 0x0C0334A9u };
    enum { SHUN = 8 };
    if (fighter >= FIGHTERS || !w.program || !w.mothead || w.limit < 0 ||
        !read_bytes(&w, SCRIPTS + 4u * fighter, 4))
        return -1;
    w.fighter = fighter;
    w.seen = calloc(SEEN_SIZE, sizeof *w.seen);
    if (!w.seen) return -1;
    for (unsigned i = 0; i < (fighter == SHUN ? 3u : 1u); ++i) {
        w.now = (vf3_move){ .step_count = 1 };
        visit(&w, i ? more_roots[i - 1u] : read_bytes(&w, SCRIPTS + 4u * fighter, 4),
              (tested){ .value = -1, .pad = -1 }, 1u, 1u, 0);
    }
    free(w.seen);
    qsort(w.moves, (size_t)w.count, sizeof *w.moves, w.wanted < 0 ? by_motion : by_plainness);
    return w.count;
}

int vf3_move_list(const void *program, size_t program_size, const void *mothead,
                  size_t mothead_size, unsigned fighter, vf3_move *moves, int limit)
{
    return list((walk){ .program = program, .program_size = program_size, .mothead = mothead,
                        .mothead_size = mothead_size, .moves = moves, .limit = limit,
                        .wanted = -1 }, fighter);
}

int vf3_move_ways(const void *program, size_t program_size, const void *mothead,
                  size_t mothead_size, unsigned fighter, uint16_t motion,
                  vf3_move *moves, int limit)
{
    return list((walk){ .program = program, .program_size = program_size, .mothead = mothead,
                        .mothead_size = mothead_size, .moves = moves, .limit = limit,
                        .wanted = motion }, fighter);
}
