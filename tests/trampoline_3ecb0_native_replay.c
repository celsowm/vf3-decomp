/* Differential replay of the native pool trampoline (0x8C03ECB0) against the
 * retained generated translation.  All three calls are callback doubles. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "trampoline_3ecb0.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_PRIME 0x0c03ee50u
#define G_TAIL 0x0c03ee54u
#define PRIME_FN 0x8c001111u
#define SECOND_FN 0x8c001222u
#define TAIL_FN 0x8c001333u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c03ed00u

static int g_calls[3], n_calls[3];
static uint32_t g_pr[3], n_pr[3], g_arg[3], n_arg[3];
static float g_fr[3][2], n_fr[3][2];
static const uint32_t fns[3] = { PRIME_FN, SECOND_FN, TAIL_FN };

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int slot_of(uint32_t entry)
{
    const uint32_t m = entry & 0x1fffffffu;
    for (int i = 0; i < 3; ++i) if (m == (fns[i] & 0x1fffffffu)) return i;
    return -1;
}

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    int slot;
    if ((entry & 0x1fffffffu) == 0x0c03ee40u) slot = 1;
    else slot = slot_of(entry);
    if (slot < 0) return 0;
    *handled = 1; ++g_calls[slot];
    if (slot == 0) {
        uint32_t v = 0xabcd1234u;
        memcpy(((vf3_ram_win *)ram->wins)->data + (s->v[15] - RAM_BASE), &v, 4);
    }
    g_pr[slot] = s->v[16]; g_arg[slot] = s->v[4];
    memcpy(g_fr[slot], &s->v[37 + 4], 8);
    s->pc = s->v[16];
    return 1;
}

static int native_cb(vf3_native_aim *a, int slot)
{
    ++n_calls[slot]; n_pr[slot] = a->pr; n_arg[slot] = a->r[4];
    if (slot == 0) w32((uint8_t *)a->ram, a->r[15], 0xabcd1234u);
    memcpy(n_fr[slot], &a->fr[4], 8);
    return 1;
}
static int n_prime(vf3_native_aim *a) { return native_cb(a, 0); }
static int n_second(vf3_native_aim *a) { return native_cb(a, 1); }
static int n_tail(vf3_native_aim *a) { return native_cb(a, 2); }

static uint8_t *seed(void)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_PRIME, PRIME_FN);
    w32(ram, G_TAIL, TAIL_FN);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = 0x12345678u;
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
    a->r[4] = 0x12345678u; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(void)
{
    uint8_t *g = seed(), *n = seed();
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g);
    memset(g_calls, 0, sizeof g_calls); memset(g_pr, 0, sizeof g_pr);
    memset(g_arg, 0, sizeof g_arg); memset(g_fr, 0, sizeof g_fr);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c03ecb0u, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n);
    memset(n_calls, 0, sizeof n_calls); memset(n_pr, 0, sizeof n_pr);
    memset(n_arg, 0, sizeof n_arg); memset(n_fr, 0, sizeof n_fr);
    const int ok_n = vf3_native_trampoline_3ecb0(&a, n_prime, n_second, n_tail);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 4, 15, 16, 17 };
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
        memcmp(n_arg, g_arg, sizeof g_arg) != 0 ||
        memcmp(n_fr, g_fr, sizeof g_fr) != 0) {
        fprintf(stderr, "  callback view:\n");
        for (int i = 0; i < 3; ++i)
            fprintf(stderr, "    %d calls %d/%d pr %08x/%08x arg %08x/%08x "
                            "fr4/5 %08x/%08x %08x/%08x\n",
                    i, n_calls[i], g_calls[i], n_pr[i], g_pr[i],
                    n_arg[i], g_arg[i], n_fr[i][0], g_fr[i][0],
                    n_fr[i][1], g_fr[i][1]);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    free(g); free(n);
    return bad;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    const int bad = compare_one();
    printf("%s: %d/1 cases\n", bad ? "FAIL" : "PASS", bad ? 0 : 1);
    return bad ? 1 : 0;
}
