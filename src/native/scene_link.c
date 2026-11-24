/* scene_link.c - SH-4 0x8C0B1A46, the scene link pass, natively.
 *
 * r4 = object, r5 = node, r6 = cursor pointer, r7 = pass argument and the
 * caller's stack word holds the mode.  The pass setup, the shared pass, an
 * optional field hook, an optional node pass and the closing pass are all
 * explicit callbacks.  The mode then decides how the cursor advances: mode 1
 * stores node+48, 5/9 reload the cursor and store its +48, 11 steps the node
 * first, 13 reloads only, 14/16/17 leave it and the others step the node.
 *
 * See docs/re/native_scene_link.md. */
#include "scene_link.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define WR(addr, val) vf3_aim_set_u32(a, (addr), (val))

#define G_SETUP 0x0c0b1abcu
#define G_PASS 0x0c0b1ab0u
#define G_HOOK 0x0c0b1ac0u
#define G_NODE_PASS 0x0c0b1b70u
#define G_CLOSE 0x0c0b1b74u
#define OFF5 0x0c0b1aa2u
#define OFF9 0x0c0b1aa4u
#define OFF14 0x0c0b1aa6u
#define OFF17 0x0c0b1aa8u
#define CONT_SETUP 0x0c0b1a60u
#define CONT_PASS 0x0c0b1a66u
#define CONT_FIELD 0x0c0b1a9eu
#define CONT_NODE_PASS 0x0c0b1ad2u
#define CONT_CLOSE 0x0c0b1b1eu
#define ONE 0x3f800000u

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

static int field_offset(vf3_native_aim *a, uint32_t mode)
{
    switch (mode) {
    case 1:  return 0x70;
    case 5:  return (int16_t)vf3_aim_h16(a, OFF5);
    case 9:  return (int16_t)vf3_aim_h16(a, OFF9);
    case 14: return (int16_t)vf3_aim_h16(a, OFF14);
    case 17: return (int16_t)vf3_aim_h16(a, OFF17);
    default: return -1;
    }
}

int vf3_native_scene_link(vf3_native_aim *a,
                          vf3_native_scene_link_cb setup,
                          vf3_native_scene_link_cb pass,
                          vf3_native_scene_link_cb field,
                          vf3_native_scene_link_cb node_pass,
                          vf3_native_scene_link_cb close)
{
    const uint32_t sp = R(15), f = sp - 24u;
    uint32_t mode;
    int off;

    WR(sp - 4u, R(14)); WR(sp - 8u, R(13));
    WR(sp - 12u, R(12)); WR(sp - 16u, R(11));
    WR(sp - 20u, a->pr);
    R(14) = R(5); R(13) = R(4); R(11) = R(6);
    R(15) = f;
    WR(f, R(7));

    R(3) = RD(G_SETUP);
    a->pr = CONT_SETUP;
    R(4) = 0u;
    if (!setup || !setup(a)) return 0;
    R(3) = RD(G_PASS);
    R(4) = RD(f);
    a->pr = CONT_PASS;
    if (!pass || !pass(a)) return 0;

    R(12) = RD(G_HOOK);
    mode = RD(f + 24u);
    off = field_offset(a, mode);
    if (off >= 0) {
        R(0) = (uint32_t)off;
        R(4) = RD(R(13) + R(0));
        a->pr = CONT_FIELD;
        if (!field || !field(a)) return 0;
    } else {
        uint32_t rec = RD(R(14) + 4u);
        set_t(a, rec == 0u);
        if (rec != 0u) {
            R(3) = RD(G_NODE_PASS);
            a->fr[4] = vf3_aim_fbits(ONE);
            a->pr = CONT_NODE_PASS;
            R(4) = R(14);
            if (!node_pass || !node_pass(a)) return 0;
        }
    }

    set_t(a, mode == 1u);
    if (mode == 1u) {
        R(3) = RD(R(14) + 48u);
        WR(R(11), R(3));
    } else if (mode == 5u || mode == 9u) {
        set_t(a, 1);                       /* the matching mode compare */
        R(14) = RD(R(11));
        R(2) = RD(R(14) + 48u);
        WR(R(11), R(2));
    } else if (mode == 11u) {
        set_t(a, R(14) == 0u);
        if (R(14) != 0u) {
            R(14) = RD(R(14) + 44u);
            R(2) = RD(R(14) + 48u);
            WR(R(11), R(2));
        }
    } else if (mode == 13u) {
        set_t(a, 1);
        R(14) = RD(R(11));
    } else if (mode == 14u || mode == 16u || mode == 17u) {
        set_t(a, 1);                       /* the matching mode compare */
        /* leave the node alone */
    } else {
        set_t(a, R(14) == 0u);
        if (R(14) != 0u) R(14) = RD(R(14) + 44u);
    }

    R(2) = RD(G_CLOSE);
    a->pr = CONT_CLOSE;
    R(4) = 1u;
    if (!close || !close(a)) return 0;

    R(15) += 4u;
    R(0) = R(14);
    a->pr = RD(R(15)); R(15) += 4u;
    R(11) = RD(R(15)); R(15) += 4u;
    R(12) = RD(R(15)); R(15) += 4u;
    R(13) = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
