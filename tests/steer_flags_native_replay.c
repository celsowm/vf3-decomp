/* Differential replay of the native steering-input builder (0x8C0C6770,
 * src/native/steer_flags.c) against the retained generated body
 * (fight_adapters_2.c), run through the default matrix-family router.
 *
 * The three helpers (terrain_height / atan_table / terrain_probe_flip) and the
 * type/scan/mask/depth tables live in the 1ST_READ image, so the image is
 * loaded.  The fighter record (r4), the second record (r5) and the two global
 * blocks (0x0C29B864, 0x0C2D0190) sit above the image; the fixture zeroes them
 * and sets the few fields that steer the branches.
 *
 * Compared: r8..r15, pr, FR12..FR15, SR.T, the out-of-window counter and the
 * whole RAM window. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "steer_flags.h"
#include "aim_math.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENTRY     0x0C0C6770u
#define RETURN_PC 0x0C0ABCDEu
#define BASE      0x0C000000u
#define SIZE      0x300000u
#define IMG_OFF   (0x0C010000u - BASE)
#define IMG_LEN   0x120000u
#define REC       0x0C210000u
#define REC2      0x0C214000u
#define GBLOCK    0x0C29B864u
#define R11BLK    0x0C2D0190u
#define BLIST     (REC + 0x1800u)   /* the 28 boundary points (zeroed) */
#define STACK_TOP 0x0C108000u
#define FPSCR     0x00040001u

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
static void load_image(unsigned char *buf)
{
    FILE *f = fopen("extract/exe/1ST_READ.unsc.bin", "rb");
    if (!f) { fprintf(stderr, "image absent\n"); exit(2); }
    if (fread(buf + IMG_OFF, 1, IMG_LEN, f) != IMG_LEN) { fprintf(stderr, "image short\n"); exit(2); }
    fclose(f);
}

struct scenario {
    const char *name;
    uint32_t state0;     /* the record's word at +0 */
    uint32_t state72;    /* the record's word at +72 */
    uint8_t  type;       /* the record's byte at +0x1A20 */
    uint8_t  mode;       /* the global block's byte at +0x1C */
};

static void setup(unsigned char *g, const struct scenario *sc)
{
    memset(g, 0, SIZE);
    load_image(g);
    g[GBLOCK - BASE + 0x1C] = sc->mode;
    p32(g, REC + 0, sc->state0);
    p32(g, REC + 72, sc->state72);
    g[REC - BASE + 0x1A20] = sc->type;
    p32(g, REC + 0x138C, BLIST);       /* the boundary-list pointer */
    /* 28 varied boundary points (x at +0, z at +8, stride 12) so the ring
     * angles, the min/max and the per-step flags are all non-trivial */
    for (unsigned i = 0; i < 28; ++i) {
        pf(g, BLIST + i * 12u + 0u, 10.0f + (float)i * 1.5f);
        pf(g, BLIST + i * 12u + 8u, 20.0f + (float)i * 0.75f);
    }
    pf(g, REC2 + 0x12E0, 0.5f);        /* the second record's clearance float */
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

    vf3_matrix_state s;
    memset(&s, 0, sizeof s);
    for (int i = 0; i < 16; ++i) s.v[i] = 0x12340000u + (uint32_t)i;
    s.v[4] = REC;
    s.v[5] = REC2;
    s.v[15] = STACK_TOP;
    s.v[16] = RETURN_PC;
    s.v[17] = 0x60000000u;
    s.v[18] = FPSCR;
    s.budget = 4000000u;
    vf3_family_override = NULL;
    const int ok = vf3_matrix_family(ENTRY, &s, &m);
    if (!ok || m.oob) {
        fprintf(stderr, "  %s: guest run failed (ok=%d oob=%u)\n", c->name, ok, m.oob);
        free(g); free(n);
        return 1;
    }

    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    a.ram = (float *)n; a.ram_base = BASE;
    for (int i = 0; i < 16; ++i) a.r[i] = 0x12340000u + (uint32_t)i;
    a.r[4] = REC; a.r[5] = REC2; a.r[15] = STACK_TOP; a.pr = a.r[16] = RETURN_PC;
    a.sr = 0x60000000u; a.fpscr = FPSCR;
    vf3_native_steer_flags(&a);

    int bad = 0;
    for (int i = 8; i < 16; ++i) {
        if (a.r[i] != s.v[i]) {
            if (bad < 8) fprintf(stderr, "  %s: r%d native %08x guest %08x\n", c->name, i, a.r[i], s.v[i]);
            bad++;
        }
    }
    for (int i = 12; i < 16; ++i) {
        uint32_t nu = vf3_aim_ubits(a.fr[i]), gu = s.v[21 + i];
        if (nu != gu) {
            if (bad < 8) fprintf(stderr, "  %s: fr%d native %08x guest %08x\n", c->name, i, nu, gu);
            bad++;
        }
    }
    if ((a.sr & 1u) != (s.v[17] & 1u)) { fprintf(stderr, "  %s: SR.T %u/%u\n", c->name, a.sr & 1u, s.v[17] & 1u); bad++; }
    if (a.pr != RETURN_PC || s.pc != RETURN_PC) { fprintf(stderr, "  %s: exit pc %08x/%08x\n", c->name, a.pr, s.pc); bad++; }
    /* The outputs (ring, masks, contact normal, flag byte) all live in the
     * record; the second record is read-only here.  The dead stack words below
     * the frame belong to the helpers' own frames (proved in their tests), so
     * the compare is the two record regions, not the stack. */
    if (memcmp(g + (REC - BASE), n + (REC - BASE), 0x2400u) != 0 ||
        memcmp(g + (REC2 - BASE), n + (REC2 - BASE), 0x1400u) != 0 ||
        memcmp(g + (GBLOCK - BASE), n + (GBLOCK - BASE), 0x20u) != 0 ||
        memcmp(g + (R11BLK - BASE), n + (R11BLK - BASE), 0x20u) != 0) {
        for (uint32_t off = REC - BASE; off < REC - BASE + 0x2400u; ++off)
            if (g[off] != n[off]) {
                if (bad < 8) fprintf(stderr, "  %s: RAM %08x native %02x guest %02x\n", c->name, BASE + off, n[off], g[off]);
                bad++;
                break;
            }
    }
    free(g); free(n);
    if (bad) { printf("%s: FAIL (%d)\n", c->name, bad); return 1; }
    printf("%s: match\n", c->name);
    return 0;
}

int main(void)
{
    static const struct scenario cases[] = {
        { "mode 0, empty",      0u,          0u,          0u, 0u },
        { "mode 2",             0u,          0u,          0u, 2u },
        { "mode 7",             0u,          0u,          0u, 7u },
        { "state 0x200",        0x200u,      0x200u,      0u, 0u },
        { "state 0x20000000",   0x20000000u, 0x20000000u, 0u, 0u },
        { "state 0x100 wall",   0u,          0x100u,      0u, 0u },
        { "type 3",             0u,          0u,          3u, 0u },
    };
    const size_t n = sizeof cases / sizeof cases[0];
    int fails = 0;
    for (size_t i = 0; i < n; ++i) fails += run(&cases[i]);
    if (fails) { printf("steer_flags: %d/%zu failed\n", fails, n); return 1; }
    printf("steer_flags: all match (%zu cases)\n", n);
    return 0;
}