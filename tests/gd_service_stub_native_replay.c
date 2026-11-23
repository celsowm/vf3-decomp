/* Differential replay of the native REIOS-vector stubs (0x8C0430A0 and
 * 0x8C0430B4) against the retained generated translation.  The BIOS vector
 * is answered by a callback double on both sides, which records the call
 * number and the answer it was asked for. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "gd_service_stub.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define VECTOR_WORD 0x0C200000u
#define VECTOR 0x8c001006u
#define GET_CALL 0x0c0430acu
#define GET_PTR  0x0c0430b0u
#define EXEC_CALL 0x0c0430c0u
#define EXEC_PTR  0x0c0430c4u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c04307eu

struct scenario {
    const char *name;
    uint32_t entry;
    uint32_t call_slot, ptr_slot;
    uint32_t call_number;
    uint32_t answer;
    uint32_t vector_word;         /* 0 = the default VECTOR_WORD */
};

static const struct scenario scenarios[] = {
    { "GET_CMD_STAT", 0x8c0430a0u, GET_CALL, GET_PTR, 1u, 0x7800u, 0u },
    { "EXEC_SERVER", 0x8c0430b4u, EXEC_CALL, EXEC_PTR, 2u, 0u, 0u },
    { "GET_CMD_STAT, relocated vector", 0x8c0430a0u, GET_CALL, GET_PTR, 1u,
      0x70800u, VECTOR_WORD + 0x40u },
};

static const struct scenario *current;
static uint32_t seen_call, seen_entry;

static void w32(uint8_t *ram, uint32_t addr, uint32_t v)
{
    memcpy(ram + (addr - RAM_BASE), &v, 4);
}
static uint32_t r32(uint8_t *ram, uint32_t addr)
{
    uint32_t v; memcpy(&v, ram + (addr - RAM_BASE), 4); return v;
}

static int guest_bios(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    if ((entry & 0x1fffffffu) != (VECTOR & 0x1fffffffu)) return 0;
    *handled = 1;
    seen_entry = entry;
    seen_call = s->v[7];
    s->v[0] = current->answer;
    s->pc = s->v[16];
    return 1;
}

static int native_bios(vf3_native_aim *a, uint32_t call)
{
    /* the native boundary carries the call number, not the vector address */
    seen_entry = VECTOR;
    seen_call = call;
    a->r[0] = current->answer;
    return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    w32(ram, sc->call_slot, sc->call_number);
    const uint32_t word = sc->vector_word ? sc->vector_word : VECTOR_WORD;
    w32(ram, sc->ptr_slot, word);
    w32(ram, word, VECTOR);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[15] = SP0;
    s->v[16] = RETURN_PC;
    s->v[17] = 0x60000000u;
    s->v[18] = 0x00040001u;
    s->budget = 1000000u;
    memset(map, 0, sizeof *map);
    win->base = RAM_BASE; win->len = RAM_SIZE; win->data = ram;
    map->wins = win; map->n = 1;
}

static void seed_native(vf3_native_aim *a, uint8_t *ram)
{
    memset(a, 0, sizeof *a);
    a->ram = (float *)ram;
    a->ram_base = RAM_BASE;
    for (unsigned i = 0; i < 16; ++i) a->r[i] = 0x76543210u + i;
    a->r[15] = SP0;
    a->pr = RETURN_PC;
    a->sr = 0x60000000u;
    a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs;
    vf3_ram_map gmap;
    vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g);
    vf3_family_override = guest_bios;
    const int ok_g = vf3_matrix_family(sc->entry, &gs, &gmap);
    const uint32_t g_entry = seen_entry, g_call = seen_call;
    vf3_family_override = NULL;

    seen_entry = seen_call = 0;
    vf3_native_aim a;
    seed_native(&a, n);
    const int ok_n = sc->entry == 0x8c0430a0u
        ? vf3_native_gd_get_cmd_stat_stub(&a, native_bios)
        : vf3_native_gd_exec_server_stub(&a, native_bios);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 6, 7, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    if (seen_call != g_call || (seen_entry & 0x1fffffffu) !=
        (g_entry & 0x1fffffffu)) {
        fprintf(stderr, "  service view: call %u/%u entry %08x/%08x\n",
                seen_call, g_call, seen_entry, g_entry); bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        fprintf(stderr, "  RAM differs\n"); bad++;
    }
    printf("  call = %u, answer = %u\n", a.r[7], a.r[0]);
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
