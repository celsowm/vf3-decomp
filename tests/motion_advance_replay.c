/* motion_advance_replay.c - src/native/motion_advance.c against the retained
 * translation, over the memory of a captured fight:
 *   0x8C0AD178  install a motion (with vf3_motion_install in the middle)
 *   0x8C0A99A6  a fighter's update, for the frame counter
 *   0x8C0AE0EC  the end of a motion, for what comes next
 *
 * Usage: vf3motionadvance [snapshot]   (exit 77 = no snapshot) */
#include "motion_advance.h"
#include "motion_install.h"

#include "fight/matrix_family.h"
#include "snapshot_ram.h"

#include <stdlib.h>

extern int vf3_family_tail_retry;

#define INSTALL_WRAPPER 0x0C0AD178u
#define UPDATE 0x0C0A99A6u
#define FRAME_END 0x0C0AE0ECu
#define ACTOR_LEN 0x2400u
#define MOTIONS 2959u
#define RETURN_PC 0x0C0409DEu

static uint32_t sp, actor, opponent, head, motions;
static uint8_t *clean;

/* Run one translated routine; *oob and *failed say how it ended. */
static int run(uint32_t entry, uint32_t r4, uint32_t r5, unsigned *oob,
               uint32_t *failed)
{
    vf3_ram_win win = { ram, RAM_BASE, RAM_LEN };
    vf3_ram_map map;
    vf3_matrix_state s;

    memset(&map, 0, sizeof map);
    map.wins = &win;
    map.n = 1;
    memset(&s, 0, sizeof s);
    s.v[4] = r4;
    s.v[5] = r5;
    s.v[15] = sp;
    s.v[16] = RETURN_PC;
    s.v[18] = 0x00040001u;
    s.budget = 2000000u;
    const int ran = vf3_matrix_family(entry, &s, &map);
    *oob = map.oob;
    *failed = s.failed_pc;
    return ran && !map.oob;
}

static void load(vf3_motion_state *m, uint32_t a)
{
    memset(m, 0, sizeof *m);
    m->flags0 = get(a, 4);
    m->flags72 = get(a + 72, 4);
    m->flags4c = get(a + 76, 4);
    m->transition = get(a + 0x1A04, 4);
    m->word1bd0 = get(a + 0x1BD0, 4);
    m->word1bd4 = get(a + 0x1BD4, 4);
    m->word1b98 = get(a + 0x1B98, 4);
    m->length = (uint16_t)get(a + 0x1A00, 2);
    m->next_motion = (uint16_t)get(a + 0x1A02, 2);
    m->end_startup = (uint16_t)get(a + 0x1A0C, 2);
    m->end_active = (uint16_t)get(a + 0x1A0E, 2);
    m->end_recovery = (uint16_t)get(a + 0x1A10, 2);
    m->late_frame = (uint16_t)get(a + 0x1A42, 2);
    m->phase = (uint8_t)get(a + 99, 1);
    m->attack_class = (uint8_t)get(a + 0x1A21, 1);
    m->angle = (uint16_t)get(a + 30, 2);
    m->motion = (uint16_t)get(a + 60, 2);
    m->frame = (uint16_t)get(a + 62, 2);
    m->fraction = (uint16_t)get(a + 64, 2);
    m->rate = (uint16_t)get(a + 66, 2);
    m->updates = (uint16_t)get(a + 68, 2);
    m->turn = (uint16_t)get(a + 0x1A2A, 2);
    m->face = (uint16_t)get(a + 0x1494, 2);
    m->rate_locked = (uint8_t)get(a + 0x203A, 1);
}

/* The record of a motion, or 0; lends a loaded animation when it has none. */
static const uint8_t *record(unsigned id, uint16_t *frames)
{
    if (!id || id > MOTIONS) return 0;
    const uint32_t offset = get(head + (id - 1u) * 4u, 4);
    uint32_t slot = get(motions + (id - 1u) * 12u, 4);
    if (!offset) return 0;
    if (!slot) {
        slot = get(motions, 4);
        put(motions + (id - 1u) * 12u, slot, 4);
    }
    *frames = (uint16_t)(get(motions + slot, 2) & 0xFFFu);
    return ram + ((head & 0x1FFFFFFFu) - RAM_BASE) + offset;
}

static void restore(void)
{
    memcpy(ram + ((actor & 0x1FFFFFFFu) - RAM_BASE), clean, ACTOR_LEN);
}

static int report(const char *what, unsigned case_id,
                  const vf3_motion_state *port, const vf3_motion_state *want)
{
    int differs = 0;
#define SAME(name) \
    if (port->name != want->name) { \
        if (!differs) fprintf(stderr, "%s %u:", what, case_id); \
        fprintf(stderr, " %s %x/%x", #name, (unsigned)port->name, \
                (unsigned)want->name); \
        differs = 1; \
    }
    SAME(flags0) SAME(flags72) SAME(flags4c) SAME(word1bd0) SAME(word1bd4)
    SAME(word1b98) SAME(length) SAME(next_motion) SAME(phase) SAME(angle)
    SAME(motion) SAME(frame) SAME(fraction) SAME(rate) SAME(updates)
#undef SAME
    if (differs) fputc('\n', stderr);
    return differs;
}

/* Change of motion, over every id with random flags and carried-over state. */
static int check_install(unsigned *checked, unsigned *skipped, unsigned *bad)
{
    uint32_t random = 7u;
    static const struct { uint32_t offset; unsigned bytes; } scrambled[] = {
        { 0, 4 }, { 72, 4 }, { 30, 2 }, { 62, 2 }, { 64, 2 }, { 66, 2 },
        { 0x1A2A, 2 }, { 0x1494, 2 }, { 0x1B98, 4 }, { 0x1BD0, 4 },
        { 0x1BD4, 4 },
    };

    for (unsigned id = 1; id <= MOTIONS; ++id) {
        uint16_t frames = 0;
        const uint8_t *entry = record(id, &frames);
        if (!entry) { ++*skipped; continue; }
        restore();
        for (unsigned i = 0; i < sizeof scrambled / sizeof scrambled[0]; ++i)
            put(actor + scrambled[i].offset, mix(&random) ^ (mix(&random) << 16),
                scrambled[i].bytes);
        put(actor + 0x203A, mix(&random) & 1u, 1);
        const uint16_t motion = (uint16_t)(id | (mix(&random) & 0xE000u));
        const uint32_t b868 = get(0x0C29B868u, 4);

        vf3_motion_state port, want;
        load(&port, actor);
        unsigned oob;
        uint32_t failed;
        if (!run(INSTALL_WRAPPER, actor, motion, &oob, &failed)) {
            ++*skipped;
            continue;
        }
        load(&want, actor);

        const int moved = vf3_motion_begin(&port, motion);
        if (!vf3_motion_install(&port, entry, 0x4000u, port.motion, frames, b868))
            return 0;
        vf3_motion_begun(&port, motion, moved);
        ++*checked;
        if (report("install", motion, &port, &want) && ++*bad > 8u) break;
    }
    /* id 0 */
    for (unsigned i = 0; i < 64u; ++i) {
        restore();
        put(actor + 72, mix(&random) ^ (mix(&random) << 16), 4);
        put(actor + 60, mix(&random), 2);
        vf3_motion_state port, want;
        load(&port, actor);
        unsigned oob;
        uint32_t failed;
        if (!run(INSTALL_WRAPPER, actor, 0, &oob, &failed)) return 0;
        load(&want, actor);
        (void)vf3_motion_begin(&port, 0);
        ++*checked;
        if (report("install0", i, &port, &want)) ++*bad;
    }
    return 1;
}

/* The frame counter.  Nothing comes next, so the end of motion leaves it. */
static int check_advance(unsigned *checked, unsigned *skipped, unsigned *bad)
{
    uint32_t random = 11u;

    for (unsigned i = 0; i < 4000u; ++i) {
        restore();
        const uint16_t length = (uint16_t)(2u + mix(&random) % 60u);
        const uint16_t frame = (uint16_t)(1u + mix(&random) % length);
        const uint16_t rates[] = { 0, 0x80, 0x100, 0x200, 0x180, 0x1000 };
        put(actor, get(actor, 4) | 0x01000000u, 4);
        if (i & 1u) put(actor, get(actor, 4) | 0x80102000u, 4);
        if (!(i % 7u)) put(actor, get(actor, 4) & ~0x01000000u, 4);
        put(actor + 62, frame, 2);
        put(actor + 64, i & 2u ? mix(&random) : 0u, 2);
        put(actor + 66, rates[mix(&random) % 6u], 2);
        put(actor + 0x1A00, length, 2);
        put(actor + 0x1A02, 0, 2);
        put(0x0C29BCC0u, 0, 4);

        vf3_motion_state port, want;
        load(&port, actor);
        unsigned oob;
        uint32_t failed;
        if (!run(UPDATE, actor, 0, &oob, &failed)) {
            /* the pose code ran off the end of a shorter animation */
            ++*skipped;
            continue;
        }
        load(&want, actor);
        const int runs = (port.flags0 & 0x01000000u) != 0;
        vf3_motion_advance(&port);
        ++*checked;
        /* Only the counter's own words: the rest of the update moves others. */
        const uint32_t mask = UINT32_C(0x80002000);
        if (port.frame != want.frame || port.fraction != want.fraction ||
            port.updates != want.updates ||
            (runs && (port.flags0 & mask) != (want.flags0 & mask))) {
            fprintf(stderr,
                    "advance %u (%u/%u): frame %u/%u fraction %x/%x updates %u/%u flags %08x/%08x\n",
                    i, frame, length, port.frame, want.frame, port.fraction,
                    want.fraction, port.updates, want.updates,
                    (unsigned)port.flags0, (unsigned)want.flags0);
            if (++*bad > 8u) break;
        }
    }
    return 1;
}

/* What comes after the last frame. */
static int check_next(unsigned *checked, unsigned *bad)
{
    uint32_t random = 13u;
    for (unsigned i = 0; i < 2000u; ++i) {
        restore();
        const uint16_t length = (uint16_t)(2u + mix(&random) % 60u);
        const uint16_t frame = (uint16_t)(length - 1u + mix(&random) % 4u);
        const uint16_t kinds[] = { 0x7FFF, 0x7FFE, 0, 1 };
        const uint16_t next = kinds[i % 4u]; /* 1 is a plain motion id */
        put(actor + 62, frame, 2);
        put(actor + 64, mix(&random), 2);
        put(actor + 0x1A00, length, 2);
        put(actor + 0x1A02, next, 2);
        put(0x0C29BCD8u, mix(&random), 4);
        put(opponent + 60, mix(&random) & 0x3FFu, 2);

        vf3_motion_state port, want;
        load(&port, actor);
        const unsigned slot = get(actor + 4, 1);
        uint16_t motion = 0;
        const vf3_motion_action action = vf3_motion_next(
            &port, slot, get(0x0C29BCD8u, 4),
            (uint16_t)get(opponent + 60, 2), &motion);
        uint16_t frames = 0;
        const uint8_t *entry = 0;
        if (action == VF3_MOTION_CHANGE) {
            entry = record(motion & 0x1FFFu, &frames);
            if (!entry) { /* every id offered here has a record */
                fprintf(stderr, "next %u: no motion %u\n", i, motion);
                if (++*bad > 8u) break;
                continue;
            }
        }
        unsigned oob;
        uint32_t failed;
        if (!run(FRAME_END, actor, opponent, &oob, &failed)) continue;
        load(&want, actor);
        ++*checked;

        const vf3_motion_state before = port;
        int differs = 0;
        switch (action) {
        case VF3_MOTION_PLAY:
            differs = want.frame != frame || want.motion != before.motion;
            break;
        case VF3_MOTION_REPEAT:
            differs = before.frame != want.frame ||
                      before.fraction != want.fraction ||
                      want.motion != before.motion;
            break;
        case VF3_MOTION_CHANGE:
            differs = want.motion != (motion & 0x1FFFu) || want.frame != 1 ||
                      want.fraction != 0;
            break;
        case VF3_MOTION_HOLD:
            differs = want.frame != frame || want.motion != before.motion ||
                      want.phase != before.phase;
            break;
        }
        if (differs) {
            fprintf(stderr, "next %u: action %d motion %u: frame %u motion %u\n",
                    i, (int)action, motion, want.frame, want.motion);
            if (++*bad > 8u) break;
        }
    }
    return 1;
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1] : DEFAULT_SNAPSHOT;
    unsigned installs = 0, skipped = 0, advances = 0, nexts = 0, lost = 0, bad = 0;

    ram = malloc(RAM_LEN);
    clean = malloc(ACTOR_LEN);
    if (!ram || !clean) return 1;
    if (!load_snapshot(path, &sp)) {
        fprintf(stderr, "motion_advance: cannot load %s\n", path);
        return 77;
    }
    head = get(0x0C29B9F4u, 4);
    motions = get(0x0C29B9F8u, 4);
    actor = get(0x0C29BB98u, 4);
    opponent = get(0x0C29BB94u, 4);
    memcpy(clean, ram + ((actor & 0x1FFFFFFFu) - RAM_BASE), ACTOR_LEN);
    sp = (sp & 0x1FFFFFFFu) - 0x100u;
    vf3_family_tail_retry = 1;

    if (!check_install(&installs, &skipped, &bad) ||
        !check_advance(&advances, &lost, &bad) || !check_next(&nexts, &bad))
        return 1;
    printf("motion_advance: %u installs (%u without a reference), %u advances "
           "(%u without), %u ends of motion, %u differ - %s\n",
           installs, skipped, advances, lost, nexts, bad, bad ? "FAIL" : "PASS");
    free(clean);
    free(ram);
    return bad ? 1 : 0;
}
