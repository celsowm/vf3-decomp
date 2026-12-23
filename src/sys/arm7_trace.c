/* ARM7 instruction history and optional sequential capture. */
#include "sys/arm7_internal.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* The executed-PC histogram (see arm7.h).  The firmware lives below 0x10000
 * and is 4-byte aligned ARM, so 64 KiB of uint32 is the whole instrumented
 * region.  g_pc_hist is the windowed histogram (reset each report); g_tot is
 * cumulative for the whole run, which is how the rare ring-command handlers
 * (fired once a field at most) stay visible. */
static uint32_t g_pc_hist[0x4000u];
static uint32_t g_tot[0x4000u];

/* Optional sequential executed-PC log (VF3_ARMSEQ), for the melody-gap
 * root-cause work: when enabled, every retired instruction's PC is appended
 * to build/arm_seq.bin as one little-endian uint32, with a second pass gated
 * on VF3_ARMSEQLO/VF3_ARMSEGHI (in retired instruction-count, inclusive) so a
 * window can be captured.  g_seq is a FILE*, kept NULL unless armed. */
static FILE *g_seq;
static uint64_t g_seq_lo, g_seq_hi;
static int g_seq_armed;
static int g_seq_requested;

static void seq_maybe_open(uint64_t icount)
{
    static int checked;
    if (g_seq || g_seq_requested || checked) return;
    if (!getenv("VF3_ARMSEQ")) { checked = 1; return; }
    g_seq_requested = 1;
    const char *lo = getenv("VF3_ARMSEQLO"), *hi = getenv("VF3_ARMSEGHI");
    g_seq_lo = lo ? strtoull(lo, NULL, 0) : 0;
    g_seq_hi = hi ? strtoull(hi, NULL, 0) : UINT64_MAX;
    g_seq = fopen("build/arm_seq.bin", "wb");
    g_seq_armed = g_seq != NULL;
    if (g_seq && icount > g_seq_hi)
        g_seq_armed = 0;
}

static void seq_close(void)
{
    if (g_seq) fclose(g_seq);
    g_seq = NULL;
    g_seq_armed = 0;
    g_seq_requested = 0;
}

void vf3_arm7_seq_close(void) { seq_close(); }

void vf3_arm7_pc_hist_reset(void)
{
    memset(g_pc_hist, 0, sizeof(g_pc_hist));
}


void vf3_arm7_trace_instruction(const vf3_arm7 *cpu)
{
    seq_maybe_open(cpu->instructions);
    if (g_seq_armed && cpu->instructions >= g_seq_lo && cpu->instructions <= g_seq_hi) {
        uint32_t p = cpu->r[15];
        fwrite(&p, 4, 1, g_seq);
    }
    if (cpu->r[15] < 0x10000u) {
        ++g_pc_hist[cpu->r[15] >> 2];
        ++g_tot[cpu->r[15] >> 2];
    }
}

void vf3_arm7_pc_hist_dump(unsigned top)
{
    /* Rank the executed firmware PCs.  Selection sort over the hot ones is
     * fine: the firmware is 16 KiB of addresses, so a scan is cheap. */
    static char scanned[0x4000];
    unsigned i;
    static const uint32_t markers[] = {
        0x62bc,  /* the ring-command dispatcher that A8..AB enter */
        0x671c,  /* the non-A0 track-record walker */
        0x6770,  /* the match arm of that walker */
        0x5e70,  /* the sequencer step loop */
        0x6944,  /* the stream routing entry after a match */
        0x6990,  /* the stream-commit: writes the stream record + jump 5e64 */
        0x69b8,  /* the active-marker store (strb sl,[r2,#0]) */
        0x5f4c,  /* the sequencer note-dispatch jump table */
        0x2454,  /* sequencer enqueue into FIFO 0xa400 (voice on) */
        0x2474,  /* sequencer enqueue into FIFO 0xc200 (voice off/control) */
        0x2578,  /* FIFO 0xc200 dequeue (the voice consumer) */
        0x31e8, 0x3304, 0x1ee0, 0x1f04, 0x264c, 0x3580, 0x3650, /* voice writes */
        0x6dc,   /* the generic echo path */
        0x704,   /* the A0 echo path */
        0xc20,   /* the ISR status==1 songstep branch */
        0xc24,   /* songstep ISR body */
        0xc54,   /* ISR -> 0x5d9c call */
        0x5d9c,  /* song-step: decrements the per-channel note counters */
    };
    memset(scanned, 0, sizeof(scanned));
    fprintf(stderr, "  markers:");
    for (i = 0; i < sizeof(markers) / sizeof(markers[0]); ++i)
        fprintf(stderr, " %04x:%u", markers[i],
                g_tot[markers[i] >> 2]);
    fprintf(stderr, " (tot)");
    fprintf(stderr, "\n");
    while (top--) {
        uint32_t best = 0;
        unsigned bi = (unsigned)-1;
        for (i = 0; i < 0x4000u; ++i) {
            if (scanned[i]) continue;
            if (bi == (unsigned)-1 || g_pc_hist[i] > best) {
                best = g_pc_hist[i];
                bi = i;
            }
        }
        if (bi == (unsigned)-1 || best == 0) break;
        scanned[bi] = 1;
        fprintf(stderr, "  arm pc %04x : %u\n", bi << 2, best);
    }
    vf3_arm7_pc_hist_reset();
}
