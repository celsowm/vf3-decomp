/* Differential replay of the native queue flush (0x8C03FFD0) against the
 * retained generated translation.  All six calls are callback doubles; the
 * store-queue control "device" addresses are seeded inside the RAM window. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "queue_flush.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define CTRL0 0x0C200300u
#define CTRL1 0x0C200304u
#define STEP1_FN 0x8c001111u
#define STEP2_FN 0x8c001222u
#define STEP3_FN 0x8c001333u
#define SUBMIT_FN 0x8c001444u
#define TAIL_FN 0x0c03c4a0u
#define PRIME_FN 0x8c001555u
#define OBJ 0x0C200000u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c040200u

struct scenario {
    const char *name;
    uint32_t first_word;
    uint32_t staged;
};

static const struct scenario scenarios[] = {
    { "negative first word", 0xffffffffu, 0x11111111u },
    { "nothing staged", 0u, 0u },
    { "full flush", 0u, 0x11111111u },
};

static const struct scenario *current;
static int g_calls[6], n_calls[6];
static uint32_t g_pr[6], n_pr[6], g_arg[6], n_arg[6];
static const uint32_t fns[6] = { PRIME_FN, STEP1_FN, STEP2_FN,
                                 STEP3_FN, SUBMIT_FN, TAIL_FN };

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int slot_of(uint32_t entry)
{
    const uint32_t m = entry & 0x1fffffffu;
    for (int i = 0; i < 6; ++i) if (m == (fns[i] & 0x1fffffffu)) return i;
    return -1;
}

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const int slot = slot_of(entry);
    if (slot < 0) return 0;
    *handled = 1; ++g_calls[slot];
    g_pr[slot] = s->v[16]; g_arg[slot] = s->v[4];
    s->pc = s->v[16];
    return 1;
}

static int native_cb(vf3_native_aim *a, int slot)
{
    ++n_calls[slot]; n_pr[slot] = a->pr; n_arg[slot] = a->r[4]; return 1;
}
static int n_prime(vf3_native_aim *a) { return native_cb(a, 0); }
static int n_step1(vf3_native_aim *a) { return native_cb(a, 1); }
static int n_step2(vf3_native_aim *a) { return native_cb(a, 2); }
static int n_step3(vf3_native_aim *a) { return native_cb(a, 3); }
static int n_submit(vf3_native_aim *a) { return native_cb(a, 4); }
static int n_tail(vf3_native_aim *a) { return native_cb(a, 5); }

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, 0x0c040080u, PRIME_FN);
    w32(ram, 0x0c040088u, CTRL0);
    w32(ram, 0x0c04008cu, CTRL1);
    w32(ram, 0x0c040090u, STEP1_FN);
    w32(ram, 0x0c040094u, 0x0c19d518u);
    w32(ram, 0x0c040098u, STEP2_FN);
    w32(ram, 0x0c04009cu, 0x0c19d4d8u);
    w32(ram, 0x0c0400a0u, STEP3_FN);
    w32(ram, 0x0c0400a4u, 0x0c1a58a0u);
    w32(ram, 0x0c0400a8u, 0x0c0ea390u);
    w32(ram, 0x0c0400acu, 0x0c0ea690u);
    w32(ram, 0x0c0400b0u, 0x0c200400u);
    w32(ram, 0x0c0400b4u, 0x33333333u);
    w32(ram, 0x0c0400b8u, SUBMIT_FN);
    w32(ram, 0x0c0400bcu, TAIL_FN);
    w32(ram, OBJ, sc->first_word);
    w32(ram, OBJ + 24u, sc->staged);
    w32(ram, 0x0c0ea390u, 2u);
    w32(ram, 0x0c1a58a0u + 4u, 0x44444444u);
    w32(ram, 0x0c1a58a0u + 8u, 0x55555555u);
    w32(ram, 0x0c0ea690u + 8u, 0x0c200500u);
    w32(ram, 0x0c200500u, 0x22222222u);
    w32(ram, 0x0c200400u, 0x33333333u);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = OBJ; s->v[5] = 0x1234u; s->v[14] = 0xeeu;
    s->v[15] = SP0; s->v[16] = RETURN_PC;
    s->v[17] = 0x60000001u; s->v[18] = 0x00040001u;
    s->budget = 4000000u;
    memset(map, 0, sizeof *map);
    win->base = RAM_BASE; win->len = RAM_SIZE; win->data = ram;
    map->wins = win; map->n = 1;
}

static void seed_native(vf3_native_aim *a, uint8_t *ram)
{
    memset(a, 0, sizeof *a);
    a->ram = (float *)ram; a->ram_base = RAM_BASE;
    for (unsigned i = 0; i < 16; ++i) a->r[i] = 0x76543210u + i;
    a->r[4] = OBJ; a->r[5] = 0x1234u; a->r[14] = 0xeeu; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g);
    memset(g_calls, 0, sizeof g_calls); memset(g_pr, 0, sizeof g_pr);
    memset(g_arg, 0, sizeof g_arg);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c03ffd0u, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n);
    memset(n_calls, 0, sizeof n_calls); memset(n_pr, 0, sizeof n_pr);
    memset(n_arg, 0, sizeof n_arg);
    const int ok_n = vf3_native_queue_flush(&a, n_prime, n_step1, n_step2,
                                            n_step3, n_submit, n_tail);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 4, 5, 6, 7, 14, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    if (memcmp(n_calls, g_calls, sizeof g_calls) != 0 ||
        memcmp(n_pr, g_pr, sizeof g_pr) != 0 ||
        memcmp(n_arg, g_arg, sizeof g_arg) != 0) {
        fprintf(stderr, "  callback view:\n");
        for (int i = 0; i < 6; ++i)
            fprintf(stderr, "    %d calls %d/%d pr %08x/%08x arg %08x/%08x\n",
                    i, n_calls[i], g_calls[i], n_pr[i], g_pr[i],
                    n_arg[i], g_arg[i]);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  calls:");
    for (int i = 0; i < 6; ++i) printf(" %d", n_calls[i]);
    printf("\n");
    free(g); free(n);
    return bad ? 1 : 0;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    int bad = 0;
    for (size_t i = 0; i < sizeof scenarios / sizeof scenarios[0]; ++i)
        bad += compare_one(&scenarios[i]);
    printf("%s: %d/%d cases\n", bad ? "FAIL" : "PASS",
           (int)(sizeof scenarios / sizeof scenarios[0]) - bad,
           (int)(sizeof scenarios / sizeof scenarios[0]));
    return bad ? 1 : 0;
}
