/* body_push_replay.c - src/native/body_push.c against the retained translation
 * of 0x8C07413E over random fighter states, and with --snapshots against frames
 * captured from the original machine.
 *
 * Usage: vf3bodypush [snapshot]            (exit 77 = no snapshot)
 *        vf3bodypush --snapshots <directory with in/ and out/> */
#include "fight_push.h"
#include "body_push.h"

#include "fight/matrix_family.h"
#include "snapshot_ram.h"

#include <stdlib.h>

extern int vf3_family_tail_retry;

#define ENTRY 0x0C07413Eu
#define RETURN_PC 0x0C073A2Cu
#define ACTOR_LEN 0x2400u
#define CASES 200000u
/* Saved registers (44) and the routine's own frame (60). */
#define FRAME 104u

static uint32_t physical(uint32_t a) { return (a & 0x1FFFFFFFu) - RAM_BASE; }

static float getf(uint32_t a)
{
    const uint32_t u = get(a, 4);
    float f;
    memcpy(&f, &u, 4);
    return f;
}

static void putf(uint32_t a, float f)
{
    uint32_t u;
    memcpy(&u, &f, 4);
    put(a, u, 4);
}

static void load(vf3_push_fighter *f, uint32_t a)
{
    memset(f, 0, sizeof *f);
    f->state = get(a, 4);
    f->flags56 = get(a + 56, 4);
    f->flags72 = get(a + 72, 4);
    f->flags76 = get(a + 76, 4);
    f->profile = get(a + 0x1A04, 4);
    f->weight_byte = (uint8_t)get(a + 0x2277, 1);
    f->body_x = getf(a + 0x430);
    f->body_z = getf(a + 0x438);
    for (unsigned i = 0; i < 3; ++i) f->push[i] = getf(a + 0x13A8 + 4 * i);
}

static void load_contact(vf3_push_contact *c, uint32_t at)
{
    c->count = (int8_t)get(at + 52, 1);
    c->distance = getf(at + 48);
    c->direction[0] = getf(at + 56);
    c->direction[1] = getf(at + 60);
}

static int compare(const char *what, unsigned id, const vf3_push_fighter *a,
                   const vf3_push_fighter *b, const vf3_push_contact *c,
                   uint32_t a_at, uint32_t b_at, uint32_t result)
{
    vf3_push_fighter wa, wb;
    vf3_push_contact wc;
    load(&wa, a_at);
    load(&wb, b_at);
    load_contact(&wc, result);
    if (!memcmp(a->push, wa.push, sizeof wa.push) &&
        !memcmp(b->push, wb.push, sizeof wb.push) &&
        !memcmp(c->direction, wc.direction, sizeof wc.direction))
        return 0;
    fprintf(stderr, "%s %u: n %d a %g %g %g/%g %g %g b %g %g %g/%g %g %g dir %g %g/%g %g\n",
            what, id, c->count,
            a->push[0], a->push[1], a->push[2], wa.push[0], wa.push[1], wa.push[2],
            b->push[0], b->push[1], b->push[2], wb.push[0], wb.push[1], wb.push[2],
            c->direction[0], c->direction[1], wc.direction[0], wc.direction[1]);
    return 1;
}

static int run(uint32_t sp, uint32_t result, uint32_t a, uint32_t b)
{
    vf3_ram_win win = { ram, RAM_BASE, RAM_LEN };
    vf3_ram_map map;
    vf3_matrix_state s;

    memset(&map, 0, sizeof map);
    map.wins = &win;
    map.n = 1;
    memset(&s, 0, sizeof s);
    s.v[4] = result;
    s.v[5] = a;
    s.v[6] = b;
    s.v[15] = sp;
    s.v[16] = RETURN_PC;
    s.v[18] = 0x00040001u;
    s.budget = 2000000u;
    return vf3_matrix_family(ENTRY, &s, &map) && !map.oob;
}

/* A flag word, mostly made of the bits the routine tests. */
static uint32_t flags(uint32_t *r, const uint32_t *bits, unsigned count)
{
    uint32_t value = 0;
    const unsigned density = mix(r) % 4u;
    if (density == 3u) value = mix(r) ^ (mix(r) << 16);
    for (unsigned i = 0; i < count; ++i)
        if (mix(r) % 8u < density) value |= bits[i];
    return value;
}

static void scramble(uint32_t a, uint32_t *r)
{
    static const uint32_t state[] = { 0x20000u };
    static const uint32_t f56[] = { 0x10u, 0x20u };
    static const uint32_t f72[] = { 4u, 0x100u, 0x200u, 0x1000u, 0x2000u, 0x8000u,
        0x10000u, 0x20000u, 0x200000u, 0x800000u, 0x4000000u, 0x8000000u,
        0x20000000u };
    static const uint32_t f76[] = { 32u, 64u, 0x40000u, 0x1000000u };
    static const uint32_t profile[] = { 0x800000u, 0x4000000u };
    put(a, flags(r, state, 1), 4);
    put(a + 56, flags(r, f56, 2), 4);
    put(a + 72, flags(r, f72, 13), 4);
    put(a + 76, flags(r, f76, 4), 4);
    put(a + 0x1A04, flags(r, profile, 2), 4);
    put(a + 0x2277, mix(r) % 3u ? 64u : mix(r) & 63u, 1);
    putf(a + 0x430, (float)((int)(mix(r) % 4001u) - 2000) / 1111.0f);
    putf(a + 0x438, (float)((int)(mix(r) % 4001u) - 2000) / 977.0f);
    for (unsigned i = 0; i < 3; ++i)
        putf(a + 0x13A8 + 4 * i, (float)(mix(r) % 100u) / 997.0f);
}

static int random_states(const char *path)
{
    uint32_t sp = 0, random = 17u;
    unsigned checked = 0, bad = 0;

    if (!load_snapshot(path, &sp)) {
        fprintf(stderr, "body_push: cannot load %s\n", path);
        return 77;
    }
    sp = (sp & 0x1FFFFFFFu) - 0x100u;
    const uint32_t first = get(0x0C29BB94u, 4), second = get(0x0C29BB98u, 4);
    const uint32_t result = sp + 0x20u;
    static uint8_t clean[2][ACTOR_LEN];
    memcpy(clean[0], ram + physical(first), ACTOR_LEN);
    memcpy(clean[1], ram + physical(second), ACTOR_LEN);
    put(0x0C29BCC0u, 0u, 4);

    for (unsigned n = 0; n < CASES; ++n) {
        memcpy(ram + physical(first), clean[0], ACTOR_LEN);
        memcpy(ram + physical(second), clean[1], ACTOR_LEN);
        scramble(first, &random);
        scramble(second, &random);
        const unsigned kind = mix(&random) % 8u;
        const int count = kind == 0 ? 0 : kind < 5 ? (int)(mix(&random) % 8u) + 1
                          : kind < 7 ? (int)(mix(&random) % 60u) : (int)(mix(&random) % 256u);
        put(result + 52u, (uint32_t)count, 1);
        putf(result + 48u, (float)(mix(&random) % 3000u) / 3000.0f);
        putf(result + 56u, (float)((int)(mix(&random) % 2001u) - 1000) / 1000.0f);
        putf(result + 60u, (float)((int)(mix(&random) % 2001u) - 1000) / 1000.0f);

        vf3_push_fighter a, b;
        vf3_push_contact contact;
        load(&a, first);
        load(&b, second);
        load_contact(&contact, result);
        if (!run(sp, result, first, second)) {
            fprintf(stderr, "body_push %u: no reference\n", n);
            return 1;
        }
        /* The wall distances are whatever the translation's frame holds. */
        vf3_body_push(&a, &b, &contact, getf(sp - FRAME + 36u), getf(sp - FRAME + 28u));
        ++checked;
        if (compare("body_push", n, &a, &b, &contact, first, second, result) &&
            ++bad > 8u)
            break;
    }
    printf("body_push: %u states, %u differ - %s\n", checked, bad, bad ? "FAIL" : "PASS");
    return bad ? 1 : 0;
}

#define SCAN 0x0C073AACu
#define SCAN_CASES 20000u
/* The two point lists of each fighter, in free RAM above the stack. */
static void load_body(vf3_body *body, uint32_t a)
{
    const uint32_t now = get(a + 0x138C, 4), before = get(a + 0x1390, 4);
    const uint8_t *image = ram + physical(0x0C010000u);
    vf3_body_shape(body, image, get(a + 97, 1), get(a, 4), get(a + 76, 4),
                   get(a + 0x1A04, 4), (uint8_t)get(a + 0x1A20, 1));
    for (unsigned i = 0; i < VF3_BODY_POINTS; ++i)
        for (unsigned k = 0; k < 3; ++k) {
            body->now[i][k] = getf(now + 12 * i + 4 * k);
            body->before[i][k] = getf(before + 12 * i + 4 * k);
        }
}

static float near_body(uint32_t *r, float spread)
{
    return (float)((int)(mix(r) % 2001u) - 1000) / 1000.0f * spread;
}

static int random_bodies(const char *path)
{
    uint32_t sp = 0, random = 91u;
    unsigned touching = 0, bad = 0;

    if (!load_snapshot(path, &sp)) return 77;
    sp = (sp & 0x1FFFFFFFu) - 0x100u;
    const uint32_t first = get(0x0C29BB94u, 4), second = get(0x0C29BB98u, 4);
    const uint32_t result = sp + 0x20u;
    put(0x0C29BCC0u, 0u, 4);

    for (unsigned n = 0; n < SCAN_CASES; ++n) {
        const float spread = (float)(1u + mix(&random) % 20u) / 10.0f;
        const uint32_t both[2] = { first, second };
        for (unsigned f = 0; f < 2; ++f) {
            const uint32_t a = both[f];
            const uint32_t now = get(a + 0x138C, 4), before = get(a + 0x1390, 4);
            for (unsigned i = 0; i < 3u * VF3_BODY_POINTS; ++i) {
                const float at = near_body(&random, spread);
                putf(now + 4 * i, at);
                putf(before + 4 * i, mix(&random) % 4u ? at + near_body(&random, 0.2f) : at);
            }
            put(a, mix(&random) & 1u ? 0x00800000u : 0u, 4);
            put(a + 76, mix(&random) & 1u ? 32u : 0u, 4);
            put(a + 0x1A04, mix(&random) & 1u ? 0x00800000u : 0u, 4);
            put(a + 0x1A20, mix(&random) % 40u, 1);
            put(a + 97, mix(&random) % 12u, 1);
            put(a + 0x1560, 0u, 1);
        }
        static vf3_body bodies[2];
        load_body(&bodies[0], first);
        load_body(&bodies[1], second);
        vf3_push_contact contact = { 0 };
        vf3_body_overlap(&bodies[0], &bodies[1], &contact);

        vf3_ram_win win = { ram, RAM_BASE, RAM_LEN };
        vf3_ram_map map;
        vf3_matrix_state s;
        memset(&map, 0, sizeof map);
        map.wins = &win;
        map.n = 1;
        memset(&s, 0, sizeof s);
        s.v[4] = result;
        s.v[5] = first;
        s.v[6] = second;
        s.v[15] = sp;
        s.v[16] = RETURN_PC;
        s.v[18] = 0x00040001u;
        s.budget = 2000000u;
        if (!vf3_matrix_family(SCAN, &s, &map) || map.oob) {
            fprintf(stderr, "scan %u: no reference\n", n);
            return 1;
        }
        touching += contact.count != 0;
        const float want = getf(result + 48);
        if ((contact.count != (int8_t)get(result + 52, 1) ||
             memcmp(&contact.distance, &want, 4)) && ++bad <= 8u)
            fprintf(stderr, "scan %u: %d %.9g, want %d %.9g\n", n, contact.count,
                    contact.distance, (int8_t)get(result + 52, 1), want);
    }
    printf("body_scan: %u states (%u touching), %u differ - %s\n", SCAN_CASES,
           touching, bad, bad || !touching ? "FAIL" : "PASS");
    return bad || !touching;
}

/* The port's side: two bodies on top of each other move apart along the line
 * between their hips, and are left alone while a recorded throw places them. */
static int wiring(void)
{
    static vf3_fight_push push;
    static vf3_native_fight fight;
    static vf3_motion_state state[2];
    const vf3_motion_state *const states[2] = { &state[0], &state[1] };
    float points[2][VF3_BODY_POINTS][3], center[2][3] = { { 0 } };
    static const vf3_native_throw_path path;
    const uint8_t *image = ram + physical(0x0C010000u);
    unsigned bad = 0;

    center[0][0] = -0.3f;
    center[1][0] = 0.3f;
    for (unsigned f = 0; f < 2; ++f)
        for (unsigned i = 0; i < VF3_BODY_POINTS; ++i) {
            points[f][i][0] = center[f][0] * 0.2f;
            points[f][i][1] = 1.0f + 0.01f * (float)i;
            points[f][i][2] = 0.001f * (float)f;
        }
    fight.player.x = fight.cpu.x = 0.5f;
    fight.player.depth = fight.cpu.depth = 0.5f;
    /* As in retail, points that have not moved against each other do not
     * touch, so the second frame shifts one body a little. */
    for (unsigned tick = 0; tick < 2; ++tick) {
        for (unsigned i = 0; tick && i < VF3_BODY_POINTS; ++i)
            points[1][i][1] += 0.01f;
        if (vf3_fight_push_step(&push, image, RAM_LEN / 2, &fight,
                                (const float (*)[VF3_BODY_POINTS][3])points,
                                (const float (*)[3])center, states) != 0)
            return 1;
    }
    bad += !(fight.player.x < 0.5f) || !(fight.cpu.x > 0.5f);
    bad += fight.player.depth != 0.5f || fight.cpu.depth != 0.5f;
    bad += !(push.body[0].now[0][0] < points[0][0][0]);

    const float x = fight.player.x;
    fight.player.throw_path = &path;
    vf3_fight_push_step(&push, image, RAM_LEN / 2, &fight,
                        (const float (*)[VF3_BODY_POINTS][3])points,
                        (const float (*)[3])center, states);
    bad += fight.player.x != x;
    bad += vf3_fight_push_step(&push, image, 16u, &fight,
                               (const float (*)[VF3_BODY_POINTS][3])points,
                               (const float (*)[3])center, states) != -1;
    printf("body_wiring: %u wrong - %s\n", bad, bad ? "FAIL" : "PASS");
    return bad != 0;
}

static int captured(const char *directory)
{
    unsigned checked = 0, pushed = 0, bad = 0;
    for (unsigned n = 316u; n < 316u + 2u * 200u; n += 2u) {
        char before[600], after[600];
        uint32_t sp = 0;
        uint64_t header[SNAPSHOT_HEADER];
        snprintf(before, sizeof before, "%s/in/reference_state.bin.%06u", directory, n);
        snprintf(after, sizeof after, "%s/out/reference_state.bin.%06u", directory, n);
        FILE *file = fopen(before, "rb");
        if (!file) break;
        const int got = fread(header, 8, SNAPSHOT_HEADER, file) == SNAPSHOT_HEADER;
        fclose(file);
        if (!got || !load_snapshot(before, &sp)) break;
        const uint32_t result = (uint32_t)header[5];
        const uint32_t a_at = (uint32_t)header[6], b_at = (uint32_t)header[7];
        vf3_push_fighter a, b;
        vf3_push_contact contact;
        load(&a, a_at);
        load(&b, b_at);
        load_contact(&contact, result);
        static vf3_body bodies[2];
        vf3_push_contact scanned = { 0 };
        load_body(&bodies[0], a_at);
        load_body(&bodies[1], b_at);
        vf3_body_overlap(&bodies[0], &bodies[1], &scanned);
        if (scanned.count != contact.count ||
            memcmp(&scanned.distance, &contact.distance, 4)) {
            fprintf(stderr, "frame %u: scan %d %.9g, want %d %.9g\n", n, scanned.count,
                    scanned.distance, contact.count, contact.distance);
            ++bad;
        }
        vf3_body_push(&a, &b, &contact, 0.0f, 0.0f);
        if (!load_snapshot(after, &sp)) break;
        ++checked;
        pushed += a.push[0] != 0.0f || b.push[0] != 0.0f;
        if (compare("frame", n, &a, &b, &contact, a_at, b_at, result) && ++bad > 8u)
            break;
    }
    printf("body_push: %u captured frames (%u pushing), %u differ - %s\n", checked,
           pushed, bad, bad || !checked ? "FAIL" : "PASS");
    return bad || !checked;
}

int main(int argc, char **argv)
{
    ram = malloc(RAM_LEN);
    if (!ram) return 1;
    vf3_family_tail_retry = 1;
    if (argc > 2 && !strcmp(argv[1], "--snapshots")) return captured(argv[2]);
    const char *snapshot = argc > 1 ? argv[1] : DEFAULT_SNAPSHOT;
    const int push = random_states(snapshot);
    if (push) return push;
    const int bodies = random_bodies(snapshot);
    return bodies ? bodies : wiring();
}
