/* motion_install_replay.c - src/native/motion_install.c against the retained
 * translation of 0x8C0AD390, for every motion of MOTHEAD.BIN, over the memory
 * of a captured fight.  Every word the CPU AI reads is scrambled first, so a
 * write the port misses shows up.
 *
 * Usage: vf3motioninstall [snapshot]   (exit 77 = no snapshot) */
#include "motion_install.h"

#include "fight/matrix_family.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int vf3_family_tail_retry;

#define RAM_BASE 0x0C000000u
#define RAM_LEN 0x01000000u
#define HEADER 59
#define ENTRY 0x0C0AD390u
#define ACTOR_LEN 0x2400u
#define MOTIONS 2959u
#define RETURN_PC 0x0C0409DEu

static uint8_t *ram;

static uint32_t mix(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state >> 7;
}

static uint32_t get(uint32_t address, unsigned bytes)
{
    uint32_t value = 0;
    memcpy(&value, ram + ((address & 0x1FFFFFFFu) - RAM_BASE), bytes);
    return value;
}

static void put(uint32_t address, uint32_t value, unsigned bytes)
{
    memcpy(ram + ((address & 0x1FFFFFFFu) - RAM_BASE), &value, bytes);
}

/* One capture file: a 59-word header, then the RAM, a u64 per 32-bit word. */
static int load_snapshot(const char *path, uint32_t *r15)
{
    FILE *file = fopen(path, "rb");
    uint64_t header[HEADER], block[4096];
    uint32_t done = 0;

    if (!file) return 0;
    if (fread(header, 8, HEADER, file) != HEADER) done = RAM_LEN + 1u;
    while (done < RAM_LEN) {
        const size_t count = fread(block, 8, 4096, file);
        if (!count) break;
        for (size_t i = 0; i < count && done < RAM_LEN; ++i, done += 4u) {
            const uint32_t word = (uint32_t)block[i];
            memcpy(ram + done, &word, 4); /* little-endian host */
        }
    }
    fclose(file);
    *r15 = (uint32_t)header[16];
    return done == RAM_LEN;
}

/* The words the AI reads and the ones the motion modules keep. */
typedef struct { uint32_t offset; unsigned bytes; } field;

static const field fields[] = {
    { 72, 4 }, { 76, 4 }, { 0x1A04, 4 }, { 0x1A00, 2 }, { 0x1A02, 2 },
    { 0x1A0C, 2 }, { 0x1A0E, 2 }, { 0x1A10, 2 }, { 0x1A42, 2 }, { 99, 1 },
    { 0x1A21, 1 }, { 0x1A38, 4 }, { 0x1A40, 2 },
    /* read by the AI, not expected to change here */
    { 0, 4 }, { 62, 2 }, { 80, 4 }, { 100, 2 }, { 102, 2 }, { 0x140C, 4 },
    { 0x1410, 4 }, { 0x1A7C, 4 }, { 0x1BCE, 2 }, { 0x3B, 1 }, { 0x5C, 4 },
    { 30, 2 }, { 106, 2 }, { 0x1394, 2 }, { 0x1B98, 4 }, { 52, 4 },
};
#define FIELDS (sizeof fields / sizeof fields[0])
#define WRITTEN 13u /* the leading entries, which the install may change */

static void load(vf3_motion_state *m, uint32_t actor)
{
    memset(m, 0, sizeof *m);
    m->flags0 = get(actor, 4);
    m->flags72 = get(actor + 72, 4);
    m->flags4c = get(actor + 76, 4);
    m->transition = get(actor + 0x1A04, 4);
    m->length = (uint16_t)get(actor + 0x1A00, 2);
    m->next_motion = (uint16_t)get(actor + 0x1A02, 2);
    m->end_startup = (uint16_t)get(actor + 0x1A0C, 2);
    m->end_active = (uint16_t)get(actor + 0x1A0E, 2);
    m->end_recovery = (uint16_t)get(actor + 0x1A10, 2);
    m->late_frame = (uint16_t)get(actor + 0x1A42, 2);
    m->phase = (uint8_t)get(actor + 99, 1);
    m->attack_class = (uint8_t)get(actor + 0x1A21, 1);
    m->flags1a38 = get(actor + 0x1A38, 4);
    m->timer1a40 = (int16_t)get(actor + 0x1A40, 2);
}

int main(int argc, char **argv)
{
    const char *path = argc > 1 ? argv[1]
        : "extract/analysis/normal-fight-akira-punch-reaction/reference_state.bin.0c076482";
    static uint8_t clean[ACTOR_LEN], stack[0x1000];
    uint32_t sp, random = 1u;
    uint8_t missing[40] = { 0 };
    unsigned checked = 0, absent = 0, bad = 0, untranslated = 0, lent = 0;

    ram = malloc(RAM_LEN);
    if (!ram) return 1;
    if (!load_snapshot(path, &sp)) {
        fprintf(stderr, "motion_install: cannot load %s\n", path);
        return 77;
    }
    const uint32_t head = get(0x0C29B9F4u, 4), motions = get(0x0C29B9F8u, 4);
    const uint32_t actor = get(0x0C29BB98u, 4);
    const uint8_t *mothead = ram + ((head & 0x1FFFFFFFu) - RAM_BASE);
    memcpy(clean, ram + ((actor & 0x1FFFFFFFu) - RAM_BASE), ACTOR_LEN);
    sp = (sp & 0x1FFFFFFFu) - 0x100u;
    memcpy(stack, ram + (sp - 0x800u - RAM_BASE), sizeof stack);
    vf3_family_tail_retry = 1;

    /* The record offsets, to know where each record ends. */
    uint32_t end_of_all = 0;
    for (unsigned id = 1; id <= MOTIONS; ++id) {
        uint32_t offset = get(head + (id - 1u) * 4u, 4);
        if (offset > end_of_all) end_of_all = offset;
    }

    for (unsigned id = 1; id <= MOTIONS; ++id) {
        const uint32_t offset = get(head + (id - 1u) * 4u, 4);
        uint32_t slot = get(motions + (id - 1u) * 12u, 4);
        if (!offset) { ++absent; continue; }
        /* Without its animation loaded the guest would install another
         * motion: lend it the first motion's. */
        if (!slot) {
            slot = get(motions, 4);
            put(motions + (id - 1u) * 12u, slot, 4);
            ++lent;
        }
        const uint16_t frames = (uint16_t)(get(motions + slot, 2) & 0xFFFu);

        memcpy(ram + ((actor & 0x1FFFFFFFu) - RAM_BASE), clean, ACTOR_LEN);
        memcpy(ram + (sp - 0x800u - RAM_BASE), stack, sizeof stack);
        for (unsigned i = 0; i < FIELDS; ++i)
            put(actor + fields[i].offset, mix(&random) ^ (mix(&random) << 16),
                fields[i].bytes);
        put(actor + 0x3C, id, 2);
        const uint32_t b868 = (id & 1u) || id == 0x40u || id == 0x780u
            ? 0x000C0000u : 0u;
        put(0x0C29B868u, b868, 4);

        uint32_t before[FIELDS];
        for (unsigned i = 0; i < FIELDS; ++i)
            before[i] = get(actor + fields[i].offset, fields[i].bytes);
        vf3_motion_state port, want;
        load(&port, actor);

        vf3_ram_win win = { ram, RAM_BASE, RAM_LEN };
        vf3_ram_map map;
        vf3_matrix_state s;
        memset(&map, 0, sizeof map);
        map.wins = &win;
        map.n = 1;
        memset(&s, 0, sizeof s);
        s.v[4] = actor;
        s.v[5] = get(0x0C29BB94u, 4); /* the opponent */
        s.v[6] = id;
        s.v[15] = sp;
        s.v[16] = RETURN_PC;
        s.v[18] = 0x00040001u;
        s.budget = 100000u;
        const int ran = vf3_matrix_family(ENTRY, &s, &map);
        /* Some install command handlers have no translation to compare
         * against; the run stops on their address. */
        if (!ran && !map.oob) {
            unsigned opcode = 1;
            while (opcode < 40u &&
                   (get(0x0C10F3A0u + opcode * 4u, 4) & 0x1FFFFFFFu) !=
                       (s.failed_pc & 0x1FFFFFFFu))
                ++opcode;
            if (opcode < 40u) {
                ++untranslated;
                missing[opcode] = 1;
                continue;
            }
        }
        if (!ran || map.oob) {
            fprintf(stderr, "motion_install: %u: reference failed (pc %08x failed %08x oob %u)\n",
                    id, s.pc, s.failed_pc, map.oob);
            return 1;
        }
        load(&want, actor);

        const size_t at = vf3_motion_install(&port, mothead + offset,
                                             (size_t)(end_of_all - offset) + 0x200u,
                                             id, frames, b868);
        ++checked;
        int differs = !at || get(actor + 0x1A30, 4) != head + offset + (uint32_t)at;
#define SAME(name) differs |= port.name != want.name;
        SAME(flags72) SAME(flags4c) SAME(transition) SAME(length)
        SAME(next_motion) SAME(end_startup) SAME(end_active)
        SAME(end_recovery) SAME(late_frame) SAME(phase) SAME(attack_class)
        SAME(flags1a38) SAME(timer1a40)
#undef SAME
        for (unsigned i = WRITTEN; i < FIELDS; ++i)
            differs |= get(actor + fields[i].offset, fields[i].bytes) != before[i];
        if (differs && ++bad <= 8u) {
            fprintf(stderr, "motion_install: %u: at %u/%d f72 %08x/%08x f4c %08x/%08x"
                    " phase %u/%u ends %u,%u,%u/%u,%u,%u late %u/%u class %u/%u r %08x/%08x t %d/%d",
                    id, (unsigned)at, (int)(get(actor + 0x1A30, 4) - head - offset),
                    port.flags72, want.flags72, port.flags4c, want.flags4c,
                    port.phase, want.phase, port.end_startup, port.end_active,
                    port.end_recovery, want.end_startup, want.end_active,
                    want.end_recovery, port.late_frame, want.late_frame,
                    port.attack_class, want.attack_class,
                    port.flags1a38, want.flags1a38, port.timer1a40, want.timer1a40);
            for (unsigned i = WRITTEN; i < FIELDS; ++i)
                if (get(actor + fields[i].offset, fields[i].bytes) != before[i])
                    fprintf(stderr, " wrote +0x%x", fields[i].offset);
            fputc('\n', stderr);
        }
    }
    printf("motion_install: %u motions checked, %u differ, %u with borrowed"
           " animation, %u without a record,"
           " %u without a reference - %s\n",
           checked, bad, lent, absent, untranslated, bad || !checked ? "FAIL" : "PASS");
    for (unsigned i = 0; i < 40u; ++i)
        if (missing[i]) printf("  no translation: command %02x\n", i);
    free(ram);
    return bad || !checked;
}
