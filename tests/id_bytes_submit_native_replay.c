/* Differential replay of the native id-byte submit (0x8C0A045C) against the
 * retained generated translation.  The stamper calls and the final tail
 * transfer are callback doubles. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "id_bytes_submit.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_BLOCK 0x0c0a05d8u
#define G_WORD_FN 0x0c0a05dcu
#define G_BYTE_FN 0x0c0a05e0u
#define G_TAIL_FN 0x0c0a05e4u
#define STAMP0 0x0c0a05ceu
#define STAMP1 0x0c0a05d0u
#define STAMP2 0x0c0a05d2u
#define STAMP3 0x0c0a05d4u
#define WORD_FN 0x8c001111u
#define BYTE_FN 0x8c001222u
#define TAIL_FN 0x0c03c4a0u
#define BLOCK 0x0C200000u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c0a0600u

struct scenario {
    const char *name;
    uint32_t value;
    uint32_t key;
    uint32_t word;
    uint8_t b0, b1, b2;
};

static const struct scenario scenarios[] = {
    { "ordinary", 0x0000000bu, 0x00000002u, 0x11223344u, 0xaa, 0xbb, 0xcc },
    { "negative value", 0xfffffff0u, 0x00000000u, 0xdeadbeefu, 0x01, 0x02, 0x03 },
    { "zero word", 0u, 1u, 0u, 0xff, 0x00, 0x7f },
};

static const struct scenario *current;
static int g_word, g_bytes, g_tail, n_word, n_bytes, n_tail;
static uint32_t g_word_arg, g_byte_args[3], g_tail_pr;
static uint32_t n_word_arg, n_byte_args[3], n_tail_pr;

static void w16(uint8_t *ram, uint32_t a, uint16_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 2); }
static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    const uint32_t masked = entry & 0x1fffffffu;
    if (masked == (WORD_FN & 0x1fffffffu)) {
        *handled = 1; ++g_word; g_word_arg = s->v[4]; s->v[0] = current->word;
    } else if (masked == (BYTE_FN & 0x1fffffffu)) {
        *handled = 1;
        const int i = g_bytes++;
        g_byte_args[i] = s->v[4];
        s->v[0] = i == 0 ? current->b0 : i == 1 ? current->b1 : current->b2;
    } else if (masked == (TAIL_FN & 0x1fffffffu)) {
        *handled = 1; ++g_tail; g_tail_pr = s->v[16];
    } else return 0;
    s->pc = s->v[16];
    return 1;
}

static int native_word(vf3_native_aim *a)
{
    ++n_word; n_word_arg = a->r[4]; a->r[0] = current->word; return 1;
}
static int native_byte(vf3_native_aim *a, uint32_t key)
{
    const int i = n_bytes++;
    n_byte_args[i] = key;
    a->r[0] = i == 0 ? current->b0 : i == 1 ? current->b1 : current->b2;
    return 1;
}
static int native_tail(vf3_native_aim *a)
{ ++n_tail; n_tail_pr = a->pr; return 1; }

static uint8_t *seed(void)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    w32(ram, G_BLOCK, BLOCK);
    w32(ram, G_WORD_FN, WORD_FN);
    w32(ram, G_BYTE_FN, BYTE_FN);
    w32(ram, G_TAIL_FN, TAIL_FN);
    w16(ram, STAMP0, 0x008cu);
    w16(ram, STAMP1, 0x008du);
    w16(ram, STAMP2, 0x008eu);
    w16(ram, STAMP3, 0x008fu);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = sc->value; s->v[5] = sc->key;
    s->v[12] = 0x12121212u; s->v[13] = 0x13131313u; s->v[14] = 0x14141414u;
    s->v[15] = SP0; s->v[16] = RETURN_PC;
    s->v[17] = 0x60000001u; s->v[18] = 0x00040001u;
    s->budget = 4000000u;
    memset(map, 0, sizeof *map);
    win->base = RAM_BASE; win->len = RAM_SIZE; win->data = ram;
    map->wins = win; map->n = 1;
}

static void seed_native(vf3_native_aim *a, uint8_t *ram, const struct scenario *sc)
{
    memset(a, 0, sizeof *a);
    a->ram = (float *)ram; a->ram_base = RAM_BASE;
    for (unsigned i = 0; i < 16; ++i) a->r[i] = 0x76543210u + i;
    a->r[4] = sc->value; a->r[5] = sc->key;
    a->r[12] = 0x12121212u; a->r[13] = 0x13131313u; a->r[14] = 0x14141414u;
    a->r[15] = SP0; a->pr = RETURN_PC;
    a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(), *n = seed();
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g, sc);
    g_word = g_bytes = g_tail = 0;
    g_word_arg = g_tail_pr = 0; memset(g_byte_args, 0, sizeof g_byte_args);
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c0a045cu, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n, sc);
    n_word = n_bytes = n_tail = 0;
    n_word_arg = n_tail_pr = 0; memset(n_byte_args, 0, sizeof n_byte_args);
    const int ok_n = vf3_native_id_bytes_submit(&a, native_word, native_byte, native_tail);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 4, 5, 6, 7, 12, 13, 14, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    if (n_word != g_word || n_bytes != g_bytes || n_tail != g_tail ||
        n_word_arg != g_word_arg || n_tail_pr != g_tail_pr ||
        memcmp(n_byte_args, g_byte_args, sizeof g_byte_args) != 0) {
        fprintf(stderr, "  callback view: word %d/%d arg %08x/%08x "
                        "bytes %d/%d args %08x/%08x %08x/%08x %08x/%08x "
                        "tail %d/%d pr %08x/%08x\n",
                n_word, g_word, n_word_arg, g_word_arg,
                n_bytes, g_bytes,
                n_byte_args[0], g_byte_args[0], n_byte_args[1], g_byte_args[1],
                n_byte_args[2], g_byte_args[2],
                n_tail, g_tail, n_tail_pr, g_tail_pr);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  request=%08x bytes=%02x %02x %02x %02x\n",
           a.r[4], n[BLOCK - RAM_BASE + 0x8cu], n[BLOCK - RAM_BASE + 0x8du],
           n[BLOCK - RAM_BASE + 0x8eu], n[BLOCK - RAM_BASE + 0x8fu]);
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
