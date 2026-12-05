/* Differential replay of the native ring probe (0x8C0CA6C6) against the retained
 * generated translation (eighth_adapters).  The mirrored-z terrain lookup
 * (0x8C06911C) is a callback double that runs the native flip on the side's own
 * RAM; the flip is itself proved against its readable port by
 * terrain_probe_native_replay.c.  The pool constants are read from the
 * 1ST_READ image, not invented.
 *
 * Contract compared: r8..r16 (callee-saved, sp and pr), fr12..fr15, SR.T, the
 * exit PC and the whole RAM window.  r0-r7 and the other FR registers are
 * caller-saved and not compared. */
#include "fight/matrix_family.h"
#include "fight/readable.h"
#include "fight/family_hooks.h"
#include "fight/readable_fp.h"
#include "ring_probe.h"

/* the readable authority (src/fight/ring_probe.c) */
int vf3_ring_probe_entry(vf3_matrix_state *s, const vf3_ram_map *ram);
#include "terrain_probe.h"
#include "aim_math.h"

#include <stdio.h>
#include <inttypes.h>
#include <stdlib.h>
#include <string.h>

#define BASE  0x0c010000u
#define SIZE  0x2a0000u
#define IMAGE_SIZE 0x120000u
#define FLIP  0x0c06911cu
#define OUT   0x0c240000u       /* the fighter record (r4) */
#define POINTS 0x0c242000u      /* the point table behind +0x138C */
#define SP0   0x0c250000u       /* the entry stack pointer (r15) */
#define PR0   0x0c0c1234u       /* the caller's pr */
#define MODE_ADDR 0x0c29b880u
#define GRID_ADDR 0x0c29beb4u

static const char *image_path = "extract/exe/1ST_READ.unsc.bin";
static unsigned char *g_ram;    /* the generated side's RAM */
static unsigned char *n_ram;    /* the native side's RAM */
static int flip_calls;

static void p32(unsigned char *p, uint32_t at, uint32_t v) { memcpy(p + at - BASE, &v, 4); }
static void pf(unsigned char *p, uint32_t at, float v) { p32(p, at, vf3_aim_ubits(v)); }

/* The generated side reaches the flip through the router; answer it with the
 * native flip on the generated side's RAM, carrying the registers across. */
static int flip_double(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int *handled)
{
    if ((entry & 0x1fffffffu) != (FLIP & 0x1fffffffu)) { *handled = 0; return 0; }
    *handled = 1;
    ++flip_calls;
    vf3_native_aim b;
    memset(&b, 0, sizeof b);
    b.ram = (float *)((vf3_ram_win *)ram->wins)->data;
    b.ram_base = BASE;
    for (int i = 0; i < 16; ++i) {
        b.r[i] = s->v[i];
        b.fr[i] = vf3_aim_fbits(s->v[VF3_REG_FR0 + i]);
    }
    b.pr = s->v[16];
    b.sr = s->v[17];
    b.fpscr = s->v[18];
    vf3_native_terrain_probe_flip(&b);
    for (int i = 0; i < 16; ++i) s->v[i] = b.r[i];
    for (int i = 0; i < 16; ++i) s->v[VF3_REG_FR0 + i] = vf3_aim_ubits(b.fr[i]);
    s->v[16] = b.pr;
    s->v[17] = b.sr;
    s->pc = b.pr;
    return 1;
}

static void fixture(unsigned char *g, int mode, float rx, float ry)
{
    FILE *img = fopen(image_path, "rb");
    if (!img) { fprintf(stderr, "cannot open %s\n", image_path); exit(2); }
    if (fread(g, 1, IMAGE_SIZE, img) != IMAGE_SIZE) { fprintf(stderr, "short image\n"); exit(2); }
    fclose(img);

    g[MODE_ADDR - BASE] = (unsigned char)mode;
    p32(g, GRID_ADDR, 0);                   /* no grid: the flat lookup path */
    pf(g, OUT + 0x430u, rx);
    pf(g, OUT + 0x438u, ry);
    p32(g, OUT + 0x138cu, POINTS);
    for (uint32_t k = 0; k < 16; ++k) p32(g, OUT + 0x185cu + 4u * k, 0xC0DE0000u + k);
    /* the points the two lists name, chosen so the squared length lands below, on and
     * above the 64.0 threshold and inside the 64..80 band (a mutated threshold must show) */
    static const float xz[13][2] = {
        { 0.0f, 8.0f }, { 6.0f, 6.0f }, { 0.0f, 0.0f }, { 9.0f, 0.0f }, { -7.5f, 0.5f },
        { 5.0f, 5.5f }, { 8.5f, 0.0f }, { 0.1f, 7.9f }, { -8.0f, 8.0f }, { 2.0f, 7.5f },
        { 12.0f, 0.5f }, { -3.0f, -7.2f }, { 1.0f, 1.0f },
    };
    for (uint32_t k = 0; k < 256; ++k) {    /* every index a list byte can name */
        const float x = k < 13 ? xz[k][0] : (float)((int)(k * 7u % 13u) - 6) * 3.0f;
        const float z = k < 13 ? xz[k][1] : (float)((int)(k * 5u % 11u) - 5) * 2.0f;
        pf(g, POINTS + 12u * k, x);
        pf(g, POINTS + 12u * k + 8u, z);
    }
    for (uint32_t i = 0; i < 13; ++i) g[0x0c0ea1b0u - BASE + i] = (unsigned char)i;  /* the 13-index list */
    for (uint32_t i = 0; i < 7; ++i) g[0x0c0ea1dau - BASE + i] = (unsigned char)i;   /* the 7-index list */
}

static int run(int mode, uint32_t fpscr, float rx, float ry, int variant)
{
    unsigned char *g = calloc(1, SIZE), *n = calloc(1, SIZE);
    if (!g || !n) exit(2);
    g_ram = g; n_ram = n;
    fixture(g, mode, rx, ry);
    /* the stack frame's saved words and the FR save slots, distinct per side */
    for (int i = 0; i < 16; ++i) p32(g, SP0 - 4u * (uint32_t)(i + 1), 0xA5000000u + (uint32_t)i + (uint32_t)variant * 0x100u);
    memcpy(n, g, SIZE);
    unsigned char *r = calloc(1, SIZE);
    if (!r) exit(2);
    memcpy(r, g, SIZE);

    vf3_ram_win w[1] = {{0}};
    w[0].base = BASE; w[0].len = SIZE; w[0].data = g;
    vf3_ram_map m = {0};
    m.wins = w; m.n = 1;

    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = (float *)n; a.ram_base = BASE;

    for (int i = 0; i < 16; ++i) {
        s.v[i] = a.r[i] = 0x12340000u + (uint32_t)i;
        float fv = (float)i / 8.0f + (float)variant;
        s.v[VF3_REG_FR0 + i] = vf3_aim_ubits(a.fr[i] = fv);
    }
    s.v[4] = a.r[4] = OUT;
    s.v[15] = a.r[15] = SP0;
    s.v[16] = a.pr = PR0;
    s.v[17] = a.sr = 0x60000000u;            /* T clear on entry */
    s.v[18] = a.fpscr = fpscr;
    s.budget = 1000000u;
    s.pc = 0;
    const vf3_matrix_state initial = s;

    vf3_family_override = flip_double;
    flip_calls = 0;
    int ok = vf3_matrix_family(0x0c0ca6c6u, &s, &m);
    vf3_family_override = NULL;

    vf3_native_ring_probe(&a);

    /* the readable port on the same initial state and its own RAM copy */
    vf3_ram_win rw[1] = {{0}};
    rw[0].base = BASE; rw[0].len = SIZE; rw[0].data = r;
    vf3_ram_map rm = {0};
    rm.wins = rw; rm.n = 1;
    vf3_matrix_state q = initial;
    vf3_family_override = flip_double;
    int rok = vf3_ring_probe_entry(&q, &rm);
    vf3_family_override = NULL;
    int rbad = !rok || rm.oob != 0;
    if (!rok || rm.oob) fprintf(stderr, "readable side failed %d oob %u\n", rok, rm.oob);
    if (q.pc != s.pc) { fprintf(stderr, "readable pc %08x %08x\n", q.pc, s.pc); rbad = 1; }
    for (int i = 8; i <= 16; ++i)
        if (q.v[i] != s.v[i]) { fprintf(stderr, "readable r%d %08x %08x\n", i, q.v[i], s.v[i]); rbad = 1; }
    if (q.v[17] != s.v[17]) { fprintf(stderr, "readable sr %08x %08x\n", q.v[17], s.v[17]); rbad = 1; }
    for (int i = 12; i <= 15; ++i)
        if (q.v[VF3_REG_FR0 + i] != s.v[VF3_REG_FR0 + i]) { fprintf(stderr, "readable fr%d\n", i); rbad = 1; }
    if (memcmp(r, g, SIZE)) { fprintf(stderr, "readable ram differs from the generated side\n"); rbad = 1; }
    if (rbad) printf("readable side FAIL mode=%d fpscr=%06x rec=(%g,%g) v=%d\n", mode, fpscr, rx, ry, variant);

    int bad = !ok || m.oob != 0 || flip_calls == 0;
    if (!ok) fprintf(stderr, "generated side failed, pc %08x fail %08x\n", s.pc, s.failed_pc);
    if (m.oob) fprintf(stderr, "generated side out-of-window reads: %u\n", m.oob);
    if (flip_calls == 0) fprintf(stderr, "generated side never reached the lookup\n");

    if (s.pc != a.pr) { fprintf(stderr, "pc %08x %08x\n", s.pc, a.pr); bad = 1; }
    for (int i = 8; i <= 16; ++i)
        if (s.v[i] != a.r[i]) { fprintf(stderr, "r%d %08x %08x\n", i, s.v[i], a.r[i]); bad = 1; }
    if (s.v[17] != a.sr) { fprintf(stderr, "sr %08x %08x\n", s.v[17], a.sr); bad = 1; }
    for (int i = 12; i <= 15; ++i)
        if (s.v[VF3_REG_FR0 + i] != vf3_aim_ubits(a.fr[i])) {
            fprintf(stderr, "fr%d %08x %08x\n", i, s.v[VF3_REG_FR0 + i], vf3_aim_ubits(a.fr[i]));
            bad = 1;
        }
    if (memcmp(g, n, SIZE)) {
        for (size_t i = 0; i < SIZE; ++i)
            if (g[i] != n[i]) { fprintf(stderr, "ram %08x %02x %02x\n", BASE + (unsigned)i, g[i], n[i]); break; }
        bad = 1;
    }
    printf("ring probe mode=%d fpscr=%06x rec=(%g,%g) v=%d %s\n", mode, fpscr, rx, ry, variant,
           bad ? "FAIL" : "match");
    free(g); free(n); free(r);
    return bad || rbad;
}

static int read_capture(const char *directory, const char *suffix, void *data, size_t size)
{
    char path[1024];
    const int length = snprintf(path, sizeof path, "%s/f_0c0ca6c6.%s", directory, suffix);
    if (length < 0 || (size_t)length >= sizeof path)
        return 0;
    FILE *file = fopen(path, "rb");
    if (!file) {
        fprintf(stderr, "cannot open %s\n", path);
        return 0;
    }
    const int ok = fread(data, 1, size, file) == size && fgetc(file) == EOF;
    fclose(file);
    return ok;
}

static int replay_st0c(const char *directory)
{
    enum { actor_base = 0x0c1fefe4, actor_bytes = 0x4800, cli_base = 0x0c260000 };
    unsigned char *ram = calloc(1, SIZE);
    if (!ram)
        return 2;
    unsigned char expected[actor_bytes];
    const char *cli_name = "extract/gamedata/ST0C.CLI";
    FILE *cli = fopen(cli_name, "rb");
    FILE *image = fopen(image_path, "rb");
    const size_t capacity = SIZE - (cli_base - BASE);
    const size_t size = cli ? fread(ram + cli_base - BASE, 1, capacity, cli) : 0;
    const size_t image_bytes = image ? fread(ram, 1, IMAGE_SIZE, image) : 0;
    if (cli) fclose(cli);
    if (image) fclose(image);
    vf3_native_aim aim = {.ram = (float *)ram, .ram_base = BASE, .ram_bytes = SIZE};
    const uint32_t grid = vf3_aim_u32(&aim, cli_base);
    if (image_bytes != IMAGE_SIZE || size == capacity || size < 4 + 4096 || grid != 0x18) {
        fprintf(stderr, "cannot load the retail image and %s\n", cli_name);
        free(ram);
        return 2;
    }
    p32(ram, 0x0c113a0cu, cli_base);
    p32(ram, GRID_ADDR, cli_base + grid);
    ram[MODE_ADDR - BASE] = 12;

    char path[1024];
    const int length = snprintf(path, sizeof path, "%s/f_0c0ca6c6.txt", directory);
    FILE *registers = length > 0 && (size_t)length < sizeof path ? fopen(path, "r") : NULL;
    if (!registers) {
        fprintf(stderr, "cannot open the Flycast register capture in %s\n", directory);
        free(ram);
        return 2;
    }

    int result = 0;
    unsigned sample = 0;
    uint32_t words[74];
    int field;
    while ((field = fscanf(registers, "%" SCNx32, &words[0])) == 1) {
        size_t i = 1;
        for (; i < sizeof words / sizeof words[0]; ++i)
            if (fscanf(registers, "%" SCNx32, &words[i]) != 1)
                break;
        char before[32], after[32];
        snprintf(before, sizeof before, "ram%u.bin", sample);
        snprintf(after, sizeof after, "exitram%u.bin", sample);
        const uint32_t actor = words[4];
        if (i != sizeof words / sizeof words[0] || actor < actor_base ||
            actor - actor_base > actor_bytes - 0x2258 ||
            !read_capture(directory, before, ram + actor_base - BASE, actor_bytes) ||
            !read_capture(directory, after, expected, actor_bytes)) {
            fprintf(stderr, "incomplete Flycast ring sample %u\n", sample);
            result = 2;
            break;
        }
        memcpy(aim.r, words, sizeof aim.r);
        aim.r[15] = SP0;
        aim.pr = words[16];
        aim.sr = words[17];
        aim.fpscr = words[18];
        for (unsigned j = 0; j < 16; ++j)
            aim.fr[j] = vf3_aim_fbits(words[21 + j]);
        vf3_native_ring_probe(&aim);
        const int different = memcmp(ram + actor_base - BASE, expected, actor_bytes) != 0;
        printf("ST0C Flycast ring probe actor %08" PRIx32 ": %s\n", actor,
               different ? "FAIL" : "match");
        result |= different;
        ++sample;
    }
    if (field == 0 || ferror(registers)) {
        fprintf(stderr, "invalid register capture in %s\n", directory);
        result = 2;
    }
    fclose(registers);
    free(ram);
    return sample ? result : 2;
}

int main(int argc, char **argv)
{
    if (argc == 3 && !strcmp(argv[1], "--st0c"))
        return replay_st0c(argv[2]);
    if (argc > 1) image_path = argv[1];
    static const int modes[] = { 15, 4, 1, 0, 3, 7 };
    static const float recs[][2] = { { 0.5f, -1.25f }, { 9.0f, 6.5f }, { -13.5f, 2.0f } };
    static const uint32_t fpscrs[] = { 0x40001u, 0x240001u };
    int bad = 0;
    for (size_t fi = 0; fi < sizeof fpscrs / sizeof fpscrs[0]; ++fi)
        for (size_t mi = 0; mi < sizeof modes / sizeof modes[0]; ++mi)
            for (size_t ri = 0; ri < sizeof recs / sizeof recs[0]; ++ri)
                bad |= run(modes[mi], fpscrs[fi], recs[ri][0], recs[ri][1], (int)ri);
    printf("%s\n", bad ? "ring probe: FAIL" : "ring probe: all match");
    return bad;
}
