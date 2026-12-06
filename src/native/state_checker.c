/* Task state check 0x8c0355a0. */
#include "state_checker.h"
#include "aim_math.h"

static void set_t(vf3_native_aim *a, int condition)
{
    a->sr = (a->sr & ~1u) | (condition != 0);
}

int vf3_native_state_checker(vf3_native_aim *a)
{
    const uint32_t sp = a->r[15];
    const uint32_t state = a->r[4];
    vf3_aim_set_u32(a, sp - 4u, a->r[14]);
    vf3_aim_set_u32(a, sp - 8u, a->pr);
    a->r[15] = sp - 8u;
    a->r[14] = state;
    set_t(a, state == 0);
    if (state) {
        a->r[0] = 0x48u;
        a->r[2] = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, state + 0x48u);
        set_t(a, a->r[2] == 0);
        if (a->r[2]) {
            a->r[0] = (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, state + 0x4cu);
            set_t(a, a->r[0] == 2);
            if (a->r[0] == 2) {
                a->r[4] = state;
                a->pr = 0x0c0355beu;
                if (!a->call || !a->call(a, 0x0c035a4eu, a->pr)) return 0;
            }
            a->r[0] = 0x48u;
            a->r[3] = 0;
            vf3_aim_set_u16(a, a->r[14] + 0x48u, 0);
        }
    }
    a->pr = vf3_aim_u32(a, a->r[15]);
    a->r[14] = vf3_aim_u32(a, a->r[15] + 4u);
    a->r[15] += 8u;
    return 1;
}
