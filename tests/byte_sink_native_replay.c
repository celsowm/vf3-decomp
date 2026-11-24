/* Differential replay of the native byte sink (0x8C04B952) against the
 * retained generated translation.  The block-copy and per-byte call effects
 * are reproduced by callbacks operating on each side's own RAM image. */
#include "fight/matrix_family.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"

#include "byte_sink.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define RAM_BASE 0x0C010000u
#define RAM_SIZE 0x210000u
#define G_COPY_SLOT 0x0c04b9e0u
#define G_COPY_FN 0x8c043018u
#define SINK 0x8c001333u
#define DESC 0x0C200000u
#define SRC 0x0C200100u
#define DEST 0x0C200200u
#define LOG 0x0C200300u
#define SP0 0x0C20FF00u
#define RETURN_PC 0x0c04ba00u

struct scenario {
    const char *name;
    uint32_t mode;
    uint32_t count;
    int stop_at;                 /* 1-based byte index that returns -1, else -1 */
    uint8_t byte0;               /* override of the first source byte, 0 = default */
};

static const struct scenario scenarios[] = {
    { "block copy", 1u, 3u, -1, 0u },
    { "block copy empty", 1u, 0u, -1, 0u },
    { "per byte", 2u, 3u, -1, 0u },
    { "per byte signed", 2u, 2u, -1, 0xfeu },
    { "per byte early stop", 2u, 5u, 2, 0u },
    { "non-block non-positive", 2u, 0u, -1, 0u },
};

static const struct scenario *current;
static int g_block_calls, n_block_calls, g_sink_calls, n_sink_calls;
static uint32_t g_block_args[3], n_block_args[3];
static int g_sink_result, n_sink_result;

static void w32(uint8_t *ram, uint32_t a, uint32_t v)
{ memcpy(ram + (a - RAM_BASE), &v, 4); }
static uint32_t r32(const uint8_t *ram, uint32_t a)
{ uint32_t v; memcpy(&v, ram + (a - RAM_BASE), 4); return v; }
static uint8_t r8(const uint8_t *ram, uint32_t a)
{ return ram[a - RAM_BASE]; }

static void block_copy(uint8_t *ram, uint32_t dest, uint32_t src, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i)
        ram[dest + i - RAM_BASE] = ram[src + i - RAM_BASE];
}

static int sink_byte(uint8_t *ram, int32_t byte, uint32_t ctx, int *calls)
{
    (void)ctx;
    const int idx = (*calls)++;
    w32(ram, LOG + (uint32_t)idx * 4u, (uint32_t)byte);
    return (current->stop_at > 0 && idx + 1 == current->stop_at) ? -1 : 0;
}

static int guest_hook(uint32_t entry, vf3_matrix_state *s,
                      const vf3_ram_map *ram, int *handled)
{
    uint8_t *raw = ((vf3_ram_win *)ram->wins)->data;
    const uint32_t masked = entry & 0x1fffffffu;
    if (masked == (G_COPY_FN & 0x1fffffffu)) {
        *handled = 1; ++g_block_calls;
        g_block_args[0] = s->v[4]; g_block_args[1] = s->v[5];
        g_block_args[2] = s->v[6];
        block_copy(raw, s->v[4], s->v[5], s->v[6]);
        s->v[0] = 0u;
    } else if (masked == (SINK & 0x1fffffffu)) {
        *handled = 1;
        g_sink_result = sink_byte(raw, (int32_t)s->v[4], s->v[5], &g_sink_calls);
        s->v[0] = (uint32_t)g_sink_result;
    } else return 0;
    s->pc = s->v[16];
    return 1;
}

static int native_block(vf3_native_aim *a, uint32_t dest, uint32_t src, uint32_t count)
{
    ++n_block_calls;
    n_block_args[0] = dest; n_block_args[1] = src; n_block_args[2] = count;
    block_copy((uint8_t *)a->ram, dest, src, count);
    a->r[0] = 0u; return 1;
}
static int native_sink(vf3_native_aim *a, int32_t byte, uint32_t ctx)
{
    n_sink_result = sink_byte((uint8_t *)a->ram, byte, ctx, &n_sink_calls);
    a->r[0] = (uint32_t)n_sink_result; return 1;
}

static uint8_t *seed(const struct scenario *sc)
{
    uint8_t *ram = (uint8_t *)calloc(RAM_SIZE, 1);
    for (uint32_t off = 0; off < 0x8000u; off += 4u)
        w32(ram, SP0 - 0x8000u + off, 0x41a0a0a0u);
    for (unsigned i = 0; i < 8; ++i) w32(ram, SRC + i * 4u, 0x06050403u + i);
    if (sc->byte0) ram[SRC - RAM_BASE] = sc->byte0;
    w32(ram, G_COPY_SLOT, G_COPY_FN);
    w32(ram, DESC + 0u, sc->mode);
    w32(ram, DESC + 4u, DEST);
    w32(ram, DESC + 8u, 17u);
    w32(ram, DESC + 12u, SINK);
    return ram;
}

static void seed_guest(vf3_matrix_state *s, vf3_ram_map *map, vf3_ram_win *win,
                       uint8_t *ram, const struct scenario *sc)
{
    memset(s, 0, sizeof *s);
    for (unsigned i = 0; i < 37; ++i) s->v[i] = 0x76543210u + i;
    s->v[4] = SRC; s->v[5] = sc->count; s->v[6] = DESC;
    s->v[11] = 0x11111111u; s->v[12] = 0x22222222u;
    s->v[13] = 0x33333333u; s->v[14] = 0x44444444u;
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
    a->r[4] = SRC; a->r[5] = sc->count; a->r[6] = DESC;
    a->r[11] = 0x11111111u; a->r[12] = 0x22222222u;
    a->r[13] = 0x33333333u; a->r[14] = 0x44444444u; a->r[15] = SP0;
    a->pr = RETURN_PC; a->sr = 0x60000001u; a->fpscr = 0x00040001u;
}

static int compare_one(const struct scenario *sc)
{
    printf("== %s\n", sc->name);
    current = sc;
    uint8_t *g = seed(sc), *n = seed(sc);
    vf3_matrix_state gs; vf3_ram_map gmap; vf3_ram_win gwin;
    seed_guest(&gs, &gmap, &gwin, g, sc);
    g_block_calls = g_sink_calls = 0;
    memset(g_block_args, 0, sizeof g_block_args); g_sink_result = 0;
    vf3_family_override = guest_hook;
    const int ok_g = vf3_matrix_family(0x8c04b952u, &gs, &gmap);
    vf3_family_override = NULL;

    vf3_native_aim a; seed_native(&a, n, sc);
    n_block_calls = n_sink_calls = 0;
    memset(n_block_args, 0, sizeof n_block_args); n_sink_result = 0;
    const int ok_n = vf3_native_byte_sink(&a, native_block, native_sink);

    int bad = 0;
    if (!ok_g || gmap.oob || !ok_n) {
        fprintf(stderr, "  run failed: generated %d/%u native %d\n",
                ok_g, gmap.oob, ok_n); bad++;
    }
    const int regs[] = { 0, 1, 2, 3, 4, 5, 6, 7, 11, 12, 13, 14, 15, 16, 17 };
    for (size_t i = 0; i < sizeof regs / sizeof regs[0]; ++i) {
        const int r = regs[i];
        const uint32_t v = r == 15 ? a.r[15] : r == 16 ? a.pr : a.r[r];
        if (v != gs.v[r]) {
            fprintf(stderr, "  r%d: native %08x generated %08x\n",
                    r, v, gs.v[r]); bad++;
        }
    }
    if (n_block_calls != g_block_calls || n_sink_calls != g_sink_calls ||
        memcmp(n_block_args, g_block_args, sizeof g_block_args) != 0 ||
        n_sink_result != g_sink_result) {
        fprintf(stderr, "  callback view: block %d/%d args %08x/%08x %08x/%08x %08x/%08x "
                        "sink %d/%d result %d/%d\n",
                n_block_calls, g_block_calls,
                n_block_args[0], g_block_args[0], n_block_args[1], g_block_args[1],
                n_block_args[2], g_block_args[2],
                n_sink_calls, g_sink_calls, n_sink_result, g_sink_result);
        bad++;
    }
    if (memcmp(n, g, RAM_SIZE) != 0) {
        size_t at = 0;
        while (at < RAM_SIZE && n[at] == g[at]) ++at;
        fprintf(stderr, "  RAM at %06zx: native %02x generated %02x\n",
                at, n[at], g[at]); bad++;
    }
    printf("  total=%u dest=%u bytes written: %u %u %u\n",
           r32(n, DESC + 8u), r32(n, DESC + 4u),
           r8(n, DEST), r8(n, DEST + 1u), r8(n, DEST + 2u));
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
