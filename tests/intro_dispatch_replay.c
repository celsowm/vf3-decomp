/* Compare the first intro dispatcher with consecutive Flycast checkpoints. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "fight/family_hooks.h"
#include "fight/native_tick.h"

int vf3_scene_primary_dispatch_c(vf3_matrix_state *, const vf3_ram_map *);
int vf3_intro_logo_wait_c(vf3_matrix_state *, const vf3_ram_map *);
int vf3_intro_demo_start_c(vf3_matrix_state *, const vf3_ram_map *);
int vf3_intro_actor_activate_c(vf3_matrix_state *, const vf3_ram_map *);
int vf3_intro_demo_loop_c(vf3_matrix_state *, const vf3_ram_map *);
int vf3_scene_event_dispatch_c(vf3_matrix_state *, const vf3_ram_map *);

static vf3_matrix_state observed;
static int reached;
static uint32_t watched_target;
static int stop_after_capture;
static unsigned call_trace_count;

static void trace_family_call(uint32_t entry, vf3_matrix_state *state,
                              const vf3_ram_map *ram, int ok)
{
    (void)ram;
    (void)ok;
    if (call_trace_count++ < 128) {
        fprintf(stderr, "call[%u] %08x r4=%08x r5=%08x pr=%08x sp=%08x\n",
                call_trace_count - 1, entry, state->v[4], state->v[5],
                state->v[16], state->v[15]);
    }
}

static int compare_ram_range(const uint8_t *actual, const uint8_t *expected,
                             uint32_t address, size_t bytes)
{
    if (address < VF3_NATIVE_RAM_BASE ||
        (uint64_t)address + bytes > VF3_NATIVE_RAM_BASE + VF3_NATIVE_RAM_LEN) {
        fprintf(stderr, "invalid RAM comparison range %08x/%zu\n", address, bytes);
        return 1;
    }
    const size_t offset = address - VF3_NATIVE_RAM_BASE;
    if (!memcmp(actual + offset, expected + offset, bytes)) return 0;
    for (size_t i = offset; i < offset + bytes; ++i) {
        if (actual[i] != expected[i]) {
            fprintf(stderr, "RAM differs at %08x: %02x expected %02x\n",
                    VF3_NATIVE_RAM_BASE + (unsigned)i, actual[i], expected[i]);
            break;
        }
    }
    return 1;
}

static int capture_target(uint32_t entry, vf3_matrix_state *state,
                          const vf3_ram_map *ram, int *handled)
{
    (void)ram;
    if ((entry & 0x1fffffffu) != watched_target) {
        *handled = 0;
        return 0;
    }
    observed = *state;
    reached = 1;
    *handled = 1;
    state->pc = state->v[16];
    if (stop_after_capture) return 0;
    return 1;
}

int main(int argc, char **argv)
{
    if (argc != 4 || (strcmp(argv[3], "dispatch") && strcmp(argv[3], "logo") &&
                      strcmp(argv[3], "substate4-boundary") && strcmp(argv[3], "substate5") &&
                      strcmp(argv[3], "latch") && strcmp(argv[3], "event-callback") &&
                      strcmp(argv[3], "event-target-trace") &&
                      strcmp(argv[3], "event-target-native"))) {
        fprintf(stderr, "usage: %s <entry> <target> <dispatch|logo|substate4-boundary|substate5|latch|event-callback|event-target-trace|event-target-native>\n", argv[0]);
        return 2;
    }
    if (!strcmp(argv[3], "event-target-native")) {
        uint32_t input_regs[37], expected_regs[37];
        uint8_t *ram = NULL, *reference = NULL;
        if (!vf3_native_load_snapshot(argv[2], 0, expected_regs, &reference) ||
            !vf3_native_load_snapshot(argv[1], 0, input_regs, &ram)) {
            fprintf(stderr, "cannot load callback entry/return checkpoints\n");
            free(ram); free(reference);
            return 2;
        }
        vf3_native_set_stop(0x0c0c6206u);
        vf3_native_tick_result result;
        const int tick_ok = vf3_native_tick_run(ram, input_regs, 0x0c0a7f5au,
                                                0x0c16b880u, &result);
        vf3_native_set_stop(0);
        int failed = !tick_ok || !result.ok || result.pc != 0x0c0c6206u ||
                     result.oob != 0;
        for (unsigned i = 0; i < 37; ++i) {
            if (result.regs[i] != expected_regs[i]) {
                fprintf(stderr, "register %u: %08x expected %08x\n",
                        i, result.regs[i], expected_regs[i]);
                failed = 1;
            }
        }
        if (memcmp(ram, reference, VF3_NATIVE_RAM_LEN)) {
            (void)compare_ram_range(ram, reference, VF3_NATIVE_RAM_BASE,
                                    VF3_NATIVE_RAM_LEN);
            failed = 1;
        }
        fprintf(stderr, "native callback: %u device reads, %u readable calls, %u oob\n",
                result.device_reads, result.readable_calls, result.oob);
        free(ram); free(reference);
        printf("intro event-target native/device replay: %s\n",
               failed ? "FAIL" : "PASS");
        return failed;
    }
    uint32_t input[37], expected[37];
    uint8_t *ram = NULL, *reference = NULL;
    if (!vf3_native_load_snapshot(argv[1], 0, input, &ram) ||
        !vf3_native_load_snapshot(argv[2], 0, expected, &reference)) {
        fprintf(stderr, "cannot load reference checkpoints\n");
        free(ram);
        free(reference);
        return 2;
    }
    vf3_ram_win window = {.data = ram, .base = 0x0c000000u, .len = VF3_NATIVE_RAM_LEN};
    vf3_ram_map map = {0};
    map.wins = &window;
    map.n = 1;
    vf3_matrix_state state = {0};
    memcpy(state.v, input, sizeof input);
    state.budget = 4000000;
    vf3_family_tail_retry = 1;
    vf3_sq_model = 1;
    state.gbr = 0x0c16b880u;
    state.gbr_known = 1;
    if (!strcmp(argv[3], "event-target-trace")) {
        vf3_family_tail_retry = 1;
        vf3_family_enter = trace_family_call;
        const int ok = vf3_matrix_family(0x0c0a7f5au, &state, &map);
        vf3_family_enter = NULL;
        fprintf(stderr, "trace finished ok=%d calls=%u oob=%u pc=%08x failed=%08x lost=%08x\n",
                ok, call_trace_count, map.oob, state.pc, state.failed_pc,
                state.lost_pc);
        free(ram);
        free(reference);
        return ok ? 0 : 1;
    }
    watched_target = !strcmp(argv[3], "dispatch") ? 0x0c096d3cu :
                     !strcmp(argv[3], "substate4-boundary") ? 0x0c0c61a8u :
                     !strcmp(argv[3], "event-callback") ? 0x0c0a7f5au : 0x0c096d5eu;
    stop_after_capture = !strcmp(argv[3], "substate4-boundary") ||
                         !strcmp(argv[3], "event-callback");
    vf3_family_override = capture_target;
    const int ok = !strcmp(argv[3], "latch") ? vf3_intro_actor_activate_c(&state, &map) :
                   !strcmp(argv[3], "dispatch") ? vf3_scene_primary_dispatch_c(&state, &map) :
                   !strcmp(argv[3], "substate4-boundary") ? vf3_intro_demo_start_c(&state, &map) :
                   !strcmp(argv[3], "event-callback") ? vf3_scene_event_dispatch_c(&state, &map) :
                   !strcmp(argv[3], "substate5") ? vf3_intro_demo_loop_c(&state, &map) :
                                                   vf3_intro_logo_wait_c(&state, &map);
    if (!strcmp(argv[3], "latch")) {
        observed = state;
        reached = 1;
    }
    vf3_family_override = NULL;
    int failed = (!ok && !stop_after_capture) || !reached || map.oob;
    if (failed) {
        fprintf(stderr, "ok=%d reached=%d oob=%u lost_pc=%08x failed_pc=%08x pc=%08x budget=%08x FPSCR=%08x R4=%08x R5=%08x\n",
                ok, reached, map.oob, state.lost_pc, state.failed_pc, state.pc,
                state.budget, state.v[18], state.v[4], state.v[5]);
    }
    for (unsigned i = 0; i < 37; ++i) {
        if (observed.v[i] != expected[i]) {
            fprintf(stderr, "register %u: %08x expected %08x\n", i, observed.v[i], expected[i]);
            failed = 1;
        }
    }
    if (stop_after_capture) {
        if (!strcmp(argv[3], "event-callback")) {
            /* The observer labels the snapshot at PC+2 while retaining the
             * pre-instruction registers. Compare the callback entry SP,
             * including the event dispatcher's complete stack frame. */
            failed |= compare_ram_range(ram, reference, expected[15], 36);
        } else {
            failed |= compare_ram_range(ram, reference, 0x0c31fa38u, 12);
            failed |= compare_ram_range(ram, reference, 0x0c29b864u, 32);
            failed |= compare_ram_range(ram, reference, 0x0c2a0974u, 2);
        }
    } else if (memcmp(ram, reference, VF3_NATIVE_RAM_LEN)) {
        (void)compare_ram_range(ram, reference, VF3_NATIVE_RAM_BASE,
                                VF3_NATIVE_RAM_LEN);
        failed = 1;
    }
    free(ram);
    free(reference);
    printf("intro %s checkpoint (registers and %s RAM): %s\n", argv[3],
           !stop_after_capture ? "full" :
           !strcmp(argv[3], "event-callback") ? "local stack" :
                                                   "scene, descriptor, local stack",
           failed ? "FAIL" : "PASS");
    return failed;
}
