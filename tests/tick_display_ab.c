/* Compare a captured tick with and without the opt-in display walker. */
#include "fight/native_tick.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
void vf3_sq_reset(void);
static int enable(int value)
{
#ifdef _WIN32
    return _putenv(value ? "VF3_NATIVE_DISPLAY_LIST=1" : "VF3_NATIVE_DISPLAY_LIST=0");
#else
    return setenv("VF3_NATIVE_DISPLAY_LIST", value ? "1" : "0", 1);
#endif
}
int main(int argc, char **argv)
{
    if (argc != 2 && !(argc == 3 && !strcmp(argv[2], "--recorded"))) {
        fprintf(stderr, "usage: %s <full-ram-tick-capture> [--recorded]\n", argv[0]); return 2;
    }
    uint32_t exit_regs[37]; uint8_t *exit_ram = NULL;
    if (argc == 3) {
        if (!vf3_native_load_exit(argv[1], 0, exit_regs, &exit_ram)) return 2;
        vf3_native_set_stop(exit_regs[16]);
    }
    uint32_t regs[37], xf[16]; uint8_t *initial;
    if (!vf3_native_load_snapshot(argv[1], 0, regs, &initial)) return 2;
    vf3_native_get_xf(xf);
    uint8_t *a = malloc(VF3_NATIVE_RAM_LEN), *b = malloc(VF3_NATIVE_RAM_LEN);
    if (!a || !b) return 2;
    memcpy(a, initial, VF3_NATIVE_RAM_LEN); memcpy(b, initial, VF3_NATIVE_RAM_LEN);
    vf3_native_tick_result base, native;
    vf3_native_set_xf(xf); vf3_sq_reset();
    if (enable(0)) return 2;
    vf3_native_tick_run(a, regs, 0x8C09616Au, 0x0C16B880u, &base);
    uint32_t *ta = malloc((base.ta_words ? base.ta_words : 1u) * sizeof *ta);
    if (!ta) return 2;
    if (base.ta_words) memcpy(ta, base.ta, base.ta_words * sizeof *ta);
    vf3_native_set_xf(xf); vf3_sq_reset();
    if (enable(1)) return 2;
    vf3_native_tick_run(b, regs, 0x8C09616Au, 0x0C16B880u, &native);
    printf("readable ok=%d pc=%08x; native ok=%d pc=%08x display_calls=%u\n",
           base.ok, base.pc, native.ok, native.pc, native.native_display_calls);
    if (!native.native_display_calls || base.ok != native.ok || base.pc != native.pc ||
        base.failed_pc != native.failed_pc || base.unowned_calls != native.unowned_calls ||
        base.oob != native.oob || base.ta_words != native.ta_words ||
        (base.ta_words && memcmp(ta, native.ta, base.ta_words * sizeof *ta))) {
        fprintf(stderr, "tick status or TA differs\n"); return 1;
    }
    for (int i = 0; i < 54; ++i) if (base.regs[i] != native.regs[i]) {
        fprintf(stderr, "register %d: %08x != %08x\n", i, base.regs[i], native.regs[i]); return 1;
    }
    if (memcmp(a, b, VF3_NATIVE_RAM_LEN)) {
        for (uint32_t i = 0; i < VF3_NATIVE_RAM_LEN; ++i) if (a[i] != b[i]) {
            fprintf(stderr, "RAM %08x: %02x != %02x\n", VF3_NATIVE_RAM_BASE + i, a[i], b[i]); break;
        }
        return 1;
    }
    printf("tick states and %u TA words match\n", base.ta_words);
    if (exit_ram) {
        unsigned bytes = 0, clusters = 0, shown = 0, recorded_only = 0, runtime_only = 0, both = 0;
        uint32_t first = 0, last = 0;
        for (uint32_t i = 0; i < VF3_NATIVE_RAM_LEN; ++i) {
            if (a[i] == exit_ram[i]) continue;
            if (a[i] == initial[i]) ++recorded_only;
            else if (exit_ram[i] == initial[i]) ++runtime_only;
            else ++both;
            if (!bytes || i - last >= 4096u) {
                if (bytes) printf("recorded RAM cluster %08x..%08x\n", VF3_NATIVE_RAM_BASE + first, VF3_NATIVE_RAM_BASE + last);
                first = i; ++clusters; shown = 0;
            }
            if (shown++ < 4u)
                printf("  %08x: entry %02x runtime %02x recorded %02x\n", VF3_NATIVE_RAM_BASE + i, initial[i], a[i], exit_ram[i]);
            last = i; ++bytes;
        }
        if (bytes) printf("recorded RAM cluster %08x..%08x\n", VF3_NATIVE_RAM_BASE + first, VF3_NATIVE_RAM_BASE + last);
        printf("recorded exit: %u differing bytes in %u clusters\n", bytes, clusters);
        printf("differences from entry: recorded only %u, runtime only %u, both changed %u\n", recorded_only, runtime_only, both);
        free(exit_ram);
        if (bytes) { free(initial); free(ta); free(a); free(b); return 1; }
    }
    free(initial); free(ta); free(a); free(b);
    return base.ok ? 0 : 3; /* matching partial runs do not establish a completed tick */
}
