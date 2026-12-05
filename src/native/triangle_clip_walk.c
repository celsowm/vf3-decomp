/* Triangle clipping walk at 0x8C048D60. Helper addresses and return PCs are
 * guest addresses: the caller supplies the existing rendering helpers. */
#include "triangle_clip_walk.h"
#include "aim_math.h"

#define R(n) (a->r[(n)])
#define T(v) (a->sr = (a->sr & ~1u) | ((v) ? 1u : 0u))
#define CALL(addr, ret) do { a->pr = (ret); if (!a->call(a, (addr), (ret))) return 0; } while (0)
#define LIGHT 0x8C048B00u
#define RING  0x8C048C20u
#define EMIT  0x8C048BE0u
#define EDGE  0x8C048CC0u
#define POINT 0x8C048C80u

int vf3_native_triangle_clip_walk(vf3_native_aim *a)
{
    if (!a || !a->call) return 0;
    if (a->sr & 1u) return a->call(a, 0x8C0480C0u, a->pr);

    R(15) -= 4; vf3_aim_set_u32(a, R(15), R(10));
    R(15) -= 4; vf3_aim_set_u32(a, R(15), R(11));
    R(15) -= 4; vf3_aim_set_u32(a, R(15), a->pr);
    R(3) = vf3_aim_u32(a, R(4)); R(4) += 4;
    for (;;) {
        R(9) = 0; CALL(0x8C048EC0u, 0x8C048D72u);
        R(0) = R(9); T(R(0) == 0);
        if (R(0) == 0) {
            R(9) = R(3); R(3) = 3;
            CALL(LIGHT, 0x8C048DDAu); CALL(EMIT, 0x8C048DDEu);
            CALL(LIGHT, 0x8C048DE2u); CALL(EMIT, 0x8C048DE6u);
            CALL(LIGHT, 0x8C048DEAu); CALL(EMIT, 0x8C048DEEu);
            R(3) = R(9);
        } else {
            T(R(0) == 7);
            if (R(0) == 7) {
                for (int i = 0; i < 3; ++i) {
                    R(0) = vf3_aim_u32(a, R(4)); T(!(R(0) & 1u));
                    R(4) += 8; if (!(a->sr & 1u)) R(4) += 24;
                }
            } else {
                R(11) = 0; CALL(LIGHT, 0x8C048D80u); CALL(RING, 0x8C048D84u);
                R(11) = 1; CALL(LIGHT, 0x8C048D88u); CALL(RING, 0x8C048D8Cu);
                R(11) = 2; CALL(LIGHT, 0x8C048D90u); CALL(RING, 0x8C048D94u);
                R(0) = R(12); T(!(R(0) & 1u)); R(9) <<= 2;
                if (!(a->sr & 1u)) CALL(0x8C048C40u, 0x8C048DA0u);
                switch (R(9) >> 2) {
                case 1:
                    T(0); R(0)=0; CALL(POINT,0x8C048E1Au);
                    T(0); R(0)=1; CALL(POINT,0x8C048E20u);
                    T(0); R(11)=2; R(0)=0; CALL(EDGE,0x8C048E28u);
                    T(1); R(0)=1; CALL(EDGE,0x8C048E2Eu); break;
                case 2:
                    T(0); R(0)=0; CALL(POINT,0x8C048E38u);
                    T(0); R(11)=1; R(0)=0; CALL(EDGE,0x8C048E40u);
                    T(0); R(11)=2; R(0)=2; CALL(POINT,0x8C048E48u);
                    T(1); R(0)=1; CALL(EDGE,0x8C048E4Eu); break;
                case 3:
                    T(0); R(0)=0; CALL(POINT,0x8C048E58u);
                    T(0); R(11)=1; R(0)=0; CALL(EDGE,0x8C048E60u);
                    T(1); R(11)=2; R(0)=0; CALL(EDGE,0x8C048E68u); break;
                case 4:
                    T(0); R(11)=1; R(0)=0; CALL(EDGE,0x8C048E74u);
                    T(0); R(0)=1; CALL(POINT,0x8C048E7Au);
                    T(0); R(11)=2; R(0)=0; CALL(EDGE,0x8C048E82u);
                    T(1); R(0)=2; CALL(POINT,0x8C048E88u); break;
                case 5:
                    T(0); R(11)=1; R(0)=0; CALL(EDGE,0x8C048E94u);
                    T(0); R(0)=1; CALL(POINT,0x8C048E9Au);
                    T(1); R(11)=2; R(0)=1; CALL(EDGE,0x8C048EA2u); break;
                case 6:
                    T(0); R(11)=2; R(0)=0; CALL(EDGE,0x8C048EAEu);
                    T(0); R(0)=1; CALL(EDGE,0x8C048EB4u);
                    T(1); R(0)=2; CALL(POINT,0x8C048EBAu); break;
                default: return 0;
                }
            }
        }
        --R(3); T(R(3) == 0);
        if (a->sr & 1u) break;
    }
    R(0) = 1; a->pr = vf3_aim_u32(a, R(15)); R(15) += 4;
    R(12) |= R(0); R(11) = vf3_aim_u32(a, R(15)); R(15) += 4;
    R(10) = vf3_aim_u32(a, R(15)); R(15) += 4;
    return 1;
}
