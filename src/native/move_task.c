/* Retail move selection 0x8C076BFA, with its guard inputs 0x8C077E4E, their
 * script call 0x8C078110 and the button chords of 0x8C078044.
 * docs/re/moves.md. */
#include "move_task.h"

#include "game_bytes.h"

#define IMAGE_BASE 0x0C010000u
#define ROOT_SCRIPTS 0x0C0F3A88u /* one per character */
#define SHUN_DOWN 0x0C03340Du    /* Shun's scripts while on the ground */
#define SHUN_SITTING 0x0C0334A9u
#define ROLL_ANGLES 0x0C0F3A68u  /* half per direction */
#define TURN_REQUEST 0x0C102D64u

#define HISTORY_AT(i) (t->self + VF3_MOVE_HISTORY + 4u * (i))

typedef int (*wrapper)(vf3_move_env *, uint32_t, const vf3_move_input *,
                       uint32_t *, int32_t *);

typedef struct {
    vf3_move_env *env;
    uint8_t *self;
    uint32_t flags0;  /* word at +0x00 */
    uint32_t flags72; /* word at +0x48 */
    uint32_t flags50; /* word at +0x50 */
    uint32_t marks;   /* word at +0x1B88, stored back when the frame ends */
    uint32_t program; /* the script chosen for this frame */
    /* the history entry being looked at */
    uint32_t pad, value, released;
    uint32_t back, forward; /* pad bits, by the side the fighter faces */
    int32_t result;
} task;

/* ---- the record --------------------------------------------------------- */

static uint32_t r8(const task *t, uint32_t offset) { return game_get(t->self, offset, 1u); }
static uint32_t r16(const task *t, uint32_t offset)
{
    return game_get(t->self, offset, 2u);
}
static int32_t s16(const task *t, uint32_t offset) { return (int16_t)r16(t, offset); }
static uint32_t r32(const task *t, uint32_t offset)
{
    return game_get(t->self, offset, 4u);
}
static void w8(task *t, uint32_t offset, uint32_t value)
{
    game_put(t->self, offset, value, 1u);
}
static void w16(task *t, uint32_t offset, uint32_t value)
{
    w8(t, offset, value);
    w8(t, offset + 1u, value >> 8);
}
static void w32(task *t, uint32_t offset, uint32_t value)
{
    w16(t, offset, value);
    w16(t, offset + 2u, value >> 16);
}

static uint32_t image32(task *t, uint32_t address)
{
    const uint32_t at = address - IMAGE_BASE;
    if (t->env->image_size < 4u || at > t->env->image_size - 4u) {
        ++t->env->errors;
        return 0;
    }
    uint32_t value = 0;
    for (uint32_t i = 0; i < 4u; ++i) value |= game_program(t->env->image, at + i) << (8u * i);
    return value;
}

/* ---- the endings -------------------------------------------------------- */

static void end_frame(task *t) { w32(t, VF3_MOVE_MARKS, t->marks); }

/* A request made here: the three "since" entries move to the newest one. */
static void end_requested(task *t)
{
    const uint32_t latest = r8(t, VF3_MOVE_LATEST);
    w8(t, VF3_MOVE_SINCE, latest);
    w8(t, VF3_MOVE_HELD_SINCE, latest);
    w8(t, VF3_MOVE_MATCHED, latest);
    end_frame(t);
}

/* As above, and the whole history so far counts as looked at. */
static void end_consumed(task *t)
{
    w8(t, VF3_MOVE_LATEST, r8(t, 0x1B82u));
    end_requested(t);
}

/* ---- scripts ------------------------------------------------------------ */

/* Runs one of the interpreter's wrappers on the chosen script; kind is what
 * the script is asked to look for. */
static int ask(task *t, wrapper run, uint32_t kind)
{
    const vf3_move_input input = {
        .value = kind,
        .allowed = t->flags0,
        .flags = t->flags50,
        .state = t->flags72,
        .back = t->back,
        .forward = t->forward,
        .held = t->pad,
        .edge = t->value
    };
    return run(t->env, t->program, &input, &t->marks, &t->result);
}

/* 0x8C078044: buttons pressed one after the other become one chord.  A press
 * waits one entry (+0x1BB0 counts, +0x1BB2 keeps its bits); slot 0 is this
 * frame's look, slot 1 the history replay's. */
static uint32_t chord(task *t, unsigned slot, uint32_t value)
{
    const uint32_t waiting = r8(t, 0x1BB0u + slot);
    uint32_t buttons = value & 15u;

    if (!waiting) {
        if (buttons && buttons != 15u) {
            w8(t, 0x1BB0u + slot, 1u);
            w8(t, 0x1BB2u + slot, buttons);
            value &= ~15u;
        }
        const uint32_t latest = r8(t, VF3_MOVE_LATEST);
        w8(t, 0x1BB4u + slot, latest);
        w8(t, 0x1BB6u, latest);
        return value;
    }

    const uint32_t held = r8(t, 0x1BB2u + slot);
    if (!(t->marks & 0x40000000u) && held == 4u && !(t->pad & 4u) && buttons == 1u) {
        const uint32_t latest = r8(t, VF3_MOVE_LATEST);
        w8(t, 0x1BB4u + slot, latest);
        w8(t, 0x1BB6u, latest);
        w8(t, 0x1BB0u + slot, 0u);
        return value;
    }
    if (held == 6u && (t->pad & 15u) == 2u) value |= 0x100u;
    buttons |= held;
    if (buttons == 15u || waiting == 1u) {
        w8(t, 0x1BB0u + slot, 0u);
        return value | buttons;
    }
    w8(t, 0x1BB0u + slot, waiting - 1u);
    w8(t, 0x1BB2u + slot, buttons);
    return value & ~15u;
}

/* ---- which script ------------------------------------------------------- */

static uint32_t own_script(task *t, uint32_t character)
{
    const uint32_t state = t->flags72;
    w32(t, VF3_MOVE_RESUME, 0u);
    if (character == 8u && !(state & 0x88080000u)) {
        if (state & 0x40u) return SHUN_DOWN;
        if (state & 0x20u) return SHUN_SITTING;
    }
    return image32(t, ROOT_SCRIPTS + 4u * character);
}

/* Keep waiting on the resume point only while its countdown runs. */
static uint32_t counted(task *t, uint32_t character)
{
    const uint32_t resume = r32(t, VF3_MOVE_RESUME);
    if (resume && r16(t, VF3_MOVE_COUNTDOWN)) return resume;
    return own_script(t, character);
}

static uint32_t resumed(task *t, uint32_t character)
{
    t->marks |= 0x40000000u;
    if (r32(t, 0x4Cu) & 0x00300000u) return counted(t, character);
    return r32(t, VF3_MOVE_RESUME);
}

static uint32_t choose_script(task *t, uint32_t character)
{
    const uint32_t state = t->flags72;

    if (t->flags0 & 0x08000000u) {
        w32(t, VF3_MOVE_RESUME, 0u);
        w16(t, VF3_MOVE_COUNTDOWN, 0u);
        t->marks |= 0x40000000u;
        return own_script(t, character);
    }
    if (s16(t, 0x208Au) > 0 && (state & 0x00080000u)) {
        if (state & 0x00800000u) return resumed(t, character);
        if (((t->flags0 << 13 | state) & 0x80000000u) &&
            (!r16(t, 0x64u) || !(r32(t, 0x38u) & 0x00040000u)))
            return resumed(t, character);
        if (!(r32(t, 0x4Cu) & 0x800u) && !r32(t, VF3_MOVE_RESUME))
            return own_script(t, character);
        return resumed(t, character);
    }
    if (!(state & 0x80000000u)) return counted(t, character);
    if (!(state & 0x08002000u)) {
        if (!(state & 0x20000000u)) return resumed(t, character);
        if (s16(t, 0x208Au) > 0) return counted(t, character);
    }
    if (r32(t, 0x1BD0u) || r32(t, 0x1BD4u)) return resumed(t, character);
    if (r32(t, 0x4Cu) & 0x2000u) return counted(t, character);
    if (r32(t, 0x4Cu) & 0x400u) return own_script(t, character);
    return resumed(t, character);
}

/* ---- the history -------------------------------------------------------- */

/* Outside a fight only the direction "down" is kept. */
static void mask_locked(task *t)
{
    if (t->env->game_flags & 0x0F000000u) {
        t->pad &= 0x10u;
        t->value &= 0x10u;
        t->released &= 0x10u;
    }
}

/* Appends this frame to the ring: the pad, the pad with the last directions
 * carried over, what is newly pressed and what was let go. */
static void record_pad(task *t, uint32_t pad)
{
    const uint32_t newest = r8(t, 0x1B82u);
    const uint8_t *previous = HISTORY_AT((newest - 1u) & 63u);
    const uint32_t before = previous[0], carried = previous[1];
    uint8_t *entry = HISTORY_AT(newest & 63u);
    uint32_t latched = pad;

    t->pad = pad;
    t->value = ~before & pad;
    t->released = ~pad & before;
    if (!(latched & 0xC0u)) latched |= carried & 0xC0u;
    if (!(latched & 0x30u)) latched |= carried & 0x30u;
    entry[0] = (uint8_t)pad;
    entry[2] = (uint8_t)t->value;
    entry[3] = (uint8_t)t->released;
    entry[1] = (uint8_t)latched;
    mask_locked(t);

    const uint32_t next = (newest + 1u) & 63u;
    w8(t, 0x1B82u, next);
    for (uint32_t since = VF3_MOVE_SINCE; since <= VF3_MOVE_MATCHED; ++since)
        if (r8(t, since) == next) w8(t, since, (next + 1u) & 63u);
}

/* The newest entry may be at most this far behind: move it up. */
static void clamp_latest(task *t, uint32_t from, uint32_t window)
{
    const uint32_t newest = r8(t, 0x1B82u);
    if (r32(t, 0x4Cu) & 0x2000u) ++window;
    uint32_t behind = newest - from;
    if (behind > window) behind = window;
    w8(t, VF3_MOVE_LATEST, (newest - behind) & 63u);
}

/* ---- guard inputs ------------------------------------------------------- */

/* 0x8C077E4E.  Returns 1 when the frame is settled here. */
static int guard_inputs(task *t)
{
    if (t->flags72 & 0x60u) return 0;
    if (t->marks & 0x40000000u) return 0;

    if (t->pad & 4u) {
        if (!(t->pad & 11u)) t->marks &= 0x7FFFFFFFu;
        if (t->marks & 0x80000000u) return 0;
        const uint32_t newest = r8(t, 0x1B82u);
        if (HISTORY_AT((newest - 1u) & 63u)[2] & 4u) w8(t, VF3_MOVE_LATEST, newest);
        if (!(t->flags72 & 0x00080000u)) {
            w32(t, VF3_MOVE_REQUEST, (t->pad & 16u) ? 0x09000000u : 0x08000000u);
            clamp_latest(t, r8(t, VF3_MOVE_LATEST), 12u);
        }
        end_frame(t);
        return 1;
    }

    /* guard let go: was it held alone, and pressed within the last entries? */
    if (t->flags72 & 0x00080000u) return 0;
    uint32_t at = (r8(t, 0x1B82u) - 1u) & 63u;
    const uint32_t stop = r8(t, VF3_MOVE_MATCHED);
    if (at == stop) return 0;
    at = (at - 1u) & 63u;
    if (!(HISTORY_AT(at)[0] & 4u)) return 0;
    for (uint32_t left = 9u;; --left, at = (at - 1u) & 63u) {
        if (!left || (HISTORY_AT(at)[0] & 15u) != 4u) return 0;
        if (HISTORY_AT(at)[2] & 4u) break;
        if (at == stop) return 0;
    }

    /* 0x8C078110 */
    const uint32_t saved = r8(t, VF3_MOVE_LATEST);
    w8(t, VF3_MOVE_LATEST, r8(t, 0x1B82u));
    t->env->history_end = (uint8_t)r8(t, VF3_MOVE_MATCHED);
    t->env->edge_mask = 0xF0u;
    t->env->edge_test = 0xFBu;
    if (ask(t, vf3_move_script_run, 0xFFu)) return 1;
    w8(t, VF3_MOVE_LATEST, saved);
    w8(t, VF3_MOVE_MATCHED, r8(t, 0x1B82u));
    return 0;
}

/* ---- getting up --------------------------------------------------------- */

/* The request of a fighter on the ground (+0x3B is 11). */
static uint32_t rising_request(task *t, uint32_t view_angle)
{
    const uint32_t pressed = t->value ? 1u : 0u;
    uint32_t request = 0x0B000000u + pressed;

    if (t->value & 2u) request |= (t->pad & 16u) ? 4u : 2u;
    if (t->value & 8u) return 0x0B000008u + pressed;
    if (t->value & 4u) {
        request |= 64u;
        if (t->pad & 240u) {
            const uint32_t table = ROLL_ANGLES + 2u * ((t->pad & 240u) >> 4);
            const uint32_t angle = (image32(t, table) & 0xFFFFu) -
                                   r16(t, 0x1394u) + view_angle;
            request |= (angle & 0x8000u) ? 128u : 256u;
        }
        return request;
    }

    const uint32_t directions = (r32(t, 0x38u) & 0x00FFFFFEu) ? t->value : t->pad;
    if (!(directions & 0x30u)) {
        if (t->back & directions) return request | 32u;
        if (t->forward & directions) return request | 16u;
    }
    const uint32_t options = request;
    request = (r32(t, 0x38u) & ~1u) | pressed;
    if (options & 4u) request = (request | 4u) & ~2u;
    else if (options & 2u) request = (request | 2u) & ~4u;
    return request;
}

/* ---- walking, crouching, standing --------------------------------------- */

static void movement_request(task *t)
{
    const uint32_t motion = r8(t, 0x3Bu); /* the kind of the running motion */
    const uint32_t special = r8(t, VF3_MOVE_CHARACTER) == 12u ? 0x530u : 0x1BCu;
    const int turned = (t->flags50 & 0x80000000u) != 0;
    uint32_t request;

    if (!(t->pad & 16u)) {
        if (t->forward & t->pad) {
            if (motion == 16u || (r32(t, 0x4Cu) & 0x00040000u)) return;
            request = 0x03000000u;
        } else if (t->back & t->pad) {
            if (motion == 17u) return;
            request = turned ? special : 0x04000000u;
        } else {
            if (motion == 17u) return;
            request = 0x01000000u;
        }
    } else {
        if (t->forward & t->pad) {
            if (motion == 18u) return;
            request = 0x05000000u;
        } else if (t->back & t->pad) {
            if (motion == 19u) return;
            request = turned ? special : 0x06000000u;
        } else {
            request = 0x02000000u;
        }
    }
    w32(t, VF3_MOVE_REQUEST, request);
}

/* ---- the history replay ------------------------------------------------- */

/* Was "down" on an entry just before the newest one?  Looks back a dozen
 * entries (half that in some stances) and not past the held-since mark. */
static int tapped_down(const task *t)
{
    uint32_t at = (r8(t, VF3_MOVE_LATEST) - 2u) & 63u;
    const uint32_t stop = r8(t, VF3_MOVE_HELD_SINCE);
    if (at == stop) return 0;
    for (uint32_t left = (r32(t, 0x4Cu) & 0x2000u) ? 6u : 12u; left; --left) {
        if (HISTORY_AT(at)[0] & 16u) return 1;
        if (at == stop) break;
        at = (at - 1u) & 63u;
    }
    return 0;
}

/* One entry, with what the buttons on it ask the script for. */
static int replay_entry(task *t)
{
    uint32_t kind = t->value & 11u;
    if ((t->flags72 & 0x60u) || kind)
        kind |= (t->value & 4u) | ((t->value & 0x100u) >> 3);
    t->env->value_locked = kind == 2u && r8(t, 0x203Au) != 0u;

    if (t->flags72 & 0x00080000u) {
        if (r32(t, VF3_MOVE_RESUME)) return ask(t, vf3_move_script_next, kind);
    }
    uint32_t request = 0, step = 0, latch = 0;
    int latched = 0;

    if (t->flags72 & 0x00080000u) {
        /* a motion that takes button strings */
        if (t->marks & 0x40000000u) {
            end_frame(t);
            return 1;
        }
        step = r32(t, 0x38u) & 0x00070000u;
        latch = r8(t, 0x1B8Cu);
        if (r8(t, 0x62u) == 1u) {
            if (kind & 15u) {
                kind += (step & 0x00040000u) ? 1024u : 768u;
                if (ask(t, vf3_move_script_resume, kind)) return 1;
                end_requested(t);
                return 1;
            }
        } else if (!(latch & 64u)) {
            if (r16(t, VF3_MOVE_FRAME) + 1u >= r16(t, 0x1A12u)) latch |= 128u;
            if (!(t->pad & 32u) && !(step & 0x00040000u)) {
                request = step = 0x07040000u;
                latch |= 128u;
            }
            latched = 1;
        }
    } else if (!(t->flags72 & 0x60u) && !(t->marks & 0x40000000u) &&
               (t->pad & 32u) && !(t->pad & 15u)) {
        if (!tapped_down(t)) goto general;
        request = (t->forward & t->pad) ? 0x07010000u : 0x07000000u;
        if (t->back & t->pad) request |= 0x00020000u;
        step = request;
        latched = 1;
    } else {
        goto general;
    }

    if (latched) {
        if (!(latch & 15u)) latch = (latch & ~15u) | (kind & 15u);
        kind = latch & 15u;
        if (kind && (latch & 128u)) {
            kind += (step & 0x00040000u) ? 512u : 256u;
            latch |= 64u;
            w8(t, 0x1B8Cu, latch);
            if (ask(t, vf3_move_script_resume, kind)) return 1;
            end_requested(t);
            return 1;
        }
    }
    w8(t, 0x1B8Cu, latch);
    if (request) {
        w32(t, VF3_MOVE_REQUEST, request);
        end_requested(t);
        return 1;
    }
    return 0;

general:
    if (kind) {
        const uint32_t stance = r32(t, 0x4Cu);
        if (stance & 0x00200000u) kind += 0x600u;
        else if (stance & 0x00100000u) kind += 0x700u;
        else if (t->flags0 & 0x08000000u) kind += 0x500u;
        if (ask(t, vf3_move_script_resume, kind)) return 1;
        if (t->result < 0) {
            end_frame(t);
            return 1;
        }
    }
    if (!(t->marks & 0x48000000u) && ((t->value | t->released) & 240u))
        if (ask(t, vf3_move_script_held, 0u)) return 1;
    return 0;
}

/* Looks at every history entry the fighter has not been through. */
static void replay(task *t)
{
    uint32_t next = (r8(t, VF3_MOVE_LATEST) + 1u) & 63u;
    /* caught up: this frame's entry is looked at again, as it stands */
    int read = next != r8(t, 0x1B82u);
    if (!read) next = r8(t, 0x1B82u);

    for (;;) {
        if (read) {
            const uint8_t *entry = HISTORY_AT(r8(t, VF3_MOVE_LATEST));
            t->pad = entry[0];
            t->value = entry[2];
            t->released = entry[3];
            mask_locked(t);
            t->value = chord(t, 1u, t->value);
            next = (r8(t, VF3_MOVE_LATEST) + 1u) & 63u;
        }
        read = 1;
        w8(t, VF3_MOVE_LATEST, next);
        {
            const uint32_t window = (r32(t, 0x4Cu) & 0x2000u) ? 12u : 11u;
            if (r8(t, 0x1B82u) - next <= window) t->marks &= ~0x08000000u;
        }
        if (replay_entry(t)) return;
        if (r8(t, VF3_MOVE_LATEST) == r8(t, 0x1B82u)) break;
    }

    if (r8(t, 0x1BB1u)) w8(t, VF3_MOVE_LATEST, r8(t, 0x1BB5u));
    if ((t->marks & 0x40000000u) || (t->flags72 & 0x00080000u)) {
        end_frame(t);
        return;
    }
    if (t->pad & 240u) {
        if (t->flags72 & 32u) {
            w32(t, VF3_MOVE_REQUEST, image32(t, TURN_REQUEST));
            end_requested(t);
            return;
        }
        if (t->flags72 & 64u) {
            end_frame(t);
            return;
        }
    }
    movement_request(t);
    end_frame(t);
}

/* ---- one frame ---------------------------------------------------------- */

/* The round starts: forget the history. */
static void restart(task *t, uint32_t pad)
{
    t->marks = 0;
    w32(t, VF3_MOVE_MARKS, 0u);
    w32(t, VF3_MOVE_RESUME, 0u);
    w16(t, VF3_MOVE_COUNTDOWN, 0u);
    w32(t, VF3_MOVE_PENDING, 0u);
    w8(t, 0x1BB0u, 0u);
    w8(t, 0x1BB1u, 0u);
    w8(t, VF3_MOVE_HISTORY, pad);
    w8(t, VF3_MOVE_HISTORY + 1u, pad);
    w8(t, 0x1B82u, 0u);
    w8(t, VF3_MOVE_LATEST, 0u);
    end_requested(t);
}

void vf3_move_task(vf3_move_env *env, uint16_t view_angle)
{
    task frame = { .env = env, .self = env->self };
    task *t = &frame;
    const uint32_t character = r8(t, VF3_MOVE_CHARACTER);
    const uint32_t pad = r8(t, VF3_MOVE_PAD);

    t->marks = r32(t, VF3_MOVE_MARKS);
    t->flags0 = r32(t, 0u);
    t->flags72 = r32(t, 0x48u);

    if (t->marks & 0x10000000u) {
        restart(t, pad);
        return;
    }
    if (t->marks & 0x40000000u) t->marks |= 0x20000000u;
    else t->marks &= ~0x20000000u;
    t->marks &= ~0x40000000u;

    if (r32(t, VF3_MOVE_PENDING)) {
        const int32_t left = s16(t, 0x1BA0u);
        if (!left) w32(t, VF3_MOVE_PENDING, 0u);
        else w16(t, 0x1BA0u, (uint32_t)(left - 1));
    }

    t->program = choose_script(t, character);
    record_pad(t, pad);

    t->flags50 = r32(t, 0x50u);
    t->forward = (t->flags0 & 0x40000000u) ? 0x80u : 0x40u;
    t->back = t->forward ^ 0xC0u;

    if ((t->flags72 & 0x80000000u) && (t->flags72 & 128u) && t->value) {
        w32(t, VF3_MOVE_REQUEST, 0x1B000000u);
        end_consumed(t);
        return;
    }
    t->value = chord(t, 0u, t->value);

    const uint32_t resume = r32(t, VF3_MOVE_RESUME);
    const uint32_t posture = r8(t, 0x62u);
    if (r8(t, 0x3Bu) == 11u && !resume) {
        if (posture > 5u) {
            end_frame(t);
            return;
        }
        if (posture < 4u) {
            w32(t, VF3_MOVE_REQUEST, rising_request(t, view_angle));
            end_consumed(t);
            return;
        }
        if ((t->value & 15u) == 2u && !(r32(t, 0x38u) & 14u)) {
            w32(t, VF3_MOVE_REQUEST,
                r32(t, 0x38u) | ((t->pad & 16u) ? 4u : 2u));
            end_consumed(t);
            return;
        }
    }

    if (!(t->value & 4u)) {
        if (guard_inputs(t)) return;
    } else if (t->value & 11u) {
        t->marks |= 0x80000000u;
    } else {
        /* guard pressed alone */
        t->marks &= 0x7FFFFFFFu;
        w8(t, VF3_MOVE_LATEST, r8(t, 0x1B82u));
        const int busy = r32(t, VF3_MOVE_RESUME)
                             ? r16(t, VF3_MOVE_COUNTDOWN) != 0u
                             : (t->marks & 0x40000000u) || (t->flags72 & 0x08000000u);
        if (!busy && ask(t, vf3_move_script_resume, 4u)) return;
        const uint32_t since = r8(t, 0x1BB4u);
        w8(t, VF3_MOVE_SINCE, since);
        w8(t, VF3_MOVE_HELD_SINCE, since);
        w32(t, VF3_MOVE_RESUME, 0u);
        w16(t, VF3_MOVE_COUNTDOWN, 0u);
        if (r16(t, 0x3Cu) && r16(t, VF3_MOVE_FRAME) <= r8(t, 0x1A65u)) {
            w32(t, VF3_MOVE_REQUEST, 0x1A000000u);
            end_frame(t);
            return;
        }
        if (!guard_inputs(t)) end_frame(t);
        return;
    }

    /* a script waiting for a frame of the running motion */
    const uint32_t countdown = r16(t, VF3_MOVE_COUNTDOWN);
    if (r32(t, VF3_MOVE_RESUME) && countdown) {
        if (countdown == 0x7FFEu) {
            if (r8(t, 0x23A5u)) {
                end_frame(t);
                return;
            }
            w16(t, VF3_MOVE_COUNTDOWN, 0u);
        } else if (countdown != 0x7FFFu) {
            if (r16(t, VF3_MOVE_FRAME) + 1u < countdown) {
                end_frame(t);
                return;
            }
            w16(t, VF3_MOVE_COUNTDOWN, 0u);
        }
        if (!ask(t, vf3_move_script_fresh, 0u)) end_requested(t);
        return;
    }

    w8(t, 0x1BB1u, 0u);
    if (t->marks & 0x40000000u) {
        if (!r32(t, VF3_MOVE_PENDING) && !t->program) {
            if (!(t->marks & 0x08000000u))
                clamp_latest(t, r8(t, VF3_MOVE_LATEST), 12u);
            end_frame(t);
            return;
        }
    } else if (!(t->marks & 0x08000000u) && (t->marks & 0x20000000u)) {
        clamp_latest(t, r8(t, VF3_MOVE_SINCE), 12u);
    }
    replay(t);
}
