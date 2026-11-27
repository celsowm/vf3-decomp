/* tri_strip.c - native 0x8C0568A0, screen-space triangle-strip walker.
 *
 * Uses the model: a->call (the vertex writers + clipper), a->device_write/read
 * (the store queue + QACR), a->bank[3] (the final cursor address).  The fixture
 * uses a degenerate (area 0) triangle, which is dropped before the writer. */
#include "tri_strip.h"
#include "aim_math.h"
#include <fenv.h>
#include <math.h>
#include <stdint.h>

#define R(n) (a->r[(n)])
#define F(n) (a->fr[(n)])
#define SET_T(c) (a->sr = (a->sr & ~1u) | ((c) ? 1u : 0u))

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }
static void w32(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u32(a, p, v); }

static float fop(vf3_native_aim *a, float x, float y, char op)
{
    int old = fegetround(); fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float z; if (op == '+') z = x + y; else if (op == '-') z = x - y; else z = x * y;
    fesetround(old); return vf3_aim_fbits(vf3_aim_ubits(z));
}
static float fmac(vf3_native_aim *a, float x, float y, float z)
{
    int old = fegetround(); fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float r = fmaf(x, y, z); fesetround(old); return vf3_aim_fbits(vf3_aim_ubits(r));
}

enum { BASE_PTR = 0x0C16B8B8, ALT_WRITERS_FLAG = 0x0C055B8C,
       WRITERS = 0x0C056A78, WRITERS_ALT = 0x0C056A84, CLIPPER = 0x0C051F50,
       VERTEX_SHIFT = 4, VERTEX_STRIDE_IN_STREAM = 6, SLOT = 32,
       RET_W0 = 0x0C0569A8, RET_W1 = 0x0C0569B0, RET_W2 = 0x0C0569B8,
       RET_W2_LATER = 0x0C056A20, RET_CLIP_A = 0x0C056A2C, RET_CLIP_B = 0x0C056A3E };

static uint32_t s16(vf3_native_aim *a, uint32_t p) { return (uint32_t)(int32_t)(int16_t)vf3_aim_h16(a, p); }

static uint32_t load_vertex(vf3_native_aim *a, uint32_t r13, int32_t index, int first)
{
    const uint32_t v = r13 + ((uint32_t)index << VERTEX_SHIFT);
    for (int i = 0; i < 4; ++i) F(first + i) = vf3_aim_fbits(u32(a, v + 4u * (uint32_t)i));
    return u32(a, v + 8u);
}
static void shift_vertices_down(vf3_native_aim *a) { for (int i=0;i<4;++i){F(4+i)=F(8+i);F(8+i)=F(12+i);} }
static float screen_area(vf3_native_aim *a)
{
    float x0=F(4),y0=F(5),x1=F(8),y1=F(9),x2=F(12),y2=F(13);
    float dy02=fop(a,y2,y0,'-'),dx12=fop(a,x2,x1,'-');
    float r=fop(a,0.0f,fop(a,dy02,dx12,'*'),'-');
    float dy12=fop(a,y2,y1,'-'),dx02=fop(a,x2,x0,'-');
    r=fmac(a,dx02,dy12,r);
    if ((int32_t)R(5)<0) r=vf3_aim_fbits(vf3_aim_ubits(r)^0x80000000u);
    F(0)=0.0f; F(1)=dy12; F(2)=r; return r;
}

#define GCALL(target, ret) do { if (!a->call(a, (target), (ret))) return 0; } while (0)
#define WRITER(w) do { R(1)=w; GCALL(w, (w)==writer[0]?RET_W0:((w)==writer[1]?RET_W1:RET_W2)); } while (0)
static void close_strip(vf3_native_aim *a, uint32_t *r12) { w32(a,*r12,0xFFFFFFFFu); *r12 += SLOT; }

enum { RESTART, HEAD, LATER, STRIP_END, NEXT_STRIP, STRIP_TOP, FINISH };

int vf3_native_tri_strip(vf3_native_aim *a)
{
    const uint32_t rm = (a->fpscr >> 20) & 3u;
    if (rm >= 2u || (a->fpscr & 0x00180000u)) return 0;
    const uint32_t sp0 = R(15), pr = a->pr, saved_r14 = R(14);
    w32(a, sp0-4, saved_r14); w32(a, sp0-8, pr); R(15) = sp0-8u;
    uint32_t r10=R(10), r12=R(12), r13=R(13), r14=R(4)+4u;
    a->macl = u32(a, BASE_PTR) + 4u;
    const uint32_t writers = u32(a, ALT_WRITERS_FLAG) ? WRITERS_ALT : WRITERS;
    uint32_t writer[3];
    for (int i=0;i<3;++i) writer[i]=u32(a, writers+4u*(uint32_t)i);
    uint32_t r11 = (uint32_t)(int32_t)s16(a, r14); r14 += 2;
    uint32_t r0=0,r1=0,r2=0,r4=0,r5=0,r6=0,r7=0,r8=0,r9=0;
    int state = STRIP_TOP;
    while (state != FINISH) {
        switch (state) {
        case STRIP_TOP: {
            r8 = r14;
            const int32_t first = s16(a, r14+2u); r14 += 8;
            int32_t count = s16(a, r8); r8 += 2;
            const uint32_t z = load_vertex(a, r13, first, 8);
            if (count >= 0) r5 = 0xFFFFFFFFu; else { r5 = 0; count = -count; }
            const int far0 = z > r10, front0 = (int32_t)z >= 0;
            r4 = far0; r9 = front0; if (front0) r5 = ~r5;
            const int32_t second = s16(a, r14);
            r7 = (uint32_t)count - 1u;
            if (r7 == 0) { state = NEXT_STRIP; break; }
            const uint32_t z1 = load_vertex(a, r13, second, 12); r14 += VERTEX_STRIDE_IN_STREAM;
            r4 = (r4<<1)|(z1>r10); r8 -= VERTEX_STRIDE_IN_STREAM;
            if ((int32_t)z1 >= 0) r5 = ~r5;
            r9 = (r9<<1)|((int32_t)z1>=0);
            state = RESTART; break;
        }
        case RESTART: r6=0; r0=r4; state=HEAD; break;
        case HEAD: {
            r7 -= 1;
            const int32_t next = s16(a, r14);
            if (r7 == 0) { state = NEXT_STRIP; break; }
            r2 = (r9&4u)?0u:0xFFFFFFFFu;
            shift_vertices_down(a);
            r1 = (uint32_t)next;
            const uint32_t z = load_vertex(a, r13, next, 12); r14 += VERTEX_STRIDE_IN_STREAM;
            r5 ^= r2; r0 = ((r0<<1)|(z>r10))&7u;
            if ((int32_t)z >= 0) r5 = ~r5;
            r9 = (r9<<1)|((int32_t)z>=0);
            r8 += VERTEX_STRIDE_IN_STREAM;
            if (r0 == 7) break;
            if (!(screen_area(a) > 0.0f)) break;
            r6 = r12;
            if (r0 != 0) { r4=r0; GCALL(CLIPPER, RET_CLIP_A); state=RESTART; break; }
            r4 = r0;
            WRITER(writer[0]); WRITER(writer[1]); WRITER(writer[2]);
            r2 = 4; state = LATER; break;
        }
        case LATER: {
            r7 -= 1;
            const int32_t next = s16(a, r14);
            r0 = (uint32_t)next;
            if (r7 == 0) { state = STRIP_END; break; }
            r2 = (r9&4u)?0u:0xFFFFFFFFu;
            shift_vertices_down(a);
            const uint32_t z = load_vertex(a, r13, next, 12); r14 += VERTEX_STRIDE_IN_STREAM;
            r5 ^= r2;
            const int front = (int32_t)z >= 0;
            r9 = (r9<<1)|front; if (front) r5 = ~r5;
            const float area = screen_area(a);
            r4 = (r4<<1)|(z>r10);
            r8 += VERTEX_STRIDE_IN_STREAM;
            if (!(area > 0.0f)) { r0=0xFFFFFFFFu; close_strip(a,&r12); state=RESTART; break; }
            if (r4 != 0) { close_strip(a,&r12); r4=1; GCALL(CLIPPER, RET_CLIP_B); state=RESTART; break; }
            R(1) = writer[2];
            GCALL(writer[2], RET_W2_LATER);
            r2 = 4;
            r0 = (uint32_t)(int32_t)s16(a, r14);
            break;
        }
        case STRIP_END:
            if (r6 != 0) { r0=0xFFFFFFFFu; close_strip(a,&r12); }
            state = NEXT_STRIP; break;
        case NEXT_STRIP:
            r11 -= 1; state = r11 == 0 ? FINISH : STRIP_TOP; break;
        default: return 0;
        }
    }
    const uint32_t sink = a->bank[3];
    w32(a, sink, r12);
    R(4) = r14; R(3) = sink;
    R(8) = r8; R(9) = r9; R(10) = r10; R(11) = r11; R(12) = r12; R(13) = r13;
    R(14) = saved_r14; R(15) = sp0; a->pr = pr;
    return 1;
}