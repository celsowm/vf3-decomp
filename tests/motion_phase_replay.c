/* motion_phase_replay.c - src/native/motion_phase.c against the retained
 * translation from 0x8C0AE18A: the phase update, a random script of the ported
 * commands (src/native/motion_script.c) and the end handler 0x8C0AF728.
 *
 * With --snapshots it compares captured passes of the original machine.
 *
 * Usage: vf3motionphase [1ST_READ.unsc.bin]   (exit 77 = image not available)
 *        vf3motionphase --snapshots <capture directory> */
#include "motion_phase.h"
#include "motion_script.h"

#include "fight/matrix_family.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern int vf3_family_tail_retry;

#define IMAGE_BASE 0x0C010000u
#define ENTRY 0x0C0AE18Au
#define ACTOR 0x0C200000u
#define ACTOR_LEN 0x2400u
#define SCRIPT (ACTOR + 0x2300u) /* the random script */
#define SCRIPT_LEN 0x80u
#define GLOBALS 0x0C29B860u
#define STACK 0x0C31F000u
#define STACK_LEN 0x1000u
#define SP (STACK + 0x800u)
#define RETURN_PC 0x0C0409DEu
#define CASES 200000u

static uint8_t actor[ACTOR_LEN], globals[16], stack[STACK_LEN];

static uint32_t mix(uint32_t *state)
{
    *state = *state * 1664525u + 1013904223u;
    return *state >> 7;
}

static void put(uint8_t *window, uint32_t at, uint32_t value, unsigned bytes)
{
    memcpy(window + at, &value, bytes);
}

static uint32_t get(const uint8_t *window, uint32_t at, unsigned bytes)
{
    uint32_t value = 0;
    memcpy(&value, window + at, bytes);
    return value;
}

typedef struct { uint32_t offset; unsigned bytes; } field;

static const field fields[] = {
    { 0, 4 }, { 72, 4 }, { 76, 4 }, { 0x1A04, 4 }, { 52, 4 }, { 0x1BD0, 4 },
    { 0x1BD4, 4 }, { 30, 2 }, { 62, 2 }, { 0x1A0C, 2 }, { 0x1A0E, 2 },
    { 0x1A10, 2 }, { 0x1A42, 2 }, { 99, 1 }, { 36, 4 }, { 44, 4 },
    { 102, 2 }, { 0x2006, 2 }
};

static void load(vf3_motion_state *m)
{
    m->flags0 = get(actor, 0, 4);
    m->flags72 = get(actor, 72, 4);
    m->flags4c = get(actor, 76, 4);
    m->transition = get(actor, 0x1A04, 4);
    m->word52 = get(actor, 52, 4);
    m->word1bd0 = get(actor, 0x1BD0, 4);
    m->word1bd4 = get(actor, 0x1BD4, 4);
    m->angle = (uint16_t)get(actor, 30, 2);
    m->frame = (uint16_t)get(actor, 62, 2);
    m->end_startup = (uint16_t)get(actor, 0x1A0C, 2);
    m->end_active = (uint16_t)get(actor, 0x1A0E, 2);
    m->end_recovery = (uint16_t)get(actor, 0x1A10, 2);
    m->late_frame = (uint16_t)get(actor, 0x1A42, 2);
    m->phase = (uint8_t)get(actor, 99, 1);
    m->speed36 = get(actor, 36, 4);
    m->speed44 = get(actor, 44, 4);
    m->word102 = (uint16_t)get(actor, 102, 2);
    m->word2006 = (uint16_t)get(actor, 0x2006, 2);
}

/* A few commands, mostly due.  Command 0x04 calls the sound code when it is
 * due exactly now and 0x13 blends the pose; neither callee has its memory here,
 * so 0x04 is never due on this very frame and 0x13 is never run.  The
 * translation has no handler for 0x1A and 0x1D to 0x1F, checked in
 * check_stop(). */
static void build_script(uint32_t *random)
{
    static const uint8_t ops[] = {
        0x01, 0x02, 0x04, 0x05, 0x06, 0x07, 0x0C, 0x0E, 0x12, 0x1B,
        0x1C
    };
    static const uint8_t sizes[] = {
        3, 3, 7, 4, 4, 4, 7, 4, 4, 4, 4
    };
    static const uint8_t arguments[] = { 0, 1, 2, 4, 15, 31, 32, 127, 128, 255 };
    const uint16_t frame = (uint16_t)get(actor, 62, 2);
    uint8_t *script = actor + (SCRIPT - ACTOR);
    size_t at = 0;

    memset(script, 0, SCRIPT_LEN);
    for (unsigned count = mix(random) % 9u; count; --count) {
        const unsigned op = mix(random) % (sizeof ops);
        uint32_t due = mix(random) % 4u ? frame - mix(random) % 2u
                                        : frame + mix(random) % 2u;
        if (due > 0xFFFFu) due = frame;
        if (ops[op] == 0x04 && due == frame) due = frame ? frame - 1u : 1u;
        script[at] = ops[op];
        script[at + 1] = (uint8_t)due;
        script[at + 2] = (uint8_t)(due >> 8);
        for (unsigned i = 3; i < sizes[op]; ++i)
            script[at + i] = mix(random) % 2u
                ? arguments[mix(random) % sizeof arguments] : (uint8_t)mix(random);
        at += sizes[op];
    }
}

/* What the translation cannot answer, from the handlers' code: 0x1A
 * (0x8C0AF060) zeroes +36 and +44, a command that is not due waits, and one
 * that is not ported stops the run. */
static int check_stop(void)
{
    static const uint8_t script[] = { 0x1A, 5, 0, 0x0B, 5, 0, 0, 0 };
    vf3_motion_state m = { 0 };
    uint32_t flags = 0;
    size_t stop = 99;

    m.speed36 = m.speed44 = 1;
    m.frame = 4;
    if (vf3_motion_script_run(&m, script, sizeof script, &flags, &stop) !=
            VF3_SCRIPT_WAITING || stop != 0 || m.speed36 != 1)
        return 0;
    m.frame = 5;
    if (vf3_motion_script_run(&m, script, sizeof script, &flags, &stop) !=
            VF3_SCRIPT_UNPORTED || stop != 3 || m.speed36 || m.speed44)
        return 0;
    if (vf3_motion_script_run(&m, script, 2, &flags, &stop) !=
        VF3_SCRIPT_TRUNCATED)
        return 0;
    /* A command that ends exactly where the bytes do runs; 0x13 takes 7. */
    static const uint8_t blend[] = { 0x13, 0, 0, 0, 0, 0, 0, 0 };
    if (vf3_motion_script_run(&m, blend, 7, &flags, &stop) !=
            VF3_SCRIPT_TRUNCATED || stop != 7 ||
        vf3_motion_script_run(&m, blend, sizeof blend, &flags, &stop) !=
            VF3_SCRIPT_WAITING || stop != 7)
        return 0;
    if (vf3_motion_script_run(&m, blend, 6, &flags, &stop) !=
            VF3_SCRIPT_TRUNCATED || stop != 0)
        return 0;
    /* 0x09 and 0x11 are stepped over, four bytes each. */
    static const uint8_t links[] = { 0x09, 0, 0, 9, 0x11, 0, 0, 9, 0 };
    if (vf3_motion_script_run(&m, links, sizeof links, &flags, &stop) !=
            VF3_SCRIPT_WAITING || stop != 8 || flags)
        return 0;
    /* 0x1F (0x8C0AF0CA): bit 25 of +76 set for a zero argument, else cleared. */
    static const uint8_t set[] = { 0x1F, 0, 0, 0, 0 };
    static const uint8_t clear[] = { 0x1F, 0, 0, 1, 0 };
    vf3_motion_script_run(&m, set, sizeof set, &flags, &stop);
    if (m.flags4c != UINT32_C(0x02000000)) return 0;
    vf3_motion_script_run(&m, clear, sizeof clear, &flags, &stop);
    if (m.flags4c != 0) return 0;
    /* 0x1D and 0x1E (0x8C0AF0BA, 0x8C0AF0C2) only step over four bytes. */
    static const uint8_t skip[] = { 0x1D, 0, 0, 9, 0x1E, 0, 0, 9, 0 };
    return vf3_motion_script_run(&m, skip, sizeof skip, &flags, &stop) ==
               VF3_SCRIPT_WAITING && stop == 8 && m.flags4c == 0;
}

static void build(unsigned n)
{
    static const uint16_t frames[] = { 0, 1, 4, 5, 6, 20, 0x7FFF, 0x8000, 0xFFFF };
    uint32_t random = n * 2654435761u + 1u;

    for (unsigned i = 0; i < sizeof fields / sizeof fields[0]; ++i) {
        uint32_t value = mix(&random) ^ (mix(&random) << 16);
        put(actor, fields[i].offset, value, fields[i].bytes);
    }
    /* Frames near each other so every comparison goes both ways. */
    for (unsigned i = 8; i < 13; ++i)
        put(actor, fields[i].offset,
            frames[mix(&random) % (sizeof frames / sizeof frames[0])], 2);
    if (mix(&random) % 4u == 0) put(actor, 0x1BD0, 0, 4);
    if (mix(&random) % 4u == 0) put(actor, 0x1BD4, 0, 4);
    put(actor, 99, mix(&random) % 6u, 1);
    put(actor, 0x1A30, SCRIPT, 4);
    build_script(&random);
    /* The root turn rewrites +16, which shows whether the guest took it. */
    put(actor, 16, 0x12345678u, 4);
    put(globals, 4, mix(&random) % 3u ? 0 : mix(&random) << 12, 4);
    put(globals, 8, mix(&random) % 3u ? 0 : mix(&random) << 12, 4);
}

#define RAM_BASE 0x0C000000u
#define RAM_LEN 0x01000000u
#define HEADER 59

/* One capture file: a 59-word header, then the RAM, a u64 per 32-bit word. */
static int load_snapshot(const char *path, uint8_t *ram, uint32_t *r14, uint32_t *r15)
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
    *r14 = (uint32_t)header[15];
    *r15 = (uint32_t)header[16];
    return done == RAM_LEN;
}

/* The original machine's pass, at 0x8C0AE18A and at the end handler's return.
 * A pass that reaches a command that is not ported is counted apart.  The
 * guest's script pointer must end where the port's run stopped. */
static int run_snapshots(const char *directory)
{
    uint8_t *entry = malloc(RAM_LEN), *leave = malloc(RAM_LEN);
    unsigned checked = 0, commands = 0, unpaired = 0, bad = 0, changed = 0;
    unsigned unported = 0, moved = 0;
    uint8_t seen[256] = { 0 };
    unsigned phases = 0;

    if (!entry || !leave) return 1;
    for (unsigned hit = 0; hit < 100000u; ++hit) {
        char path[512];
        uint32_t actor_at, sp, exit_actor, exit_sp, flags;
        vf3_motion_state port, want, before;

        snprintf(path, sizeof path, "%s/reference_state.bin.8c0ae18c.%06u", directory, hit);
        if (!load_snapshot(path, entry, &actor_at, &sp)) {
            continue; /* every Nth hit was written */
        }
        snprintf(path, sizeof path, "%s/reference_state.bin.8c0af7da.%06u", directory, hit);
        if (!load_snapshot(path, leave, &exit_actor, &exit_sp) ||
            exit_actor != actor_at) {
            ++unpaired;
            continue;
        }
        actor_at = (actor_at & 0x1FFFFFFFu) - RAM_BASE;
        memcpy(actor, entry + actor_at, ACTOR_LEN);
        load(&before);
        port = before;
        const uint32_t script = get(actor, 0x1A30, 4);
        const uint32_t at = (script & 0x1FFFFFFFu) - RAM_BASE;
        memcpy(actor, leave + actor_at, ACTOR_LEN);
        load(&want);
        flags = port.flags72;
        vf3_motion_phase(&port, &flags);
        size_t stop = 0;
        if (at >= RAM_LEN - 0x100u ||
            vf3_motion_script_run(&port, entry + at, 0x100u, &flags, &stop) !=
                VF3_SCRIPT_WAITING) {
            ++unported;
            if (at < RAM_LEN - 0x100u) seen[entry[at + stop]] = 1;
            continue;
        }
        commands += stop != 0;
        if (get(actor, 0x1A30, 4) != script + stop) ++moved;
        vf3_motion_script_end(&port, flags, get(entry, 0x29B864u, 4),
                              get(entry, 0x29B868u, 4));
        ++checked;
        changed += port.flags72 != before.flags72;
        phases |= 1u << (before.phase & 7u);
        if (port.flags0 != want.flags0 || port.flags72 != want.flags72 ||
            port.flags4c != want.flags4c || port.word52 != want.word52 ||
            port.angle != want.angle || port.phase != want.phase ||
            port.flags0 != want.flags0 || get(actor, 0x1A30, 4) != script + stop) {
            if (++bad <= 5u)
                fprintf(stderr, "motion_phase: pass %u: f72 %08x/%08x f4c %08x/%08x phase %u/%u\n",
                        hit, port.flags72, want.flags72, port.flags4c, want.flags4c,
                        port.phase, want.phase);
        }
    }
    printf("motion_phase: %u captured passes, %u differ, %u changed +72, phase mask %02x,"
           " %u ran commands, %u moved, %u unported, %u unpaired - %s\n", checked,
           bad, changed, phases, commands, moved, unported, unpaired,
           bad || !checked ? "FAIL" : "PASS");
    for (unsigned i = 0; i < 256u; ++i)
        if (seen[i]) printf("  unported command %02x\n", i);
    free(entry);
    free(leave);
    return bad || !checked;
}

int main(int argc, char **argv)
{
    if (argc > 2 && !strcmp(argv[1], "--snapshots")) return run_snapshots(argv[2]);

    const char *path = argc > 1 ? argv[1] : "extract/exe/1ST_READ.unsc.bin";
    FILE *file = fopen(path, "rb");
    uint8_t *code = malloc(0x200000u);
    size_t code_size;
    unsigned turned = 0, ran_commands = 0;

    if (!file) {
        fprintf(stderr, "motion_phase: cannot open %s\n", path);
        return 77;
    }
    if (!code) return 1;
    code_size = fread(code, 1, 0x200000u, file);
    fclose(file);

    vf3_family_tail_retry = 1;
    if (!check_stop()) {
        fprintf(stderr, "motion_phase: script stop rules\n");
        return 1;
    }

    for (unsigned n = 0; n < CASES; ++n) {
        vf3_ram_win wins[4] = {
            { code, IMAGE_BASE, (uint32_t)code_size },
            { actor, ACTOR, ACTOR_LEN },
            { globals, GLOBALS, sizeof globals },
            { stack, STACK, STACK_LEN },
        };
        vf3_ram_map map;
        vf3_matrix_state s;
        vf3_motion_state port, want;
        uint32_t flags;
        int turn;

        build(n);
        load(&port);

        memset(&map, 0, sizeof map);
        map.wins = wins;
        map.n = 4;
        memset(stack, 0, sizeof stack);
        put(stack, SP + 4u - STACK, port.frame, 4);
        put(stack, SP + 12u - STACK, SCRIPT, 4);
        put(stack, SP + 24u - STACK, RETURN_PC, 4);
        memset(&s, 0, sizeof s);
        s.v[4] = ACTOR;
        s.v[6] = SP + 4u;
        s.v[14] = ACTOR;
        s.v[15] = SP;
        s.v[16] = RETURN_PC;
        s.v[18] = 0x00040001u;
        s.budget = 100000u;
        /* The root turn calls a helper whose memory is not all supplied; it
         * only changes +16 and +24, which are not compared. */
        const int ran = vf3_matrix_family(ENTRY, &s, &map);
        const uint32_t misses = map.oob;
        if (!ran) {
            fprintf(stderr, "motion_phase: %u: reference failed (pc %08x failed %08x oob %u)\n",
                    n, s.pc, s.failed_pc, map.oob);
            return 1;
        }
        load(&want);

        flags = port.flags72;
        size_t stop;
        vf3_motion_phase(&port, &flags);
        if (vf3_motion_script_run(&port, actor + (SCRIPT - ACTOR), SCRIPT_LEN,
                                  &flags, &stop) != VF3_SCRIPT_WAITING) {
            fprintf(stderr, "motion_phase: %u: script not finished at %u\n",
                    n, (unsigned)stop);
            return 1;
        }
        ran_commands += stop != 0;
        turn = vf3_motion_script_end(&port, flags, get(globals, 4, 4), get(globals, 8, 4));
        turned += (unsigned)turn;
        if (turn != (get(actor, 16, 4) != 0x12345678u)) {
            fprintf(stderr, "motion_phase: %u: turn_root is %d, guest differs\n", n, turn);
            return 1;
        }
        if (misses && !turn) {
            fprintf(stderr, "motion_phase: %u: reference read outside the windows\n", n);
            return 1;
        }

#define SAME(name) \
        if (port.name != want.name) { \
            fprintf(stderr, "motion_phase: %u: " #name " is %08x, want %08x\n", \
                    n, (unsigned)port.name, (unsigned)want.name); \
            return 1; \
        }
        SAME(flags0) SAME(flags72) SAME(flags4c) SAME(word52)
        SAME(angle) SAME(phase) SAME(speed36) SAME(speed44) SAME(word102)
        SAME(word2006)
#undef SAME
    }
    printf("motion_phase: %u differential cases, %u ran commands,"
           " %u turn the root - PASS\n", CASES, ran_commands, turned);
    free(code);
    return 0;
}
