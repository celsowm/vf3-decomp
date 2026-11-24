/* Differential replay of the native loader dispatch (0x8C035238) against the
 * retained generated translation.  Both calls are callback doubles. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "loader_dispatch_5238.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_OBJECT 0x0c03548cu
#define VIRT_FN 0x8c001111u
#define TAIL_FN 0x8c034852u
#define HOLDER 0x0C200400u
#define OBJ 0x0C200000u
#define VTABLE 0x0C200100u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c035600u

static const uint32_t slot40[] = { 0u };
static const char *names[] = { "return" };
static const uint32_t virt_answers[] = { 0u, 7u, 1u };
static const uint32_t tail_answers[] = { 0u, 3u, 9u };

static int g_calls[2], n_calls[2];
static uint32_t g_pr[2], n_pr[2], g_arg[2], n_arg[2];
static uint32_t current_virt, current_tail;

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const uint32_t m = entry & 0x1fffffffu;
    int slot;
    if (m == (VIRT_FN & 0x1fffffffu)) slot = 0;
    else if (m == (TAIL_FN & 0x1fffffffu)) slot = 1;
    else return 0;
    *handled = 1; ++g_calls[slot];
    g_pr[slot] = s->v[16]; g_arg[slot] = s->v[4];
    s->v[0] = slot == 0 ? current_virt : current_tail;
    s->pc = s->v[16];
    return 1;
}

static int native_cb(vf3_native_aim *a, int slot)
{
    ++n_calls[slot]; n_pr[slot] = a->pr; n_arg[slot] = a->r[4];
    a->r[0] = slot == 0 ? current_virt : current_tail;
    return 1;
}
static int n_virt(vf3_native_aim *a) { return native_cb(a, 0); }
static int n_tail(vf3_native_aim *a) { return native_cb(a, 1); }

static uint8_t *seed(void)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_OBJECT, HOLDER);
    w32(ram, HOLDER, OBJ);
    w32(ram, OBJ, VTABLE);
    w32(ram, OBJ + 20u, VTABLE);
    w32(ram, OBJ + 40u, slot40[0]);
    w32(ram, OBJ + 44u, 0x12345678u);   /* distinguishes a wrong field offset */
    w32(ram, VTABLE + 64u, VIRT_FN);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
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
    a->r[15] = SP0; a->pr = RETURN_PC;
    a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(uint32_t s40, uint32_t va, uint32_t ta)
{
    current_virt = va; current_tail = ta;
    uint8_t *g = seed(), *n = seed();
    w32(g, OBJ + 40u, s40); w32(n, OBJ + 40u, s40);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g);
    memset(g_calls, 0, sizeof g_calls); memset(g_pr, 0, sizeof g_pr);
    memset(g_arg, 0, sizeof g_arg);
    vf3_family_override = guest_hook;
    vf3_family_complete_calls = 1;
    vf3_family_extra_stop = 0x0c034852u;
    const int ok_g = vf3_matrix_family(0x8c035238u, &gs, &gmap);
    vf3_family_override = NULL;
    vf3_family_complete_calls = 0;
    vf3_family_extra_stop = 0;
    vf3_native_aim a; seed_native(&a, n);
    memset(n_calls, 0, sizeof n_calls); memset(n_pr, 0, sizeof n_pr);
    memset(n_arg, 0, sizeof n_arg);
    const int ok_n = vf3_native_loader_dispatch_5238(&a, n_virt, n_tail);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 15, 16, 17 };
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
        for (int i = 0; i < 2; ++i)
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
    free(g); free(n);
    return bad;
}

int main(void)
{
    setvbuf(stdout, NULL, _IONBF, 0);
    int bad = 0;
    for (unsigned i = 0; i < sizeof slot40 / sizeof slot40[0]; ++i) {
        printf("== %s\n", names[i]);
        bad += compare_one(slot40[i], virt_answers[i], tail_answers[i]);
    }
    printf("%s: %d/%d cases\n", bad ? "FAIL" : "PASS",
           (int)(sizeof slot40 / sizeof slot40[0]) - bad,
           (int)(sizeof slot40 / sizeof slot40[0]));
    return bad ? 1 : 0;
}
