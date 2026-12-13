/* The native tick's entry tracer: VF3_TRACE_ENTRIES brackets every
 * dispatch and VF3_TRACE_ONLY filters the entries it reports. */
#include "fight/native_tick_internal.h"

/* the oracle-derived table only knows entries the captured fight ticks called; every readable port is a function entry too
 * (the boot loader's own functions are not in the fight table)
 *
 * VF3_TRACE_ONLY=<hex>[,<hex>...] traces only the entries in the list: the
 * boot walks millions of instructions, and the interesting question is always
 * "did this one function run". */
static int trace_wanted(uint32_t entry)
{
    static int init;
    static uint32_t want[64];
    static unsigned nwant;
    if (!init) {
        init = 1;
        const char *e = getenv("VF3_TRACE_ONLY");
        for (; e && *e && nwant < 64; ) {
            char *end;
            const unsigned long v = strtoul(e, &end, 16);
            if (end == e) break;
            want[nwant++] = (uint32_t)v;
            e = end;
            while (*e == ',' || *e == ' ') ++e;
        }
    }
    if (!nwant) return 1;
    for (unsigned i = 0; i < nwant; ++i)
        if (want[i] == entry) return 1;
    return 0;
}

/* The mpdrv's device state, as the driver sees it: the two bus masks
 * (0x0C1A1A94 = the previous one, 0x0C1A1A98 = the current one, 0x0C1A1A9C
 * and 0x0C1A1AA0 the two "changed" sets), the first slot of the device table
 * (0x0C1B34D8, stride 0x148) and the first entry of the request queue
 * (0x0C1B20C0, stride 0x80).  The attach dispatcher (0x0C04C3A0) only calls a
 * device when the queue entry carries a handler, so a queue that was cleared
 * after the Maple callback registered it explains a missing attach. */
static void trace_mpdrv(const vf3_ram_map *ram)
{
    const uint32_t slot = 0x0C1B34D8u, queue = 0x0C1B20C0u;
    fprintf(stderr, "  mpdrv mask prev %08x cur %08x new %08x retry %08x",
            vf3_matrix_read(ram, 0x0C1A1A94u, 4), vf3_matrix_read(ram, 0x0C1A1A98u, 4),
            vf3_matrix_read(ram, 0x0C1A1A9Cu, 4), vf3_matrix_read(ram, 0x0C1A1AA0u, 4));
    fprintf(stderr, " | slot +8 %02x +30 %08x +34 %08x",
            (unsigned)(vf3_matrix_read(ram, slot + 8u, 4) & 0xFFu),
            vf3_matrix_read(ram, slot + 0x30u, 4), vf3_matrix_read(ram, slot + 0x34u, 4));
    fprintf(stderr, " | queue +4 %08x +8 %08x +74 %08x +78 %08x +7c %08x%c",
            vf3_matrix_read(ram, queue + 4u, 4), vf3_matrix_read(ram, queue + 8u, 4),
            vf3_matrix_read(ram, queue + 0x74u, 4), vf3_matrix_read(ram, queue + 0x78u, 4),
            vf3_matrix_read(ram, queue + 0x7Cu, 4), 10);
}

void vf3_native_trace_enter(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int ok)
{
    (void)ok;
    if (!trace_wanted(entry)) return;
    if (entry == 0x0C046406u || entry == 0x0C04C3A0u || entry == 0x0C04C3C6u) trace_mpdrv(ram);
    fprintf(stderr, "enter %08x pr %08x sp %08x r4 %08x r5 %08x r6 %08x r7 %08x%c", entry, s->v[16], s->v[15], s->v[4], s->v[5], s->v[6], s->v[7], 10);
    if (entry == 0x0C040154u) fprintf(stderr, "  hdr r4 %08x [r4] %08x r5 %08x%c", s->v[4], vf3_matrix_read(ram, s->v[4], 4), s->v[5], 10);
    if (entry == 0x0C068FE4u) fprintf(stderr, "  scan r4 %08x%c", s->v[4], 10);
    if (entry == 0x0C06911Cu) fprintf(stderr, "  sc r4 %08x r5 %08x [0c113a0c] %08x fr4 %08x fr5 %08x%c", s->v[4], s->v[5], vf3_matrix_read(ram, 0x0C113A0Cu, 4), s->v[25], s->v[26], 10);
    if (entry == 0x0C06911Cu) fprintf(stderr, "  grid [29bcc4+1f0] %08x [29beb4] %08x [1b9610] %08x hdr %08x %08x %08x%c", vf3_matrix_read(ram, 0x0C29BCC4u + 0x1F0u, 4), vf3_matrix_read(ram, 0x0C29BEB4u, 4), vf3_matrix_read(ram, 0x0C1B9610u, 4), vf3_matrix_read(ram, 0x0CBCE800u, 4), vf3_matrix_read(ram, 0x0CBCE804u, 4), vf3_matrix_read(ram, 0x0CBCE808u, 4), 10);
    if (entry == 0x0C0A28D4u) fprintf(stderr, "  rec r4 %08x r5 %08x r6 %08x r7 %08x [r6+0..28] %08x %08x %08x %08x %08x %08x %08x %08x%c", s->v[4], s->v[5], s->v[6], s->v[7], vf3_matrix_read(ram, s->v[6], 4), vf3_matrix_read(ram, s->v[6] + 4, 4), vf3_matrix_read(ram, s->v[6] + 8, 4), vf3_matrix_read(ram, s->v[6] + 12, 4), vf3_matrix_read(ram, s->v[6] + 16, 4), vf3_matrix_read(ram, s->v[6] + 20, 4), vf3_matrix_read(ram, s->v[6] + 24, 4), vf3_matrix_read(ram, s->v[6] + 28, 4), 10);
    if (entry == 0x0C0A28D4u) fprintf(stderr, "  top [0c113a0c] %08x [0c113a18] %08x%c", vf3_matrix_read(ram, 0x0C113A0Cu, 4), vf3_matrix_read(ram, 0x0C113A18u, 4), 10);
    if (entry == 0x0C0A28D4u) fprintf(stderr, "  b0hdr %08x %08x %08x %08x %08x %08x %08x %08x%c", vf3_matrix_read(ram, 0x0C350000u, 4), vf3_matrix_read(ram, 0x0C350004u, 4), vf3_matrix_read(ram, 0x0C350008u, 4), vf3_matrix_read(ram, 0x0C35000Cu, 4), vf3_matrix_read(ram, 0x0C350010u, 4), vf3_matrix_read(ram, 0x0C350014u, 4), vf3_matrix_read(ram, 0x0C350018u, 4), vf3_matrix_read(ram, 0x0C35001Cu, 4), 10);
    if (entry == 0x0C035C60u) fprintf(stderr, "  [0c0ea314] %08x [0c0ea2ec] %08x%c", vf3_matrix_read(ram, 0x0C0EA314u, 4), vf3_matrix_read(ram, 0x0C0EA2ECu, 4), 10);
}

void vf3_native_trace_leave(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int ok)
{
    (void)ram;
    if (!trace_wanted(entry)) return;
    fprintf(stderr, "leave %08x ok %d r0 %08x pc %08x%c", entry, ok, s->v[0], s->pc, 10);
}

/* A tail transfer: the dispatcher resumed at an address the guest reached
 * through a register-indirect jump, so the entry hook never saw it. */
void vf3_native_trace_tail(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram, int ok)
{
    (void)ram; (void)ok;
    if (!trace_wanted(entry)) return;
    if (entry == 0x0C046406u || entry == 0x0C04C3A0u || entry == 0x0C04C3C6u) trace_mpdrv(ram);
    fprintf(stderr, "tail %08x r4 %08x r5 %08x r6 %08x r7 %08x%c",
            entry, s->v[4], s->v[5], s->v[6], s->v[7], 10);
}
