/* Replay full-RAM display-list captures through the actual fight-tick hook. */
#include "fight/native_tick.h"
#include "fight/readable_fp.h"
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
    if (argc != 2) { fprintf(stderr, "usage: %s <full-ram-capture>\n", argv[0]); return 2; }
    unsigned tested = 0, incomplete = 0;
    for (unsigned pair = 0; pair < 16; ++pair) {
        uint32_t regs[37], exit_regs[37], xf[16];
        uint8_t *initial, *captured_exit;
        if (!vf3_native_load_snapshot(argv[1], pair, regs, &initial)) break;
        vf3_native_get_xf(xf);
        if (!vf3_native_load_exit(argv[1], pair, exit_regs, &captured_exit)) {
            free(initial); ++incomplete; break;
        }
        uint8_t *native = malloc(VF3_NATIVE_RAM_LEN), *readable = malloc(VF3_NATIVE_RAM_LEN);
        if (!native || !readable) return 2;
        memcpy(native, initial, VF3_NATIVE_RAM_LEN); memcpy(readable, initial, VF3_NATIVE_RAM_LEN); free(initial);
        vf3_native_tick_result ref, got;
        vf3_native_set_stop(regs[VF3_REG_PR]);
        vf3_native_set_xf(xf);
        vf3_sq_reset();
        if (enable(0) || !vf3_native_tick_run(readable, regs, 0x8C048260u, 0, &ref)) {
            fprintf(stderr, "pair %u readable run failed\n", pair); return 1;
        }
        unsigned count = ref.ta_words;
        uint32_t *ta = malloc((count ? count : 1u) * sizeof *ta);
        if (!ta) return 2;
        if (count) memcpy(ta, ref.ta, count * sizeof *ta);
        vf3_native_set_xf(xf);
        vf3_sq_reset();
        if (enable(1) || !vf3_native_tick_run(native, regs, 0x8C048260u, 0, &got) || !got.native_display_calls) {
            fprintf(stderr, "pair %u native run failed or did not reach hook\n", pair); return 1;
        }
        if (got.oob || got.unowned_calls || got.pc != exit_regs[VF3_REG_PR] ||
            memcmp(native, captured_exit, VF3_NATIVE_RAM_LEN) || memcmp(native, readable, VF3_NATIVE_RAM_LEN)) {
            fprintf(stderr, "pair %u RAM, return or runtime error\n", pair); return 1;
        }
        for (int i = 4; i < 16; ++i) if (got.regs[i] != exit_regs[i]) {
            fprintf(stderr, "pair %u r%d %08x != %08x\n", pair, i, got.regs[i], exit_regs[i]); return 1;
        }
        for (int i = 8; i < 16; ++i) if (i != 11 && got.regs[VF3_REG_FR0 + i] != exit_regs[VF3_REG_FR0 + i]) {
            fprintf(stderr, "pair %u fr%d %08x != %08x\n", pair, i,
                    got.regs[VF3_REG_FR0 + i], exit_regs[VF3_REG_FR0 + i]); return 1;
        }
        if (got.ta_words != count || (count && memcmp(got.ta, ta, count * sizeof *ta))) {
            fprintf(stderr, "pair %u TA differs from readable runtime\n", pair); return 1;
        }
        free(ta); free(native); free(readable); free(captured_exit); ++tested;
    }
    if (!tested) { fprintf(stderr, "no complete capture pairs\n"); return 1; }
    printf("display real data: %u complete pairs match; %u trailing entries lack an exit\n", tested, incomplete);
    return 0;
}
