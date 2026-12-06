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
int vf3_scene_object_dispatch_c(vf3_matrix_state *, const vf3_ram_map *);
int vf3_scene_object_current_set_c(vf3_matrix_state *, const vf3_ram_map *);
int vf3_scene_object_method_enumerate_c(vf3_matrix_state *, const vf3_ram_map *);
int vf3_scene_object_method_dispatch_c(vf3_matrix_state *, const vf3_ram_map *, uint32_t);
int vf3_scene_object_enumerate_c(vf3_matrix_state *, const vf3_ram_map *);
int vf3_scene_object_string_match_c(vf3_matrix_state *, const vf3_ram_map *, uint32_t);
int vf3_scene_object_initialize_c(vf3_matrix_state *, const vf3_ram_map *);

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
        fprintf(stderr, "call[%u] %08x r0-r7=%08x,%08x,%08x,%08x,%08x,%08x,%08x,%08x "
                        "pr=%08x sp=%08x\n",
                call_trace_count - 1, entry, state->v[0], state->v[1],
                state->v[2], state->v[3], state->v[4], state->v[5],
                state->v[6], state->v[7], state->v[16], state->v[15]);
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

static int compare_ram_delta(const uint8_t *ref_entry, const uint8_t *ref_exit,
                             const uint8_t *port_entry, const uint8_t *port_exit)
{
    size_t changed_ref = 0, changed_port = 0, mismatched = 0;
    unsigned ranges = 0;
    size_t start = 0;
    int in_range = 0;
    const int print_all = getenv("VF3_RAM_DIFF_ALL") != NULL;
    const int print_values = getenv("VF3_RAM_DIFF_VALUES") != NULL;
    for (size_t i = 0; i <= VF3_NATIVE_RAM_LEN; ++i) {
        int differs = 0;
        if (i < VF3_NATIVE_RAM_LEN) {
            const int ref_changed = ref_entry[i] != ref_exit[i];
            const int port_changed = port_entry[i] != port_exit[i];
            changed_ref += ref_changed != 0;
            changed_port += port_changed != 0;
            differs = ref_entry[i] != port_entry[i] ||
                      ref_exit[i] != port_exit[i] ||
                      ref_changed != port_changed;
            mismatched += differs != 0;
            if (differs && print_values) {
                fprintf(stderr, "RAM byte %08x: entry %02x ref %02x port %02x; changed %u/%u\n",
                        VF3_NATIVE_RAM_BASE + (unsigned)i, ref_entry[i], ref_exit[i],
                        port_exit[i], ref_changed, port_changed);
            }
        }
        if (differs) {
            if (!in_range) { start = i; in_range = 1; }
        } else if (in_range) {
            if (ranges < 32 || print_all) {
                fprintf(stderr, "RAM delta differs %08x..%08x (%zu bytes)\n",
                        VF3_NATIVE_RAM_BASE + (unsigned)start,
                        VF3_NATIVE_RAM_BASE + (unsigned)i - 1,
                        i - start);
            }
            ++ranges;
            in_range = 0;
        }
    }
    fprintf(stderr, "RAM delta: reference changed %zu bytes, port changed %zu; "
                    "%zu bytes differ in %u ranges%s\n",
            changed_ref, changed_port, mismatched, ranges,
            ranges > 32 ? " (first 32 shown)" : "");
    return mismatched != 0;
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

static int parser_capture_scan(const char *first_entry_path)
{
    char entry_path[1024], exit_path[1024];
    const char *slash = strrchr(first_entry_path, '\\');
    const char *forward = strrchr(first_entry_path, '/');
    if (!slash || (forward && forward > slash)) slash = forward;
    if (!slash) return 2;
    const size_t dir_len = (size_t)(slash - first_entry_path) + 1;
    unsigned passed = 0;
    for (unsigned specimen = 0;; ++specimen) {
        if (snprintf(entry_path, sizeof entry_path,
                     "%.*sreference_state.bin.0c043594.%06u",
                     (int)dir_len, first_entry_path, specimen) >= (int)sizeof entry_path ||
            snprintf(exit_path, sizeof exit_path,
                     "%.*sreference_state.bin.0c0437f0.%06u",
                     (int)dir_len, first_entry_path, specimen) >= (int)sizeof exit_path)
            return 2;
        uint32_t input_regs[37], expected_regs[37];
        uint8_t *input_ram = NULL, *expected_ram = NULL;
        if (!vf3_native_load_snapshot(entry_path, 0, input_regs, &input_ram)) {
            if (specimen == 0) {
                fprintf(stderr, "cannot open first parser capture: %s\n", entry_path);
                return 2;
            }
            break;
        }
        FILE *exit_file = fopen(exit_path, "rb");
        if (!exit_file) { free(input_ram); break; }
        fseek(exit_file, 0, SEEK_END);
        const long exit_bytes = ftell(exit_file);
        fclose(exit_file);
        if (exit_bytes == 0) { free(input_ram); break; }
        if (!vf3_native_load_snapshot(exit_path, 0, expected_regs, &expected_ram)) {
            fprintf(stderr, "cannot open matching parser return: %s\n", exit_path);
            free(input_ram);
            return 2;
        }
        uint8_t *generated_ram = malloc(VF3_NATIVE_RAM_LEN);
        if (!generated_ram) { free(input_ram); free(expected_ram); return 2; }
        memcpy(generated_ram, input_ram, VF3_NATIVE_RAM_LEN);
        vf3_ram_win input_window = {.data = input_ram,
                                    .base = VF3_NATIVE_RAM_BASE,
                                    .len = VF3_NATIVE_RAM_LEN};
        vf3_ram_win generated_window = {.data = generated_ram,
                                        .base = VF3_NATIVE_RAM_BASE,
                                        .len = VF3_NATIVE_RAM_LEN};
        vf3_ram_map input_map = {.wins = &input_window, .n = 1};
        vf3_ram_map generated_map = {.wins = &generated_window, .n = 1};
        vf3_matrix_state readable = {0}, generated = {0};
        memcpy(readable.v, input_regs, sizeof input_regs);
        generated = readable;
        readable.budget = generated.budget = 4000000;
        readable.gbr = generated.gbr = 0x0c16b880u;
        readable.gbr_known = generated.gbr_known = 1;
        const int generated_ok = vf3_next_adapter(0x0c043592u, &generated,
                                                   &generated_map);
        const int readable_ok = vf3_scene_object_string_match_c(
            &readable, &input_map, 0x0c043592u);
        int failed = !generated_ok || !readable_ok || input_map.oob ||
                     generated_map.oob || readable.pc != generated.pc ||
                     readable.pc != 0x0c0437eeu;
        for (unsigned reg = 0; reg < 37; ++reg)
            failed |= readable.v[reg] != generated.v[reg] ||
                      readable.v[reg] != expected_regs[reg];
        failed |= memcmp(input_ram, generated_ram, VF3_NATIVE_RAM_LEN) != 0 ||
                  memcmp(input_ram, expected_ram, VF3_NATIVE_RAM_LEN) != 0;
        free(input_ram);
        free(expected_ram);
        free(generated_ram);
        if (failed) {
            fprintf(stderr, "string parser C/generated/oracle mismatch at sample %u\n",
                    specimen);
            return 1;
        }
        ++passed;
    }
    const char *lhs[] = {"Fight", "WOLF", "", "", "a"};
    const char *rhs[] = {"fIGHT", "wolfX", "", "a", ""};
    const uint32_t results[] = {1, 0, 1, 0, 0};
    const uint32_t entries[] = {0x0c043592u, 0x0c04356eu};
    const uint32_t returns[] = {0x0c0437eeu, 0x0c0437deu};
    for (unsigned variant = 0; variant < sizeof entries / sizeof entries[0]; ++variant)
    for (unsigned sample = 0; sample < sizeof results / sizeof results[0]; ++sample) {
        uint8_t *c_ram = calloc(1, VF3_NATIVE_RAM_LEN);
        uint8_t *generated_ram = calloc(1, VF3_NATIVE_RAM_LEN);
        if (!c_ram || !generated_ram) { free(c_ram); free(generated_ram); return 2; }
        const uint32_t lhs_addr = VF3_NATIVE_RAM_BASE + 0x1000u;
        const uint32_t rhs_addr = VF3_NATIVE_RAM_BASE + 0x1100u;
        memcpy(c_ram + (lhs_addr - VF3_NATIVE_RAM_BASE), lhs[sample],
               strlen(lhs[sample]) + 1);
        memcpy(c_ram + (rhs_addr - VF3_NATIVE_RAM_BASE), rhs[sample],
               strlen(rhs[sample]) + 1);
        memcpy(generated_ram, c_ram, VF3_NATIVE_RAM_LEN);
        vf3_ram_win c_window = {.data = c_ram, .base = VF3_NATIVE_RAM_BASE,
                                .len = VF3_NATIVE_RAM_LEN};
        vf3_ram_win generated_window = {.data = generated_ram,
                                        .base = VF3_NATIVE_RAM_BASE,
                                        .len = VF3_NATIVE_RAM_LEN};
        vf3_ram_map c_map = {.wins = &c_window, .n = 1};
        vf3_ram_map generated_map = {.wins = &generated_window, .n = 1};
        vf3_matrix_state c_state = {0}, generated_state = {0};
        for (unsigned reg = 0; reg < 37; ++reg)
            c_state.v[reg] = 0x100u + reg;
        c_state.v[4] = lhs_addr;
        c_state.v[5] = rhs_addr;
        c_state.v[16] = returns[variant];
        c_state.v[17] = 0x60000100u;
        c_state.budget = 4000000;
        c_state.gbr = 0x0c16b880u;
        c_state.gbr_known = 1;
        generated_state = c_state;
        const int c_ok = vf3_scene_object_string_match_c(
            &c_state, &c_map, entries[variant]);
        const int generated_ok = vf3_next_adapter(entries[variant],
                                                   &generated_state,
                                                   &generated_map);
        int failed = !c_ok || !generated_ok || c_map.oob || generated_map.oob ||
                     c_state.v[0] != (variant == 0 ? results[sample] :
                                      sample == 2 ? 1u : 0u) ||
                     c_state.pc != returns[variant] ||
                     c_state.pc != generated_state.pc ||
                     memcmp(c_state.v, generated_state.v, sizeof c_state.v) ||
                     memcmp(c_ram, generated_ram, VF3_NATIVE_RAM_LEN);
        free(c_ram);
        free(generated_ram);
        if (failed) {
            fprintf(stderr, "synthetic parser variant %u case %u failed\n",
                    variant, sample);
            fprintf(stderr, "pc=%08x/%08x r0=%08x/%08x T=%u/%u oob=%u/%u\n",
                    c_state.pc, generated_state.pc, c_state.v[0],
                    generated_state.v[0], c_state.v[17] & 1u,
                    generated_state.v[17] & 1u, c_map.oob, generated_map.oob);
            for (unsigned reg = 0; reg < 37; ++reg)
                if (c_state.v[reg] != generated_state.v[reg])
                    fprintf(stderr, "r%u=%08x/%08x\n", reg,
                            c_state.v[reg], generated_state.v[reg]);
            return 1;
        }
    }
    printf("intro string parser C/generated/oracle replay: %u captured + %u synthetic PASS\n",
           passed, (unsigned)(sizeof results / sizeof results[0]) *
                   (unsigned)(sizeof entries / sizeof entries[0]));
    return passed ? 0 : 1;
}

static int method_init_replay(const char *entry_path, const char *exit_path,
                              unsigned specimen, int verbose)
{
    uint32_t input_regs[37], expected_regs[37];
    uint8_t *ram = NULL, *reference = NULL;
    if (!vf3_native_load_snapshot(entry_path, 0, input_regs, &ram) ||
        !vf3_native_load_snapshot(exit_path, 0, expected_regs, &reference)) {
        free(ram); free(reference);
        return 2;
    }
    uint8_t *generated_ram = malloc(VF3_NATIVE_RAM_LEN);
    if (!generated_ram) { free(ram); free(reference); return 2; }
    memcpy(generated_ram, ram, VF3_NATIVE_RAM_LEN);
    vf3_ram_win window = {.data = ram, .base = VF3_NATIVE_RAM_BASE,
                          .len = VF3_NATIVE_RAM_LEN};
    vf3_ram_win generated_window = {.data = generated_ram,
                                    .base = VF3_NATIVE_RAM_BASE,
                                    .len = VF3_NATIVE_RAM_LEN};
    vf3_ram_map map = {.wins = &window, .n = 1};
    vf3_ram_map generated_map = {.wins = &generated_window, .n = 1};
    vf3_matrix_state state = {0}, generated = {0};
    memcpy(state.v, input_regs, sizeof input_regs);
    state.budget = 4000000;
    state.gbr = 0x0c16b880u;
    state.gbr_known = 1;
    generated = state;
    const int generated_ok = vf3_next_adapter(0x0c0350deu, &generated,
                                               &generated_map);
    const int readable_ok = vf3_scene_object_initialize_c(&state, &map);
    int failed = !generated_ok || !readable_ok || map.oob != generated_map.oob ||
                 state.pc != generated.pc || state.failed_pc != generated.failed_pc ||
                 state.lost_pc != generated.lost_pc;
    for (unsigned i = 0; i < 37; ++i) {
        if (state.v[i] != generated.v[i] || state.v[i] != expected_regs[i]) {
            fprintf(stderr, "sample %u r%u readable=%08x generated=%08x oracle=%08x\n",
                    specimen, i, state.v[i], generated.v[i], expected_regs[i]);
            failed = 1;
        }
    }
    if (memcmp(ram, generated_ram, VF3_NATIVE_RAM_LEN)) {
        fprintf(stderr, "sample %u readable/generated RAM mismatch\n", specimen);
        (void)compare_ram_range(ram, generated_ram, VF3_NATIVE_RAM_BASE,
                                VF3_NATIVE_RAM_LEN);
        failed = 1;
    }
    /* The method's stores are all within the object at R4, offsets 0..77.
     * The Flycast observer can sample a separate frame-side write at
     * 0x0c00e000 between this method's RTS and the next captured PC; the
     * generated execution has no such write either. Compare the object's
     * complete write span to the oracle and keep the full-RAM C/generated
     * comparison above strict. */
    if (compare_ram_range(ram, reference, input_regs[4], 78)) {
        fprintf(stderr, "sample %u object write span differs from Flycast\n", specimen);
        failed = 1;
    }
    if (verbose) {
        fprintf(stderr, "sample=%u object=%08x active=%04x result=%08x pc=%08x\n",
                specimen, input_regs[4],
                (unsigned)vf3_matrix_read(&map, input_regs[4] + 72u, 2),
                state.v[0], state.pc);
        printf("intro scene-object initializer C/generated/oracle replay: %s\n",
               failed ? "FAIL" : "PASS");
    }
    free(ram); free(reference); free(generated_ram);
    return failed ? 1 : 0;
}

static int method_init_capture_scan(const char *first_entry_path)
{
    const char *slash = strrchr(first_entry_path, '\\');
    const char *forward = strrchr(first_entry_path, '/');
    if (!slash || (forward && forward > slash)) slash = forward;
    if (!slash) return 2;
    const size_t dir_len = (size_t)(slash - first_entry_path) + 1;
    char entry_path[1024], exit_path[1024];
    unsigned passed = 0;
    for (unsigned specimen = 0;; ++specimen) {
        if (snprintf(entry_path, sizeof entry_path,
                     "%.*sreference_state.bin.0c0350e0.%06u",
                     (int)dir_len, first_entry_path, specimen) >= (int)sizeof entry_path ||
            snprintf(exit_path, sizeof exit_path,
                     "%.*sreference_state.bin.0c03519a.%06u",
                     (int)dir_len, first_entry_path, specimen) >= (int)sizeof exit_path)
            return 2;
        FILE *entry_file = fopen(entry_path, "rb");
        FILE *exit_file = fopen(exit_path, "rb");
        if (!entry_file || !exit_file) {
            if (entry_file) fclose(entry_file);
            if (exit_file) fclose(exit_file);
            break;
        }
        fclose(entry_file);
        fclose(exit_file);
        const int result = method_init_replay(entry_path, exit_path, specimen, 0);
        if (result) {
            fprintf(stderr, "scene-object initializer mismatch at sample %u\n", specimen);
            return result;
        }
        ++passed;
    }
    printf("intro scene-object initializer C/generated/oracle replay: %u specimens PASS\n",
           passed);
    return passed ? 0 : 1;
}

static int current_set_replay(const char *entry_path)
{
    const char *slash = strrchr(entry_path, '\\');
    const char *forward = strrchr(entry_path, '/');
    if (!slash || (forward && forward > slash)) slash = forward;
    if (!slash) return 2;
    const size_t dir_len = (size_t)(slash - entry_path) + 1;
    unsigned passed = 0;
    char path[1024];
    for (unsigned specimen = 0;; ++specimen) {
        if (snprintf(path, sizeof path, "%.*sreference_state.bin.0c03484a.%06u",
                     (int)dir_len, entry_path, specimen) >= (int)sizeof path)
            return 2;
        uint32_t input[37];
        uint8_t *ram = NULL;
        if (!vf3_native_load_snapshot(path, 0, input, &ram)) {
            if (!specimen) return 2;
            break;
        }
        uint8_t *generated_ram = malloc(VF3_NATIVE_RAM_LEN);
        if (!generated_ram) { free(ram); return 2; }
        memcpy(generated_ram, ram, VF3_NATIVE_RAM_LEN);
        vf3_ram_win window = {.data = ram, .base = VF3_NATIVE_RAM_BASE,
                              .len = VF3_NATIVE_RAM_LEN};
        vf3_ram_win generated_window = {.data = generated_ram,
                                        .base = VF3_NATIVE_RAM_BASE,
                                        .len = VF3_NATIVE_RAM_LEN};
        vf3_ram_map map = {.wins = &window, .n = 1};
        vf3_ram_map generated_map = {.wins = &generated_window, .n = 1};
        vf3_matrix_state readable = {0}, generated = {0};
        memcpy(readable.v, input, sizeof input);
        memcpy(generated.v, input, sizeof input);
        readable.budget = generated.budget = 4000000;
        readable.gbr = generated.gbr = 0x0c16b880u;
        readable.gbr_known = generated.gbr_known = 1;
        const int c_ok = vf3_scene_object_current_set_c(&readable, &map);
        const int generated_ok = vf3_next_adapter(0x0c034848u, &generated,
                                                   &generated_map);
        int failed = !c_ok || !generated_ok || readable.pc != generated.pc ||
                     map.oob != generated_map.oob;
        for (unsigned i = 0; i < 37; ++i)
            if (readable.v[i] != generated.v[i]) failed = 1;
        if (memcmp(ram, generated_ram, VF3_NATIVE_RAM_LEN)) failed = 1;
        free(ram);
        free(generated_ram);
        if (failed) {
            fprintf(stderr, "scene-object current-set mismatch at sample %u\n", specimen);
            return 1;
        }
        ++passed;
    }
    printf("intro scene-object current-set C/generated replay: %u captured entries PASS\n",
           passed);
    return passed ? 0 : 1;
}

static int scene_native_differential_scan(const char *first_entry_path,
                                          const char *snapshot_pc,
                                          uint32_t entry)
{
    const char *slash = strrchr(first_entry_path, '\\');
    const char *forward = strrchr(first_entry_path, '/');
    if (!slash || (forward && forward > slash)) slash = forward;
    if (!slash) return 2;
    const size_t dir_len = (size_t)(slash - first_entry_path) + 1;
    char path[1024];
    unsigned passed = 0;
    for (unsigned specimen = 0;; ++specimen) {
        if (snprintf(path, sizeof path, "%.*sreference_state.bin.%s.%06u",
                     (int)dir_len, first_entry_path, snapshot_pc, specimen) >= (int)sizeof path)
            return 2;
        uint32_t regs[37];
        uint8_t *ram_c = NULL;
        if (!vf3_native_load_snapshot(path, 0, regs, &ram_c)) {
            if (!specimen) return 2;
            break;
        }
        uint8_t *ram_generated = malloc(VF3_NATIVE_RAM_LEN);
        if (!ram_generated) { free(ram_c); return 2; }
        memcpy(ram_generated, ram_c, VF3_NATIVE_RAM_LEN);
        vf3_native_tick_result c_result, generated_result;
        vf3_native_set_stop(regs[16]);
        vf3_native_set_generated_root(0);
        vf3_native_set_readable_root(entry);
        const int c_ok = vf3_native_tick_run(ram_c, regs, entry,
                                              0x0c16b880u, &c_result);
        vf3_native_set_readable_root(0);
        vf3_native_set_generated_root(entry);
        const int generated_ok = vf3_native_tick_run(ram_generated, regs,
                                                      entry, 0x0c16b880u,
                                                      &generated_result);
        vf3_native_set_generated_root(0);
        vf3_native_set_stop(0);
        int failed = !c_ok || !generated_ok || c_result.pc != generated_result.pc ||
                     c_result.oob != generated_result.oob ||
                     c_result.unowned_calls != generated_result.unowned_calls;
        for (unsigned i = 0; i < 37; ++i) {
            if (c_result.regs[i] != generated_result.regs[i]) {
                fprintf(stderr, "scene method reg[%u]: C %08x adapter %08x\n",
                        i, c_result.regs[i], generated_result.regs[i]);
                failed = 1;
            }
        }
        if (memcmp(ram_c, ram_generated, VF3_NATIVE_RAM_LEN)) {
            (void)compare_ram_range(ram_c, ram_generated, VF3_NATIVE_RAM_BASE,
                                    VF3_NATIVE_RAM_LEN);
            for (uint32_t i = 0; i < VF3_NATIVE_RAM_LEN; ++i) {
                if (ram_c[i] == ram_generated[i]) continue;
                const uint32_t start = i > 8u ? i - 8u : 0u;
                fprintf(stderr, "native differential bytes @%08x:",
                        VF3_NATIVE_RAM_BASE + start);
                for (uint32_t j = start; j < start + 24u && j < VF3_NATIVE_RAM_LEN; ++j)
                    fprintf(stderr, " %02x/%02x", ram_c[j], ram_generated[j]);
                fputc('\n', stderr);
                break;
            }
            failed = 1;
        }
        free(ram_c);
        free(ram_generated);
        if (failed) {
            fprintf(stderr, "native C/adapter differential %08x sample %u: C %d pc=%08x oob=%u; adapter %d pc=%08x oob=%u\n",
                    entry,
                    specimen, c_ok, c_result.pc, c_result.oob, generated_ok,
                    generated_result.pc, generated_result.oob);
            return 1;
        }
        ++passed;
    }
    printf("intro native C/adapter replay %08x: %u captured entries PASS\n", entry,
           passed);
    return passed ? 0 : 1;
}

static int scene_method_native_scan(const char *first_entry_path)
{
    return scene_native_differential_scan(first_entry_path, "0c03513c",
                                          0x0c03513au);
}

int main(int argc, char **argv)
{
    if (argc != 4 || (strcmp(argv[3], "dispatch") && strcmp(argv[3], "logo") &&
                      strcmp(argv[3], "substate4-boundary") && strcmp(argv[3], "substate5") &&
                      strcmp(argv[3], "latch") && strcmp(argv[3], "event-callback") &&
                      strcmp(argv[3], "event-target-trace") &&
                      strcmp(argv[3], "event-target-native") &&
                      strcmp(argv[3], "event-target-generated-native") &&
                      strcmp(argv[3], "event-virtual-dispatch") &&
                      strcmp(argv[3], "event-parser-child") &&
                      strcmp(argv[3], "event-parser-scan") &&
                      strcmp(argv[3], "event-object-enumerate") &&
                      strcmp(argv[3], "event-method52-dispatch") &&
                      strcmp(argv[3], "event-method24-dispatch") &&
                      strcmp(argv[3], "event-current-set") &&
                      strcmp(argv[3], "event-method-enumerate-native") &&
                      strcmp(argv[3], "event-object-355ca-native") &&
                      strcmp(argv[3], "event-object-357bc-native") &&
                      strcmp(argv[3], "event-object-431da-native") &&
                      strcmp(argv[3], "event-cache-050e8a-native") &&
                      strcmp(argv[3], "event-cache-0510b0-native") &&
                      strcmp(argv[3], "event-cache-050ee6-native") &&
                      strcmp(argv[3], "event-cache-050c60-native") &&
                      strcmp(argv[3], "event-object-vector-native") &&
                      strcmp(argv[3], "event-string-hash-native") &&
                      strcmp(argv[3], "event-method-init") &&
                      strcmp(argv[3], "event-method-init-scan"))) {
        fprintf(stderr, "usage: %s <entry> <target> <dispatch|logo|substate4-boundary|substate5|latch|event-callback|event-target-trace|event-target-native|event-target-generated-native|event-virtual-dispatch|event-parser-child|event-parser-scan|event-object-enumerate|event-method52-dispatch|event-method24-dispatch|event-current-set|event-method-init|event-method-init-scan|event-method-enumerate-native|event-object-355ca-native|event-object-357bc-native|event-object-431da-native|event-cache-050e8a-native|event-cache-050ee6-native|event-cache-050c60-native|event-object-vector-native|event-cache-0510b0-native|event-string-hash-native>\n", argv[0]);
        return 2;
    }
    if (!strcmp(argv[3], "event-parser-scan"))
        return parser_capture_scan(argv[1]);
    if (!strcmp(argv[3], "event-method-init-scan"))
        return method_init_capture_scan(argv[1]);
    if (!strcmp(argv[3], "event-current-set"))
        return current_set_replay(argv[1]);
    if (!strcmp(argv[3], "event-method-enumerate-native"))
        return scene_method_native_scan(argv[1]);
    if (!strcmp(argv[3], "event-object-355ca-native"))
        return scene_native_differential_scan(argv[1], "0c0355cc", 0x0c0355cau);
    if (!strcmp(argv[3], "event-object-357bc-native"))
        return scene_native_differential_scan(argv[1], "0c0357be", 0x0c0357bcu);
    if (!strcmp(argv[3], "event-object-431da-native"))
        return scene_native_differential_scan(argv[1], "0c0431dc", 0x0c0431dau);
    if (!strcmp(argv[3], "event-cache-050e8a-native"))
        return scene_native_differential_scan(argv[1], "0c050e8c", 0x0c050e8au);
    if (!strcmp(argv[3], "event-cache-0510b0-native"))
        return scene_native_differential_scan(argv[1], "0c0510b2", 0x0c0510b0u);
    if (!strcmp(argv[3], "event-cache-050ee6-native"))
        return scene_native_differential_scan(argv[1], "0c050ee8", 0x0c050ee6u);
    if (!strcmp(argv[3], "event-cache-050c60-native"))
        return scene_native_differential_scan(argv[1], "0c050c62", 0x0c050c60u);
    if (!strcmp(argv[3], "event-object-vector-native"))
        return scene_native_differential_scan(argv[1], "0c04308e", 0x0c04308cu);
    if (!strcmp(argv[3], "event-string-hash-native"))
        return scene_native_differential_scan(argv[1], "0c04360c", 0x0c04360au);
    if (!strcmp(argv[3], "event-target-native") ||
        !strcmp(argv[3], "event-target-generated-native")) {
        uint32_t input_regs[37], expected_regs[37], ignored_regs[37];
        uint8_t *ram = NULL, *reference = NULL, *reference_entry = NULL;
        if (!vf3_native_load_snapshot(argv[2], 0, expected_regs, &reference) ||
            !vf3_native_load_snapshot(argv[1], 0, ignored_regs, &reference_entry) ||
            !vf3_native_load_snapshot(argv[1], 0, input_regs, &ram)) {
            fprintf(stderr, "cannot load callback entry/return checkpoints\n");
            free(ram); free(reference); free(reference_entry);
            return 2;
        }
        vf3_gdi gd_disc;
        vf3_gdrom gd_drive;
        const int attach_gd = getenv("VF3_INTRO_GD_DISC") != NULL;
        if (attach_gd) {
            const char *disc_path = getenv("VF3_INTRO_GD_DISC");
            if (vf3_gdi_open(&gd_disc, disc_path) != 0) {
                fprintf(stderr, "cannot open intro GD disc: %s\n", disc_path);
                free(ram); free(reference); free(reference_entry);
                return 2;
            }
            vf3_gd_init(&gd_drive, &gd_disc, NULL, NULL);
            vf3_native_attach_gdrom(&gd_drive);
        }
        vf3_native_set_stop(0x0c0c6206u);
        const int generated_root = !strcmp(argv[3], "event-target-generated-native");
        if (generated_root) vf3_native_set_generated_root(0x0c0a7f5au);
        vf3_native_tick_result result;
        const int tick_ok = vf3_native_tick_run(ram, input_regs, 0x0c0a7f5au,
                                                0x0c16b880u, &result);
        if (generated_root) vf3_native_set_generated_root(0);
        vf3_native_set_stop(0);
        if (attach_gd) vf3_native_attach_gdrom(NULL);
        int failed = !tick_ok || !result.ok || result.pc != 0x0c0c6206u ||
                     result.oob != 0;
        for (unsigned i = 0; i < 37; ++i) {
            if (result.regs[i] != expected_regs[i]) {
                fprintf(stderr, "register %u: %08x expected %08x\n",
                        i, result.regs[i], expected_regs[i]);
                failed = 1;
            }
        }
        if (attach_gd) {
            /* This request is visible in the captured callback: FAD 0x84f62,
             * 496 sectors to 0x0caae800. Other RAM changes span the whole
             * frame and include concurrently scheduled game tasks. */
            failed |= compare_ram_range(ram, reference, 0x0caae800u,
                                        496u * VF3_GD_SECTOR);
        } else {
            failed |= compare_ram_delta(reference_entry, reference,
                                        reference_entry, ram);
        }
        fprintf(stderr, "native callback%s: %u GD calls, %u device reads, %u readable calls, %u oob\n",
                attach_gd ? " (GD attached)" : "", result.bios_calls,
                result.device_reads, result.readable_calls, result.oob);
        free(ram); free(reference); free(reference_entry);
        printf("intro event-target native/device replay%s: %s\n",
               attach_gd ? " (registers and GD payload)" : "",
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
    if (!strcmp(argv[3], "event-method52-dispatch") ||
        !strcmp(argv[3], "event-method24-dispatch")) {
        const uint32_t method_offset = !strcmp(argv[3], "event-method52-dispatch") ? 52u : 24u;
        const uint32_t entry_pc = method_offset == 52u ? 0x0c035bf2u : 0x0c035b32u;
        vf3_matrix_state generated = state;
        uint8_t *generated_ram = malloc(VF3_NATIVE_RAM_LEN);
        if (!generated_ram) return 2;
        memcpy(generated_ram, ram, VF3_NATIVE_RAM_LEN);
        vf3_ram_win generated_window = {.data = generated_ram,
                                        .base = VF3_NATIVE_RAM_BASE,
                                        .len = VF3_NATIVE_RAM_LEN};
        vf3_ram_map generated_map = {.wins = &generated_window, .n = 1};
        const int generated_ok = vf3_next_adapter(entry_pc, &generated,
                                                   &generated_map);
        const int readable_ok = vf3_scene_object_method_dispatch_c(
            &state, &map, method_offset);
        int failed = !generated_ok || !readable_ok || map.oob != generated_map.oob ||
                     state.pc != generated.pc || state.failed_pc != generated.failed_pc ||
                     state.lost_pc != generated.lost_pc;
        for (unsigned i = 0; i < 37; ++i) {
            if (state.v[i] != generated.v[i]) {
                fprintf(stderr, "register %u: readable %08x generated %08x\n",
                        i, state.v[i], generated.v[i]);
                failed = 1;
            }
        }
        if (memcmp(ram, generated_ram, VF3_NATIVE_RAM_LEN)) {
            (void)compare_ram_range(ram, generated_ram, VF3_NATIVE_RAM_BASE,
                                    VF3_NATIVE_RAM_LEN);
            failed = 1;
        }
        fprintf(stderr, "object=%08x slot=%u method=%08x result=%08x pc=%08x\n",
                vf3_matrix_read(&map, vf3_matrix_read(&map, 0x0c035d60u, 4), 4),
                method_offset,
                vf3_matrix_read(&map,
                    vf3_matrix_read(&map, vf3_matrix_read(&map, 0x0c035d60u, 4), 4) + method_offset, 4),
                state.v[0], state.pc);
        free(generated_ram);
        free(ram);
        free(reference);
        printf("intro scene-object slot-%u C/generated replay: %s\n",
               method_offset,
               failed ? "FAIL" : "PASS");
        return failed;
    }
    if (!strcmp(argv[3], "event-method-init")) {
        vf3_matrix_state generated = state;
        uint8_t *generated_ram = malloc(VF3_NATIVE_RAM_LEN);
        if (!generated_ram) return 2;
        memcpy(generated_ram, ram, VF3_NATIVE_RAM_LEN);
        vf3_ram_win generated_window = {.data = generated_ram,
                                        .base = VF3_NATIVE_RAM_BASE,
                                        .len = VF3_NATIVE_RAM_LEN};
        vf3_ram_map generated_map = {.wins = &generated_window, .n = 1};
        const int generated_ok = vf3_next_adapter(0x0c0350deu, &generated,
                                                   &generated_map);
        const int readable_ok = vf3_scene_object_initialize_c(&state, &map);
        int failed = !generated_ok || !readable_ok || map.oob != generated_map.oob ||
                     state.pc != generated.pc || state.failed_pc != generated.failed_pc ||
                     state.lost_pc != generated.lost_pc;
        for (unsigned i = 0; i < 37; ++i) {
            if (state.v[i] != generated.v[i]) {
                fprintf(stderr, "register %u: readable %08x generated %08x\n",
                        i, state.v[i], generated.v[i]);
                failed = 1;
            }
        }
        if (memcmp(ram, generated_ram, VF3_NATIVE_RAM_LEN)) {
            (void)compare_ram_range(ram, generated_ram, VF3_NATIVE_RAM_BASE,
                                    VF3_NATIVE_RAM_LEN);
            failed = 1;
        }
        fprintf(stderr, "object=%08x active=%04x result=%08x pc=%08x\n",
                input[4], (unsigned)vf3_matrix_read(&map, input[4] + 72u, 2),
                state.v[0], state.pc);
        free(generated_ram);
        free(ram);
        free(reference);
        printf("intro scene-object initializer C/generated replay: %s\n",
               failed ? "FAIL" : "PASS");
        return failed;
    }
    if (!strcmp(argv[3], "event-parser-child")) {
        vf3_matrix_state generated = state;
        uint8_t *generated_ram = malloc(VF3_NATIVE_RAM_LEN);
        if (!generated_ram) return 2;
        memcpy(generated_ram, ram, VF3_NATIVE_RAM_LEN);
        vf3_ram_win generated_window = {.data = generated_ram,
                                        .base = VF3_NATIVE_RAM_BASE,
                                        .len = VF3_NATIVE_RAM_LEN};
        vf3_ram_map generated_map = {0};
        generated_map.wins = &generated_window;
        generated_map.n = 1;
        const int generated_ok = vf3_next_adapter(0x0c043592u, &generated,
                                                   &generated_map);
        const int readable_ok = vf3_scene_object_string_match_c(
            &state, &map, 0x0c043592u);
        int failed = !generated_ok || !readable_ok || map.oob ||
                     map.oob != generated_map.oob || state.pc != generated.pc ||
                     state.pc != 0x0c0437eeu || state.failed_pc != generated.failed_pc;
        for (unsigned i = 0; i < 37; ++i) {
            if (state.v[i] != expected[i] || state.v[i] != generated.v[i]) {
                fprintf(stderr, "register %u: readable %08x generated %08x oracle %08x\n",
                        i, state.v[i], generated.v[i], expected[i]);
                failed = 1;
            }
        }
        if (memcmp(ram, reference, VF3_NATIVE_RAM_LEN) ||
            memcmp(ram, generated_ram, VF3_NATIVE_RAM_LEN)) {
            (void)compare_ram_range(ram, reference, VF3_NATIVE_RAM_BASE,
                                    VF3_NATIVE_RAM_LEN);
            failed = 1;
        }
        free(generated_ram);
        printf("intro string parser C/generated/oracle replay: %s\n",
               failed ? "FAIL" : "PASS");
        free(ram);
        free(reference);
        return failed;
    }
    if (!strcmp(argv[3], "event-object-enumerate")) {
        vf3_matrix_state generated = state;
        uint8_t *generated_ram = malloc(VF3_NATIVE_RAM_LEN);
        if (!generated_ram) return 2;
        memcpy(generated_ram, ram, VF3_NATIVE_RAM_LEN);
        vf3_ram_win generated_window = {.data = generated_ram,
                                        .base = VF3_NATIVE_RAM_BASE,
                                        .len = VF3_NATIVE_RAM_LEN};
        vf3_ram_map generated_map = {0};
        generated_map.wins = &generated_window;
        generated_map.n = 1;
        const int generated_ok = vf3_next_adapter(0x0c04379cu, &generated,
                                                   &generated_map);
        call_trace_count = 0;
        vf3_family_enter = trace_family_call;
        const int readable_ok = vf3_scene_object_enumerate_c(&state, &map);
        vf3_family_enter = NULL;
        int failed = generated_ok != readable_ok || map.oob != generated_map.oob ||
                     state.pc != generated.pc || state.failed_pc != generated.failed_pc ||
                     state.lost_pc != generated.lost_pc;
        for (unsigned i = 0; i < 37; ++i) {
            if (state.v[i] != generated.v[i]) {
                fprintf(stderr, "register %u: readable %08x generated %08x\n",
                        i, state.v[i], generated.v[i]);
                failed = 1;
            }
        }
        if (memcmp(ram, generated_ram, VF3_NATIVE_RAM_LEN)) {
            (void)compare_ram_range(ram, generated_ram, VF3_NATIVE_RAM_BASE,
                                    VF3_NATIVE_RAM_LEN);
            failed = 1;
        }
        fprintf(stderr, "enumerator r4=%08x r5=%08x return=%08x pc=%08x oob=%u/%u\n",
                input[4], input[5], state.v[0], state.pc, map.oob,
                generated_map.oob);
        free(generated_ram);
        free(ram);
        free(reference);
        printf("intro scene-object enumerator C/generated replay: %s\n",
               failed ? "FAIL" : "PASS");
        return failed;
    }
    if (!strcmp(argv[3], "event-virtual-dispatch")) {
        vf3_matrix_state generated = state;
        uint8_t *generated_ram = malloc(VF3_NATIVE_RAM_LEN);
        if (!generated_ram) return 2;
        memcpy(generated_ram, ram, VF3_NATIVE_RAM_LEN);
        vf3_ram_win generated_window = {.data = generated_ram,
                                        .base = VF3_NATIVE_RAM_BASE,
                                        .len = VF3_NATIVE_RAM_LEN};
        vf3_ram_map generated_map = {0};
        generated_map.wins = &generated_window;
        generated_map.n = 1;
        const uint32_t object = vf3_matrix_read(&map,
                                                vf3_matrix_read(&map, 0x0c035d60u, 4), 4);
        const uint32_t method = object ?
            vf3_matrix_read(&map, object + 56u, 4) & 0x1fffffffu : 0;
        /* The vtable points to 0x0c03513a in this capture; that fragment's
         * first shared service boundary is 0x0c04379c. Compare both paths
         * at that live boundary after the dynamic method has been entered. */
        watched_target = 0x0c04379cu;
        stop_after_capture = 0;
        vf3_family_tail_retry = 1;
        vf3_family_override = capture_target;
        reached = 0;
        const int generated_ok = vf3_next_adapter(0x0c035c60u, &generated,
                                                  &generated_map);
        const int generated_reached = reached;
        const vf3_matrix_state generated_method = observed;
        const uint32_t generated_pc = generated.pc;
        vf3_family_override = capture_target;
        reached = 0;
        const int readable_ok = vf3_scene_object_dispatch_c(&state, &map);
        const int readable_reached = reached;
        const vf3_matrix_state readable_method = observed;
        vf3_family_override = NULL;
        int failed = generated_ok != readable_ok ||
                     generated_reached != readable_reached ||
                     map.oob != generated_map.oob ||
                     generated.pc != state.pc || generated_pc != state.pc;
        for (unsigned i = 0; i < 37; ++i) {
            if (state.v[i] != generated.v[i] ||
                readable_method.v[i] != generated_method.v[i]) {
                fprintf(stderr, "register %u: readable %08x generated %08x; "
                                "method %08x/%08x\n", i, state.v[i],
                        generated.v[i], readable_method.v[i],
                        generated_method.v[i]);
                failed = 1;
            }
        }
        if (memcmp(ram, generated_ram, VF3_NATIVE_RAM_LEN)) {
            (void)compare_ram_range(ram, generated_ram, VF3_NATIVE_RAM_BASE,
                                    VF3_NATIVE_RAM_LEN);
            failed = 1;
        }
        if (method && !generated_reached) {
            fprintf(stderr, "expected shared method boundary was not dispatched "
                            "(vtable=%08x)\n", method);
            failed = 1;
        }
        fprintf(stderr, "object=%08x method=%08x r4=%08x r5=%08x\n",
                object, method, input[4], input[5]);
        free(generated_ram);
        free(ram);
        free(reference);
        printf("intro virtual-method C/generated boundary: %s\n",
               failed ? "FAIL" : "PASS");
        return failed;
    }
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
