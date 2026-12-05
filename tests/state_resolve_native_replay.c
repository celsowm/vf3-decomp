/* Differential replay of the native fight-state resolver (0x8C08E68C,
 * src/native/state_resolve.c) against the retained generated body
 * (fight_adapters_1.c), run through the default matrix-family router.
 *
 * The guest side runs the generated body, which calls the correction helper
 * 0x8C09553C (the generated rot_pair) and, through it, the generated sine and
 * cosine leaves.  The native side calls vf3_native_state_resolve, which calls
 * the native vf3_native_rot_pair.  Both sides read the literal pool, the two
 * tables and the records from RAM; the pool and the sine/cosine pools live in
 * the 1ST_READ image, so the image is loaded (the same image the native leaves
 * read) and the tables/records/output are laid out above it.
 *
 * Compared (the contract the caller can observe): r8..r15, pr (the return
 * address), FR12..FR15, the SR T bit, the exit PC, the out-of-window counter and
 * the whole RAM window.  r0..r7 and FR0..FR11 are caller-saved scratch. */
#include "fight/matrix_family.h"
#include "fight/readable.h"
#include "state_resolve.h"
#include "aim_math.h"
#include "fight_camera.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C08E68Cu
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)   /* where the image sits in the buffer */
#define IMG_LEN   0x120000u
#define STACK_TOP 0x0C108000u
#define FPSCR     0x00240001u

/* where things live (above the image, zero-initialised) */
#define TBL_BASE  0x0C29B000u
#define V_TABLE   0x0C29BB84u
#define V_TABLE2  0x0C29BCC4u
#define REC_A     0x0C210000u
#define REC_B     0x0C212000u
#define OUT       0x0C214000u
#define OUT_LEN   0xd0u

/* the values the image's pool holds (checked against extract/exe) */
#define V_MASK_HI    0x08000000u
#define V_MASK_LO    0x04000000u
#define V_ROW_452    452u
#define V_ROW_456    456u
#define V_OFF_6340   6340u
#define V_OFF_6660   6660u
#define V_BIT_8192   8192u

/* the records' fixed fields */
#define A_W6660 0x84800000u
#define A_H6672 0x0028u
#define A_H5268 0xc0f7u
#define A_H3E   9u
#define B_W6660 0x8c800000u
#define B_H6672 0x0040u
#define B_H5268 0x40f7u
#define B_H3E   9u

static const float A_SRC[3][3] = {
    { 1.0f, 2.0f, 3.0f }, { 4.0f, 5.0f, 6.0f }, { 7.0f, 8.0f, 9.0f },
};
static const float B_SRC[3][3] = {
    { 11.0f, 12.0f, 13.0f }, { 14.0f, 15.0f, 16.0f }, { 17.0f, 18.0f, 19.0f },
};

struct scenario {
    const char *name;
    uint32_t out_flags;
    uint32_t a_flags, a_count, a_6340;
    uint32_t b_flags, b_count, b_6340;
};

static void p32(unsigned char *g, uint32_t a, uint32_t v)
{
    unsigned char *p = g + (a - BASE);
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
    p[2] = (unsigned char)(v >> 16); p[3] = (unsigned char)(v >> 24);
}
static void p16(unsigned char *g, uint32_t a, uint16_t v)
{
    unsigned char *p = g + (a - BASE);
    p[0] = (unsigned char)v; p[1] = (unsigned char)(v >> 8);
}
static void pf(unsigned char *g, uint32_t a, float f)
{
    uint32_t u; memcpy(&u, &f, 4); p32(g, a, u);
}

static float gf(const unsigned char *g, uint32_t address)
{
    float value;
    memcpy(&value, g + (address - BASE), sizeof value);
    return value;
}

static void load_image(unsigned char *buf)
{
    FILE *f = fopen("extract/exe/1ST_READ.unsc.bin", "rb");
    if (!f) { fprintf(stderr, "image absent: extract/exe/1ST_READ.unsc.bin\n"); exit(2); }
    if (fread(buf + IMG_OFF, 1, IMG_LEN, f) != IMG_LEN) { fprintf(stderr, "image short\n"); exit(2); }
    fclose(f);
}

/* the output struct's gap the guest never writes (filled so a wider store shows) */
#define GAP_OFF 0x5cu
#define GAP_LEN 20u
static void fill_gap(unsigned char *g, uint32_t off)
{
    for (uint32_t i = 0; i < GAP_LEN; ++i) g[off + i] = (unsigned char)(0xa0u + i);
}

static void build_record(unsigned char *g, uint32_t off, uint32_t flags, uint32_t count,
                         uint32_t w6340, uint32_t w6660, uint32_t h6672,
                         uint32_t h5268, uint32_t h3e, const float src[3][3])
{
    p32(g, off + 0x48u, flags);
    p32(g, off + 0x4cu, count);
    p32(g, off + 6340u, w6340);
    p32(g, off + 6660u, w6660);
    p16(g, off + 6672u, (uint16_t)h6672);
    p16(g, off + 5268u, (uint16_t)h5268);
    p16(g, off + 0x3eu, (uint16_t)h3e);
    for (unsigned i = 0; i < 3; ++i) {
        pf(g, off + 0x10u + 4u * i, src[0][i]);
        pf(g, off + 1072u + 4u * i, src[1][i]);
        pf(g, off + 496u + 4u * i, src[2][i]);
    }
}

static void setup(unsigned char *g, const struct scenario *sc)
{
    memset(g, 0, SIZE);
    load_image(g);

    /* the two tables (the image's pool names them) */
    p32(g, V_TABLE + 16u, REC_A);
    p32(g, V_TABLE + 20u, REC_B);
    p32(g, V_TABLE2 + V_ROW_452, REC_A);
    p32(g, V_TABLE2 + V_ROW_456, REC_B);

    /* the two records */
    build_record(g, REC_A, sc->a_flags, sc->a_count, sc->a_6340,
                 A_W6660, A_H6672, A_H5268, A_H3E, A_SRC);
    build_record(g, REC_B, sc->b_flags, sc->b_count, sc->b_6340,
                 B_W6660, B_H6672, B_H5268, B_H3E, B_SRC);

    /* the output struct's flag word and its gap */
    p32(g, OUT + 48u, sc->out_flags);
    fill_gap(g, (OUT - BASE) + GAP_OFF);
    (void)V_OFF_6340; (void)V_OFF_6660; (void)V_BIT_8192; (void)V_MASK_HI; (void)V_MASK_LO;
}

static int run(const struct scenario *c)
{
    unsigned char *g = malloc(SIZE), *n = malloc(SIZE);
    if (!g || !n) exit(2);
    setup(g, c);
    memcpy(n, g, SIZE);

    vf3_ram_win w[1] = {{0}};
    w[0].base = BASE; w[0].len = SIZE; w[0].data = g;
    vf3_ram_map m = {0};
    m.wins = w; m.n = 1;

    /* guest: the generated body through the router (real helper chain) */
    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < 37; ++i) s.v[i] = 0x76543210u + (uint32_t)i;
    s.v[4] = OUT;
    s.v[15] = STACK_TOP;
    s.v[16] = RETURN_PC;
    s.v[17] = 0x301u;                 /* sr, T set */
    s.v[18] = FPSCR;
    s.v[21] = 0x40400000u;            /* fr0 = 3.0f */
    s.budget = 4000000u;
    vf3_family_override = NULL;
    const int ok = vf3_matrix_family(ENTRY, &s, &m);
    if (!ok || m.oob) {
        fprintf(stderr, "  %s: guest run failed (ok=%d oob=%u)\n", c->name, ok, m.oob);
        free(g); free(n);
        return 1;
    }

    /* native: the port on its own RAM copy */
    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = (float *)n; a.ram_base = BASE;
    for (int i = 0; i < 16; ++i) a.r[i] = 0x76543210u + (uint32_t)i;
    a.r[4] = OUT;
    a.r[15] = STACK_TOP;
    a.pr = a.r[16] = RETURN_PC;
    a.sr = 0x301u;
    a.fpscr = FPSCR;
    for (int i = 0; i < 16; ++i) a.fr[i] = vf3_aim_fbits(s.v[21 + i]);
    a.fr[0] = 3.0f;
    vf3_native_state_resolve(&a);

    int bad = 0;
    for (int i = 8; i < 16; ++i) {
        if (a.r[i] != s.v[i]) {
            if (bad < 8) fprintf(stderr, "  %s: r%d native %08x guest %08x\n", c->name, i, a.r[i], s.v[i]);
            bad++;
        }
    }
    for (int i = 12; i < 16; ++i) {
        uint32_t nu = vf3_aim_ubits(a.fr[i]);
        if (nu != s.v[21 + i]) {
            if (bad < 8) fprintf(stderr, "  %s: fr%d native %08x guest %08x\n", c->name, i, nu, s.v[21 + i]);
            bad++;
        }
    }
    if ((a.sr & 1u) != (s.v[17] & 1u)) {
        if (bad < 8) fprintf(stderr, "  %s: SR.T native %u guest %u\n", c->name, a.sr & 1u, s.v[17] & 1u);
        bad++;
    }
    if (a.pr != RETURN_PC || s.pc != RETURN_PC) {
        fprintf(stderr, "  %s: exit pc native %08x guest %08x\n", c->name, a.pr, s.pc);
        bad++;
    }
    if (memcmp(g, n, SIZE) != 0) {
        for (uint32_t off = 0; off < SIZE; ++off) {
            if (g[off] != n[off]) {
                if (bad < 8) fprintf(stderr, "  %s: RAM %08x native %02x guest %02x\n", c->name, BASE + off, n[off], g[off]);
                bad++;
                break;
            }
        }
    }
    vf3_camera_actor actors[2] = {
        {.flags = c->a_flags, .traits = c->a_6340, .state = c->a_count,
         .correction_angle = (int16_t)A_H5268},
        {.flags = c->b_flags, .traits = c->b_6340, .state = c->b_count,
         .correction_angle = (int16_t)B_H5268}
    };
    const float (*sources[])[3] = {A_SRC, B_SRC};
    for (unsigned actor = 0; actor < 2; ++actor) {
        memcpy(actors[actor].position, sources[actor][0], sizeof actors[actor].position);
        memcpy(actors[actor].attachment_10, sources[actor][1], sizeof actors[actor].attachment_10);
        memcpy(actors[actor].attachment_1, sources[actor][2], sizeof actors[actor].attachment_1);
    }
    if (c->out_flags & 0x40u)
        actors[1] = actors[0];
    else if (c->out_flags & 0x180u)
        actors[0] = actors[1];
    float anchors[2][3];
    vf3_native_camera_anchors(actors, c->out_flags, anchors);
    for (unsigned actor = 0; actor < 2; ++actor) {
        for (unsigned axis = 0; axis < 3; ++axis) {
            const float expected = gf(g, OUT + 0x7cu + actor * 0x48u + axis * 4u);
            if (fabsf(anchors[actor][axis] - expected) > 0.000003f) {
                fprintf(stderr, "  %s: anchor %u axis %u got %.9g expected %.9g\n",
                        c->name, actor, axis, anchors[actor][axis], expected);
                ++bad;
            }
        }
    }
    free(g); free(n);
    if (bad) { printf("%s: FAIL (%d)\n", c->name, bad); return 1; }
    printf("%s: match\n", c->name);
    return 0;
}

static int check_profiles(void)
{
    unsigned char *g = calloc(1, SIZE);
    if (!g)
        return 1;
    load_image(g);
    vf3_ram_win w = {.base = BASE, .len = SIZE, .data = g};
    vf3_ram_map m = {.wins = &w, .n = 1};
    static const unsigned fields[] = {
        0xa0, 0xe8, 0x130, 0x178, 0x1b4, 0x1c0, 0x21c, 0x224, 0x228
    };
    const float weight = .064f;
    unsigned cases = 0;
    for (unsigned stage = 0; stage < 16; ++stage) {
        for (unsigned bank = 0; bank < 3; ++bank) {
            for (unsigned requested = 0; requested < 4; ++requested) {
                const uint32_t camera_flags = bank == 1 ? 16u : 0u;
                const uint32_t common = bank == 2 ? 0u : 4u;
                const vf3_camera_profile_actor actors[2] = {
                    {.flags = requested ? 0x2000u : 0u, .frame = 80, .previous_frame = 16},
                    {0}
                };
                p32(g, 0x0c29b880u, stage);
                p32(g, OUT + 0x30u, camera_flags);
                p32(g, OUT + 0x34u, common);
                p32(g, OUT + 0x38u, common);
                p32(g, OUT + 0x3cu, actors[0].flags);
                p16(g, OUT + 0x54u, actors[0].frame);
                p16(g, OUT + 0x56u, actors[0].previous_frame);
                p32(g, OUT + 0x1d4u, requested ? requested : 3u);
                p32(g, OUT + 0x1d8u, actors[0].previous_flags);
                p32(g, OUT + 0x1dcu, 0);
                pf(g, OUT + 0x1e0u, weight);
                for (unsigned j = 0; j < sizeof fields / sizeof fields[0]; ++j)
                    pf(g, OUT + fields[j], .25f);
                vf3_matrix_state guest = {0};
                guest.v[4] = OUT;
                guest.v[15] = STACK_TOP;
                guest.v[16] = RETURN_PC;
                guest.v[18] = FPSCR;
                guest.budget = 4000000u;
                m.oob = 0;
                if (!vf3_matrix_family(0x0c0906b6u, &guest, &m) || m.oob || guest.pc != RETURN_PC) {
                    fprintf(stderr, "camera profile guest run failed at %08x\n", guest.pc);
                    free(g);
                    return 1;
                }
                vf3_camera_profile profile = {{.25f,.25f}, .25f,.25f,.25f,.25f,.25f,.25f,.25f};
                unsigned style = requested ? requested : 3u;
                vf3_native_camera_adjust_profile(&profile, (uint8_t)stage,
                    camera_flags, common, actors, 0, &style, weight);
                const float actual[] = {
                    profile.anchor_radius[0], profile.anchor_radius[1], profile.eye_radius,
                    profile.target_radius, profile.orbit_deadband, profile.orbit_speed_scale,
                    profile.eye_height_offset, profile.height_base, profile.minimum_distance
                };
                uint32_t guest_style;
                memcpy(&guest_style, g + (OUT - BASE + 0x1d4u), sizeof guest_style);
                for (unsigned j = 0; j < sizeof fields / sizeof fields[0]; ++j) {
                    if (style != guest_style || fabsf(actual[j] - gf(g, OUT + fields[j])) > 0.000001f) {
                        fprintf(stderr, "camera profile stage %u bank %u style %u/%u field %x got %.9g expected %.9g\n",
                                stage, bank, style, guest_style, fields[j], actual[j], gf(g, OUT + fields[j]));
                        free(g);
                        return 1;
                    }
                }
                ++cases;
            }
        }
    }
    free(g);
    printf("camera profile: all match (%u cases)\n", cases);
    return 0;
}

static int check_mode23(unsigned char *g, vf3_ram_map *ram)
{
    const uint32_t scene_base = 0x0c29b864u;
    const uint32_t boundary_points = REC_A + 0x1600;
    const float motion_eye[3] = {5.28f, 14.83f, 3.58f};
    const vf3_cinematic_actor actors[2] = {
        {.attachment_10 = {3.19006658f, 4.79876804f, .149438173f}, .heading = 20831, .side = 1},
        {.attachment_10 = {1.29416227f, 5.96600389f, 1.01065731f}}
    };
    static const struct { uint32_t flags, side_flags; uint8_t scene, presentation, phase; } cases[] = {
        {0, 0, 7, 0, 3},               /* Hold the orbit phase. */
        {0, 0x2000000u, 7, 0, 2},      /* Advance into the orbit. */
        {0, 0x2000000u, 7, 0, 3},      /* Exit the orbit to mode 2. */
        {0, 0x2000000u, 7, 11, 3},     /* Presentation inhibits advance. */
        {1, 0x2000000u, 7, 0, 3},      /* Scene flags inhibit the whole update. */
        {0, 0x2000000u, 8, 0, 3},      /* Wrong scene inhibits the whole update. */
    };
    for (unsigned i = 0; i < sizeof cases / sizeof cases[0]; ++i) {
        const vf3_cinematic_scene scene = {.flags = cases[i].flags, .side_flags = cases[i].side_flags,
            .scene = cases[i].scene, .presentation = cases[i].presentation};
        vf3_cinematic_camera director = {.flags = 0x120001u, .mode = 23, .phase = cases[i].phase};
        vf3_camera_filter camera = {.eye = {5.25555182f, 14.6930752f, -3.44130325f},
            .target = {1.97532153f, 5.65441561f, -.60712409f}, .lens = 6603};
        memset(g + (OUT - BASE), 0, 0xb00);
        p32(g, OUT, director.flags);
        p32(g, OUT + 0xa2c, REC_A);
        p32(g, OUT + 0xa30, REC_B);
        p32(g, 0x0c29bba4, OUT);
        p32(g, REC_A + 0x138c, boundary_points);
        p16(g, OUT + 0x8a2, camera.lens);
        g[OUT + 0x450 - BASE] = director.mode;
        g[OUT + 0xa28 - BASE] = director.phase;
        g[REC_A + 4 - BASE] = actors[0].side;
        p16(g, REC_A + 0x6a, actors[0].heading);
        p32(g, 0x0c29bcc0, scene.flags);
        g[scene_base + 8 - BASE] = scene.scene;
        g[scene_base + 9 - BASE] = scene.presentation;
        p32(g, scene_base + 0x13c, scene.side_flags);
        for (unsigned axis = 0; axis < 3; ++axis) {
            pf(g, REC_A + 0x430 + 4 * axis, actors[0].attachment_10[axis]);
            pf(g, REC_B + 0x430 + 4 * axis, actors[1].attachment_10[axis]);
            pf(g, OUT + 0x10 + 4 * axis, camera.eye[axis]);
            pf(g, OUT + 0xa34 + 4 * axis, camera.target[axis]);
            pf(g, boundary_points + 0x18 + 4 * axis, motion_eye[axis]);
        }
        vf3_matrix_state guest = {0};
        guest.v[4] = OUT;
        guest.v[15] = STACK_TOP;
        guest.v[16] = RETURN_PC;
        guest.v[18] = FPSCR;
        guest.budget = 4000000;
        vf3_native_camera_mode23(&camera, &director, &scene, actors, motion_eye, NULL);
        if (!vf3_matrix_family(0x0c0c8640, &guest, ram) || guest.pc != RETURN_PC || ram->oob ||
            director.mode != g[OUT + 0x450 - BASE] || director.phase != g[OUT + 0xa28 - BASE] ||
            director.flags != vf3_matrix_read(ram, OUT, 4) ||
            camera.lens != vf3_matrix_read(ram, OUT + 0x8a2, 2) ||
            (uint8_t)camera.lens_ticks != g[OUT + 0xa29 - BASE] ||
            (uint16_t)camera.pitch != vf3_matrix_read(ram, OUT + 0x1c, 2) ||
            (uint16_t)camera.yaw != vf3_matrix_read(ram, OUT + 0x1e, 2)) {
            fprintf(stderr, "cinematic mode 23 case %u: exit %08x failed %08x lost %08x oob %u\n",
                    i, guest.pc, guest.failed_pc, guest.lost_pc, ram->oob);
            return 1;
        }
        for (unsigned axis = 0; axis < 3; ++axis)
            if (fabsf(camera.eye[axis] - gf(g, OUT + 0x10 + 4 * axis)) > 2e-6f ||
                fabsf(camera.target[axis] - gf(g, OUT + 0xa34 + 4 * axis)) > 2e-6f) {
                fprintf(stderr, "cinematic mode 23 coordinates differ in case %u\n", i);
                return 1;
            }
    }
    printf("cinematic mode 23: all match (%zu cases)\n", sizeof cases / sizeof cases[0]);
    return 0;
}

static int check_cinematic_director(void)
{
    const uint32_t scene_base = 0x0c29b864u, round_base = 0x0c29bcc4u;
    const uint32_t slots[2] = {REC_A, REC_B};
    unsigned char *g = calloc(SIZE, 1);
    if (!g) return 1;
    load_image(g);
    vf3_ram_win window = {.base = BASE, .len = SIZE, .data = g};
    vf3_ram_map ram = {.wins = &window, .n = 1};
    p32(g, V_TABLE + 16, REC_A);
    p32(g, V_TABLE + 20, REC_B);
    g[REC_B + 4 - BASE] = 1;
    unsigned tested = 0;
    for (unsigned scenario = 0; scenario < 256; ++scenario) {
        const vf3_cinematic_scene scene = {
            .round_flags = scenario & 4 ? 0x40000u : 0,
            .side_flags = ((scenario >> 5) & 3) << 24,
            .presentation = scenario & 8 ? 11 : 0,
            .result = scenario & 3,
            .wait = (scenario & 16) != 0,
        };
        vf3_cinematic_camera director = {.flags = 0x10000u, .mode = 3, .phase = 2};
        if (scenario & 128) director.flags |= 0x100000u;
        uint8_t pair[2] = {1, 0};
        p32(g, OUT, director.flags);
        p32(g, OUT + 0xa2c, slots[pair[0]]);
        p32(g, OUT + 0xa30, slots[pair[1]]);
        g[OUT + 0x450 - BASE] = director.mode;
        g[OUT + 0xa28 - BASE] = director.phase;
        p32(g, round_base + 8, scene.round_flags);
        g[round_base + 41 - BASE] = scene.result;
        g[scene_base + 9 - BASE] = scene.presentation;
        g[scene_base + 12 - BASE] = scene.wait;
        p32(g, scene_base + 0x13c, scene.side_flags);

        vf3_matrix_state guest = {0};
        guest.v[4] = OUT;
        guest.v[15] = STACK_TOP;
        guest.v[16] = RETURN_PC;
        guest.v[18] = FPSCR;
        guest.budget = 1000;
        vf3_native_camera_order(&director, pair, &scene);
        if (!vf3_matrix_family(0x0c0c8c5cu, &guest, &ram) || guest.pc != RETURN_PC ||
            director.flags != vf3_matrix_read(&ram, OUT, 4) ||
            slots[pair[0]] != vf3_matrix_read(&ram, OUT + 0xa2c, 4) ||
            slots[pair[1]] != vf3_matrix_read(&ram, OUT + 0xa30, 4)) {
            fprintf(stderr, "cinematic actor ordering failed in case %u at %08x\n", scenario, guest.pc);
            free(g);
            return 1;
        }
        guest.v[4] = OUT;
        vf3_native_camera_direct(&director, &scene, pair[0]);
        if (!vf3_matrix_family(0x0c0c8ca4u, &guest, &ram) || guest.pc != RETURN_PC || ram.oob ||
            director.mode != g[OUT + 0x450 - BASE] || director.phase != g[OUT + 0xa28 - BASE]) {
            fprintf(stderr, "cinematic mode selection failed in case %u at %08x\n", scenario, guest.pc);
            free(g);
            return 1;
        }
        ++tested;
    }
    printf("cinematic director: all match (%u cases)\n", tested);
    const int result = check_mode23(g, &ram);
    free(g);
    return result;
}

#define BASE_SC .a_6340 = 0x00010004u, .b_6340 = 0x00020008u

int main(void)
{
    static const struct scenario cases[] = {
        { "no flag, the two records", BASE_SC },
        { "the flag 0x40 picks the row at 452", BASE_SC, .out_flags = 0x40u },
        { "the flag 0x80 picks the row at 456", BASE_SC, .out_flags = 0x80u },
        { "the flag 0x100 picks the row at 456", BASE_SC, .out_flags = 0x100u },
        { "the flag 0x40 wins over the flag 0x80", BASE_SC, .out_flags = 0x40u | 0x80u },
        { "the flag bit 0x04 picks no row", BASE_SC, .out_flags = 0x04u },
        { "the flag bit 0 is set", BASE_SC, .out_flags = 1u },
        { "the both word carries the bit 2", BASE_SC, .a_6340 = 0x00010006u, .b_6340 = 0x00020006u },
        { "the first record carries the high mask", BASE_SC, .a_flags = V_MASK_HI, .a_6340 = 0x00010006u, .b_6340 = 0x00020006u },
        { "the first record carries the low mask", BASE_SC, .a_flags = V_MASK_LO, .a_6340 = 0x00010006u, .b_6340 = 0x00020006u },
        { "the second record carries the low mask", BASE_SC, .b_flags = V_MASK_LO, .a_6340 = 0x00010006u, .b_6340 = 0x00020006u },
        { "both records carry the low mask", BASE_SC, .a_flags = V_MASK_LO, .b_flags = V_MASK_LO, .a_6340 = 0x00010006u, .b_6340 = 0x00020006u },
        { "the flag bit 0 beats the both word", BASE_SC, .out_flags = 1u, .a_6340 = 0x00010006u, .b_6340 = 0x00020006u },
        { "the first record asks for a correction", BASE_SC, .a_count = V_BIT_8192 },
        { "the correction's 0.4 is negated", BASE_SC, .a_count = V_BIT_8192 | V_MASK_HI },
        { "the second record asks for a correction", BASE_SC, .b_count = V_BIT_8192 },
        { "both records ask for a correction", BASE_SC, .a_count = V_BIT_8192, .b_count = V_BIT_8192 },
        { "the counts differ in the high mask, so no correction", BASE_SC, .a_count = V_BIT_8192, .b_count = V_BIT_8192 | V_MASK_HI },
        { "the second record's 0.4 is negated", BASE_SC, .b_count = V_BIT_8192 | V_MASK_HI },
        { "the correction comes with the row at 456", BASE_SC, .out_flags = 0x80u, .b_count = V_BIT_8192 },
    };
    const size_t n = sizeof cases / sizeof cases[0];
    int fails = 0;
    for (size_t i = 0; i < n; ++i) fails += run(&cases[i]);
    if (fails) { printf("state_resolve: %d/%zu failed\n", fails, n); return 1; }
    printf("state_resolve: all match (%zu cases)\n", n);
    return check_profiles() || check_cinematic_director();
}
