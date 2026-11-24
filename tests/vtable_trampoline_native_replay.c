/* Differential replay of the native vtable trampoline (0x8C035CBA) against
 * the retained generated translation.  The vtable op is a callback double. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "vtable_trampoline.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_OBJECT 0x0c035d60u
#define HOLDER 0x0C200000u
#define OBJ 0x0C200100u
#define OP_FN 0x8c001111u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c035e00u

static const uint32_t objects[] = { OBJ, 0u, OBJ };
static const char *names[] = { "op call", "null object", " relocated op" };
static const uint32_t op_answers[] = { 0u, 1u, 7u };

static int g_calls, n_calls;
static uint32_t g_pr, n_pr, g_arg, n_arg;
static uint32_t current_answer;

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    if ((entry & 0x1fffffffu) != (OP_FN & 0x1fffffffu)) return 0;
    *handled = 1; ++g_calls; g_pr = s->v[16]; g_arg = s->v[4];
    s->v[0] = current_answer;
    s->pc = s->v[16];
    return 1;
}

static int native_op(vf3_native_aim *a)
{
    ++n_calls; n_pr = a->pr; n_arg = a->r[4];
    a->r[0] = current_answer;
    return 1;
}

static uint8_t *seed(uint32_t obj)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_OBJECT, HOLDER);
    w32(ram, HOLDER, obj);
    w32(ram, OBJ + 0x44u, OP_FN);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[14] = 0xeeu; s->v[15] = SP0; s->v[16] = RETURN_PC;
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
    a->r[14] = 0xeeu; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(uint32_t obj, uint32_t answer)
{
    current_answer = answer;
    uint8_t *g = seed(obj), *n = seed(obj);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g);
    g_calls = 0; g_pr = g_arg = 0;
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c035cbau, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n);
    n_calls = 0; n_pr = n_arg = 0;
    const int ok_n = vf3_native_vtable_trampoline(&a, native_op);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 14, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    if (n_calls != g_calls || n_pr != g_pr || n_arg != g_arg) {
        fprintf(stderr, "  callback view: calls %d/%d pr %08x/%08x arg %08x/%08x\n",
                n_calls, g_calls, n_pr, g_pr, n_arg, g_arg); bad++;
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
    for (unsigned i = 0; i < sizeof objects / sizeof objects[0]; ++i) {
        printf("== %s\n", names[i]);
        bad += compare_one(objects[i], op_answers[i]);
    }
    printf("%s: %d/%d cases\n", bad ? "FAIL" : "PASS",
           (int)(sizeof objects / sizeof objects[0]) - bad,
           (int)(sizeof objects / sizeof objects[0]));
    return bad ? 1 : 0;
}
