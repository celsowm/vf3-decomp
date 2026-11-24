/* node_pass.c - SH-4 0x8C0A76EC, the scene pass for one list node, natively.
 *
 * r4 = node, FR4 = scale.  The node's word at +4 is the record: bit 1 closes
 * the pass at once, a zero record skips the record handling, a scale under
 * one sends the record to 0x8C055BA0 and otherwise bits 24..27 send it to
 * 0x8C055BE0.  The pass ends with a tail transfer to 0x8C03C4A0 with r4 = 1.
 * All six calls are explicit callbacks; the scale travels through the frame
 * and the FR bank as the guest leaves it.
 *
 * See docs/re/native_node_pass.md. */
#include "node_pass.h"

#include <stdint.h>

#define R(n) (a->r[(n)])
#define RD(addr) vf3_aim_u32(a, (addr))
#define FBITS(u) vf3_aim_fbits(u)
#define UBITS(f) vf3_aim_ubits(f)

#define G_SETUP 0x0c0a7824u
#define G_SCENE_ARG 0x0c0a7828u
#define G_SCENE 0x0c0a782cu
#define G_PASS 0x0c0a7830u
#define G_KIND_MASK 0x0c0a7834u
#define G_KIND_FN 0x0c0a7838u
#define G_SCALED 0x0c0a783cu
#define G_TAIL 0x0c0a7840u
#define CONT_SETUP 0x0c0a76fcu
#define CONT_SCENE 0x0c0a7712u
#define CONT_PASS 0x0c0a7718u
#define CONT_KIND 0x0c0a772cu
#define CONT_SCALED 0x0c0a7738u
#define ONE 0x3f800000u
#define KIND_BITS 0x0f000000u

static float fl(uint32_t bits) { return UBITS(bits); }

static void set_t(vf3_native_aim *a, int value)
{
    a->sr = (a->sr & ~1u) | (value != 0);
}

int vf3_native_node_pass(vf3_native_aim *a,
                         vf3_native_node_pass_cb setup,
                         vf3_native_node_pass_cb scene,
                         vf3_native_node_pass_cb pass,
                         vf3_native_node_pass_cb scaled,
                         vf3_native_node_pass_cb kinded,
                         vf3_native_node_pass_cb tail)
{
    const uint32_t sp = R(15), pr0 = a->pr;
    const uint32_t node = R(4), f = sp - 16u;

    vf3_aim_set_u32(a, sp - 4u, R(14));
    vf3_aim_set_u32(a, sp - 8u, pr0);
    R(15) = f;
    vf3_aim_set_u32(a, f + 4u, node);
    vf3_aim_set_u32(a, f, UBITS(a->fr[4]));

    R(3) = RD(G_SETUP);
    a->pr = CONT_SETUP;
    R(4) = 0u;
    if (!setup || !setup(a)) return 0;

    R(14) = RD(RD(f + 4u) + 4u);           /* the node's record */
    R(3) = 1u;
    set_t(a, (R(14) & 1u) == 0u);
    if (R(14) & 1u) goto leave;

    if (R(14) != 0u) {
        const uint32_t rec = R(14);
        R(3) = RD(G_SCENE);
        R(4) = RD(G_SCENE_ARG);
        a->pr = CONT_SCENE;
        if (!scene || !scene(a)) return 0;

        R(2) = RD(G_PASS);
        a->pr = CONT_PASS;
        if (!pass || !pass(a)) return 0;

        R(14) = rec;
        a->fr[2] = FBITS(RD(f));
        a->fr[3] = FBITS(ONE);
        if (fl(a->fr[3]) > fl(a->fr[2])) {
            R(3) = RD(G_SCALED);
            a->fr[4] = a->fr[2];
            a->pr = CONT_SCALED;
            R(4) = rec;
            if (!scaled || !scaled(a)) return 0;
        } else {
            set_t(a, (RD(G_KIND_MASK) & rec) == 0u);
            if ((rec & KIND_BITS) != 0u) {
                R(2) = RD(G_KIND_FN);
                a->pr = CONT_KIND;
                R(4) = rec;
                if (!kinded || !kinded(a)) return 0;
            }
        }
    }

    R(15) += 8u;
    R(2) = RD(G_TAIL);
    a->pr = RD(R(15)); R(15) += 4u;
    R(4) = 1u;
    R(14) = RD(R(15)); R(15) += 4u;
    a->pr = pr0;
    if (!tail || !tail(a)) return 0;
    return 1;

leave:
    R(15) += 8u;
    a->pr = RD(R(15)); R(15) += 4u;
    R(14) = RD(R(15)); R(15) += 4u;
    return 1;
}
