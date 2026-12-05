/* Compare the polygon walk on full-RAM captures from a running game. */
#include "fight/native_tick.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"
#include "fight/readable_fp.h"
#include "poly_clip_walk.h"
#include "triangle_clip_walk.h"
#include "display_node_m2.h"
#include "display_node_m3.h"
#include "aim_math.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

void vf3_sq_reset(void);
static void write_device(void *c, uint32_t a, unsigned n, uint32_t v) { (void)c; (void)a; (void)n; (void)v; }
static uint32_t read_device(void *c, uint32_t a, unsigned n) { (void)c; (void)a; (void)n; return 0; }
static void native_bus_write(void *c, uint32_t a, unsigned n, uint32_t v)
{ vf3_matrix_write((vf3_ram_map *)c, a, v, n); }
static uint32_t native_bus_read(void *c, uint32_t a, unsigned n)
{ return vf3_matrix_read((vf3_ram_map *)c, a, n); }
static void native_bus_pref(void *c, uint32_t a) { vf3_matrix_pref((vf3_ram_map *)c, a); }

static int call_helper(vf3_native_aim *a, uint32_t target, uint32_t ret)
{
    vf3_matrix_state s; memset(&s, 0, sizeof s);
    for (int i = 0; i < 16; ++i) {
        s.v[i] = a->r[i]; s.v[VF3_REG_FR0 + i] = vf3_aim_ubits(a->fr[i]);
        s.v[VF3_REG_XF0 + i] = vf3_aim_ubits(a->xf[i]);
    }
    s.v[VF3_REG_SR] = a->sr; s.v[VF3_REG_FPSCR] = a->fpscr;
    s.v[VF3_REG_FPUL] = a->fpul; s.v[VF3_REG_MACL] = a->macl;
    s.gbr = a->gbr; s.budget = 4000000u;
    vf3_ram_win w = { (unsigned char *)a->ram, a->ram_base, a->ram_bytes };
    vf3_ram_map m = { 0 }; m.wins = &w; m.n = 1; m.device_read = read_device; m.device_write = write_device;
    if (!vf3_guest_call(&s, &m, target, ret) || m.oob) return 0;
    for (int i = 0; i < 16; ++i) {
        a->r[i] = s.v[i]; a->fr[i] = vf3_aim_fbits(s.v[VF3_REG_FR0 + i]);
        a->xf[i] = vf3_aim_fbits(s.v[VF3_REG_XF0 + i]);
    }
    a->sr = s.v[VF3_REG_SR]; a->fpscr = s.v[VF3_REG_FPSCR];
    a->fpul = s.v[VF3_REG_FPUL]; a->macl = s.v[VF3_REG_MACL]; a->pr = s.v[VF3_REG_PR];
    return 1;
}

int main(int argc, char **argv)
{
    if (argc < 2 || argc > 3 || (argc == 3 && strcmp(argv[2], "--triangle") && strcmp(argv[2], "--m2") && strcmp(argv[2], "--m3"))) {
        fprintf(stderr, "usage: %s <full-ram-capture> [--triangle|--m2|--m3]\n", argv[0]); return 2;
    }
    const int triangle = argc == 3 && !strcmp(argv[2], "--triangle");
    const int m2 = argc == 3 && !strcmp(argv[2], "--m2");
    const int m3 = argc == 3 && !strcmp(argv[2], "--m3");
    const uint32_t entry = triangle ? 0x0c048d60u : m2 ? 0x0c049080u : m3 ? 0x0c0499e0u : 0x0c0488e0u;
    unsigned cases = 0, incomplete = 0;
    for (unsigned pair = 0; pair < 16; ++pair) {
        uint32_t regs[37], xf[16], exit_regs[37];
        uint8_t *initial, *captured_exit;
        if (!vf3_native_load_snapshot(argv[1], pair, regs, &initial)) break;
        vf3_native_get_xf(xf);
        if (!vf3_native_load_exit(argv[1], pair, exit_regs, &captured_exit)) {
            free(initial); ++incomplete; break;
        }
        uint8_t *ref = malloc(VF3_NATIVE_RAM_LEN), *native = malloc(VF3_NATIVE_RAM_LEN);
        if (!ref || !native) return 2;
        memcpy(ref, initial, VF3_NATIVE_RAM_LEN); memcpy(native, initial, VF3_NATIVE_RAM_LEN); free(initial);
        vf3_ram_win w = { ref, VF3_NATIVE_RAM_BASE, VF3_NATIVE_RAM_LEN };
        vf3_ram_map m = { 0 }; m.wins = &w; m.n = 1; m.device_read = read_device; m.device_write = write_device;
        vf3_matrix_state s; memset(&s, 0, sizeof s);
        memcpy(s.v, regs, sizeof regs); memcpy(&s.v[VF3_REG_XF0], xf, sizeof xf);
        s.budget = 4000000u; vf3_family_override = NULL; vf3_sq_model = 1; vf3_sq_reset();
        int ref_ok = vf3_matrix_family(entry, &s, &m);
        if (!ref_ok || m.oob) { fprintf(stderr, "pair %u reference failed pc %08x, oob %u\n", pair, s.failed_pc, m.oob); return 1; }
        for (int i = 0; i < 16; ++i) if (s.v[i] != exit_regs[i]) {
            fprintf(stderr, "pair %u generated/recorded r%d %08x != %08x\n", pair, i, s.v[i], exit_regs[i]); return 1;
        }
        if (s.pc != exit_regs[VF3_REG_PR] || ((s.v[VF3_REG_SR] ^ exit_regs[VF3_REG_SR]) & 1u)) {
            fprintf(stderr, "pair %u generated/recorded return or T mismatch\n", pair); return 1;
        }
        if (memcmp(ref, captured_exit, VF3_NATIVE_RAM_LEN)) {
            for (uint32_t i = 0; i < VF3_NATIVE_RAM_LEN; ++i) if (ref[i] != captured_exit[i]) {
                fprintf(stderr, "pair %u generated/recorded RAM %08x %02x != %02x\n", pair, VF3_NATIVE_RAM_BASE + i, ref[i], captured_exit[i]); break;
            }
            return 1;
        }
        free(captured_exit);
        static vf3_native_aim a; memset(&a, 0, sizeof a);
        vf3_ram_win native_win = { native, VF3_NATIVE_RAM_BASE, VF3_NATIVE_RAM_LEN };
        vf3_ram_map native_map = { 0 }; native_map.wins = &native_win; native_map.n = 1;
        native_map.device_read = read_device; native_map.device_write = write_device;
        a.ram = (float *)native; a.ram_base = VF3_NATIVE_RAM_BASE; a.ram_bytes = VF3_NATIVE_RAM_LEN;
        for (int i = 0; i < 16; ++i) {
            a.r[i] = regs[i]; a.fr[i] = vf3_aim_fbits(regs[VF3_REG_FR0 + i]); a.xf[i] = vf3_aim_fbits(xf[i]);
        }
        a.pr = regs[VF3_REG_PR]; a.sr = regs[VF3_REG_SR]; a.fpscr = regs[VF3_REG_FPSCR];
        a.macl = regs[VF3_REG_MACL]; a.call = call_helper;
        a.device_read = native_bus_read; a.device_write = native_bus_write;
        a.device_ctx = &native_map; a.pref = native_bus_pref;
        vf3_sq_reset();
        int native_ok = triangle ? vf3_native_triangle_clip_walk(&a) :
                        m2 ? vf3_native_display_node_m2(&a) :
                        m3 ? vf3_native_display_node_m3(&a) : vf3_native_poly_clip_walk(&a);
        if (!native_ok) { fprintf(stderr, "pair %u native failed\n", pair); return 1; }
        for (int i = 0; i < 16; ++i) if (a.r[i] != s.v[i]) {
            fprintf(stderr, "pair %u r%d %08x != %08x\n", pair, i, a.r[i], s.v[i]); return 1;
        }
        if (m2 || m3) for (int i = 0; i < 16; ++i) if (vf3_aim_ubits(a.fr[i]) != s.v[VF3_REG_FR0 + i]) {
            fprintf(stderr, "pair %u fr%d %08x != %08x\n", pair, i, vf3_aim_ubits(a.fr[i]), s.v[VF3_REG_FR0 + i]); return 1;
        }
        if (a.pr != s.pc || (a.sr & 1u) != (s.v[VF3_REG_SR] & 1u)) { fprintf(stderr, "pair %u PR/T mismatch\n", pair); return 1; }
        if (memcmp(native, ref, VF3_NATIVE_RAM_LEN)) {
            for (uint32_t i = 0; i < VF3_NATIVE_RAM_LEN; ++i) if (native[i] != ref[i]) {
                fprintf(stderr, "pair %u RAM %08x %02x != %02x\n", pair, VF3_NATIVE_RAM_BASE + i, native[i], ref[i]); break;
            }
            return 1;
        }
        free(ref); free(native); ++cases;
    }
    if (!cases) { fprintf(stderr, "no complete capture pairs\n"); return 1; }
    printf("%s real data: %u complete pairs match; %u trailing entries lack an exit\n",
           triangle ? "triangle clip" : m2 ? "node -2" : m3 ? "node -3" : "polygon clip", cases, incomplete);
    return 0;
}
