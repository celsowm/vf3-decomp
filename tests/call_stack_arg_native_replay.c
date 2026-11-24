/* Differential replay of the native fifth-argument call (0x8C043064)
 * against the retained generated translation.  The callee is a callback
 * double recording its registers, continuation and fifth stack word. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "call_stack_arg.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_CALLEE 0x0c043088u
#define CALLEE_FN 0x8c001111u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c043200u

static int g_calls, n_calls;
static uint32_t g_pr, n_pr, g_args[4], n_args[4], g_fifth, n_fifth;

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }
static uint32_t r32(const uint8_t *ram, uint32_t a)
{ uint32_t v; memcpy(&v, ram + (a - RAM_BASE), 4); return v; }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    if ((entry & 0x1fffffffu) != (CALLEE_FN & 0x1fffffffu)) return 0;
    *handled = 1; ++g_calls;
    g_pr = s->v[16];
    g_args[0] = s->v[4]; g_args[1] = s->v[5];
    g_args[2] = s->v[6]; g_args[3] = s->v[7];
    g_fifth = r32(((vf3_ram_win *)ram->wins)->data, s->v[15]);
    s->pc = s->v[16];
    return 1;
}

static int native_callee(vf3_native_aim *a)
{
    ++n_calls; n_pr = a->pr;
    n_args[0] = a->r[4]; n_args[1] = a->r[5];
    n_args[2] = a->r[6]; n_args[3] = a->r[7];
    n_fifth = r32((uint8_t *)a->ram, a->r[15]);
    return 1;
}

static uint8_t *seed(void)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_CALLEE, CALLEE_FN);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = 0x11111111u; s->v[5] = 0x22222222u; s->v[6] = 0x33333333u;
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
    a->r[4] = 0x11111111u; a->r[5] = 0x22222222u; a->r[6] = 0x33333333u;
    a->r[15] = SP0; a->pr = RETURN_PC;
    a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(void)
{
    uint8_t *g = seed(), *n = seed();
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g);
    g_calls = 0; g_pr = g_fifth = 0; memset(g_args, 0, sizeof g_args);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c043064u, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n);
    n_calls = 0; n_pr = n_fifth = 0; memset(n_args, 0, sizeof n_args);
    const int ok_n = vf3_native_call_stack_arg(&a, native_callee);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 4, 5, 6, 7, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    if (n_calls != g_calls || n_pr != g_pr || n_fifth != g_fifth ||
        memcmp(n_args, g_args, sizeof g_args) != 0) {
        fprintf(stderr, "  callback view: calls %d/%d pr %08x/%08x "
                        "args %08x/%08x %08x/%08x %08x/%08x %08x/%08x "
                        "fifth %08x/%08x\n",
                n_calls, g_calls, n_pr, g_pr,
                n_args[0], g_args[0], n_args[1], g_args[1],
                n_args[2], g_args[2], n_args[3], g_args[3],
                n_fifth, g_fifth);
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
