/* Bridge the fight dispatcher state to the native display walker. */
#include "display_bridge.h"
#include "display_list.h"
#include "display_node_m2.h"
#include "display_node_m3.h"
#include "poly_clip_walk.h"
#include "triangle_clip_walk.h"
#include "aim_math.h"
#include "fight/family_hooks.h"
#include "fight/readable.h"
#include "fight/readable_fp.h"
#include <string.h>

typedef struct { vf3_matrix_state *s; const vf3_ram_map *ram; } bridge;

static void to_guest(vf3_native_aim *a, vf3_matrix_state *s)
{
    for (int i = 0; i < 16; ++i) {
        s->v[i] = a->r[i]; s->v[VF3_REG_FR0 + i] = vf3_aim_ubits(a->fr[i]);
        s->v[VF3_REG_XF0 + i] = vf3_aim_ubits(a->xf[i]);
    }
    s->v[VF3_REG_PR] = a->pr; s->v[VF3_REG_SR] = a->sr;
    s->v[VF3_REG_FPSCR] = a->fpscr; s->v[VF3_REG_FPUL] = a->fpul;
    s->v[VF3_REG_MACL] = a->macl; s->gbr = a->gbr;
    memcpy(s->bank, a->bank, sizeof a->bank);
}
static void from_guest(vf3_native_aim *a, const vf3_matrix_state *s)
{
    for (int i = 0; i < 16; ++i) {
        a->r[i] = s->v[i]; a->fr[i] = vf3_aim_fbits(s->v[VF3_REG_FR0 + i]);
        a->xf[i] = vf3_aim_fbits(s->v[VF3_REG_XF0 + i]);
        a->xm[i] = a->xf[i];
    }
    a->pr = s->v[VF3_REG_PR]; a->sr = s->v[VF3_REG_SR];
    a->fpscr = s->v[VF3_REG_FPSCR]; a->fpul = s->v[VF3_REG_FPUL];
    a->macl = s->v[VF3_REG_MACL]; a->gbr = s->gbr;
    memcpy(a->bank, s->bank, sizeof a->bank);
}
static uint32_t bus_read(void *ctx, uint32_t addr, unsigned size)
{
    bridge *b = ctx; return vf3_matrix_read(b->ram, addr, size);
}
static void bus_write(void *ctx, uint32_t addr, unsigned size, uint32_t value)
{
    bridge *b = ctx; vf3_matrix_write(b->ram, addr, value, size);
}
static void bus_pref(void *ctx, uint32_t addr)
{
    bridge *b = ctx; vf3_matrix_pref(b->ram, addr);
}
static int guest_call(vf3_native_aim *a, uint32_t target, uint32_t ret)
{
    bridge *b = a->device_ctx;
    switch (target & 0x1fffffffu) {
    case 0x0c0488e0u: return vf3_native_poly_clip_walk(a);
    case 0x0c048d60u: return vf3_native_triangle_clip_walk(a);
    case 0x0c049080u:
        if (!(a->fpscr & 0x00100000u)) return vf3_native_display_node_m2(a);
        break;
    case 0x0c0499e0u:
        if (!(a->fpscr & 0x00100000u)) return vf3_native_display_node_m3(a);
        break;
    default: break;
    }
    to_guest(a, b->s);
    int ok = vf3_guest_call(b->s, b->ram, target, ret);
    from_guest(a, b->s);
    return ok;
}

int vf3_native_display_entry(uint32_t entry, vf3_matrix_state *s, const vf3_ram_map *ram)
{
    if (!s || !ram || ram->n != 1 || ram->wins[0].base != 0x0c000000u ||
        ram->wins[0].len < 0x01000000u) return -1;
    /* The native ports use single-word FMOV stack operations.  With SZ set,
     * let the existing generated implementation handle the entry before any
     * registers or RAM have been changed. */
    if (s->v[VF3_REG_FPSCR] & 0x00100000u) {
        if ((entry & 0x1fffffffu) == 0x0c048260u) return -1;
        return vf3_guest_call(s, ram, entry, s->v[VF3_REG_PR]);
    }
    vf3_native_aim a;
    memset(&a, 0, sizeof a);
    bridge b = { s, ram };
    uint32_t saved_mach = s->v[VF3_REG_MACH];
    a.ram = (float *)ram->wins[0].data; a.ram_base = ram->wins[0].base;
    a.ram_bytes = ram->wins[0].len; a.device_ctx = &b;
    a.device_read = bus_read; a.device_write = bus_write; a.pref = bus_pref;
    a.call = guest_call;
    from_guest(&a, s);
    int ok;
    switch (entry & 0x1fffffffu) {
    case 0x0c048260u: ok = vf3_native_display_list(&a); break;
    case 0x0c0488e0u: ok = vf3_native_poly_clip_walk(&a); break;
    case 0x0c049080u: ok = vf3_native_display_node_m2(&a); break;
    case 0x0c0499e0u: ok = vf3_native_display_node_m3(&a); break;
    default: return -1;
    }
    to_guest(&a, s);
    if (ok) s->v[VF3_REG_MACH] = saved_mach;
    if (ok) s->pc = s->v[VF3_REG_PR];
    return ok;
}

int vf3_native_display_bridge(vf3_matrix_state *s, const vf3_ram_map *ram)
{
    return vf3_native_display_entry(0x0c048260u, s, ram);
}
