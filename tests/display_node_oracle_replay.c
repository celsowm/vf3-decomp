/* Compare the native node entry with synthetic calls recorded by Flycast. */
#include "port_harness.h"
#include "oracle_sidecars.h"
#include "native/display_bridge.h"
#include "fight/family_hooks.h"

static vf3h_sidecars sc;
static uint32_t entry;

static int run_case(const vf3_case *c, vf3_harness_mem *m, char *err, size_t len)
{
    uint8_t *image = calloc(1, 0x1000000u);
    if (!image) { snprintf(err, len, "allocation failed"); return 0; }
    for (int i = 0; i < m->nwin; ++i) {
        uint32_t off = (m->wins[i].base & 0x1fffffffu) - 0x0c000000u;
        if (off >= 0x1000000u || m->wins[i].len > 0x1000000u - off) {
            free(image); snprintf(err, len, "window outside RAM"); return 0;
        }
        memcpy(image + off, m->wins[i].data, m->wins[i].len);
    }
    vf3_ram_win win = {0};
    win.base = 0x0c000000u; win.len = 0x1000000u; win.data = image;
    vf3_ram_map map = {0}; map.wins = &win; map.n = 1;
    vf3_matrix_state state = {0};
    state.budget = 4000000u;
    memcpy(state.v, c->in, sizeof c->in);
    vf3_matrix_call_alias = 0; vf3_matrix_call_alias_pc = 0xffffffffu;
    int ok = vf3h_sidecars_load(&sc, c, &state, &map, err, len);
    if (ok && vf3_native_display_entry(entry, &state, &map) != 1) {
        snprintf(err, len, "native entry failed at %08x", state.failed_pc); ok = 0;
    }
    if (ok) ok = vf3h_sidecars_devices_ok(&sc, err, len);
    if (ok) ok = vf3h_regs_ok(c, state.v, err, len);
    if (ok && memcmp(state.v + 37, sc.wantxf, sizeof sc.wantxf)) {
        snprintf(err, len, "XF differs"); ok = 0;
    }
    if (ok && state.v[53] != sc.aux[1]) { snprintf(err, len, "FPUL differs"); ok = 0; }
    if (ok && state.pc != sc.aux[3]) { snprintf(err, len, "exit PC %08x != %08x", state.pc, sc.aux[3]); ok = 0; }
    if (ok && state.gbr_known && state.gbr != sc.global[1]) { snprintf(err, len, "GBR differs"); ok = 0; }
    if (ok && sc.bank_valid && memcmp(state.bank, sc.bank_state + 9, sizeof state.bank)) {
        snprintf(err, len, "banked registers differ"); ok = 0;
    }
    for (int i = 0; i < m->nwin; ++i) {
        uint32_t off = (m->wins[i].base & 0x1fffffffu) - 0x0c000000u;
        memcpy(m->wins[i].data, image + off, m->wins[i].len);
    }
    if (ok) ok = vf3h_mem_ok(m, err, len);
    free(image);
    return ok;
}

int main(int argc, char **argv)
{
    if (argc != 3) { fprintf(stderr, "usage: display_node_oracle entry cases\n"); return 2; }
    entry = (uint32_t)strtoul(argv[1], NULL, 0);
    char stem[1200]; snprintf(stem, sizeof stem, "%s", argv[2]);
    char *ext = strrchr(stem, '.'); if (!ext) return 2; *ext = 0;
    if (!vf3h_sidecars_open(&sc, stem)) return 2;
    vf3_family_tail_retry = 1;
    char *args[] = {argv[0], argv[2]};
    int result = vf3h_harness_main(2, args, "display_node_oracle", argv[2], run_case);
    vf3h_sidecars_close(&sc);
    return result;
}
