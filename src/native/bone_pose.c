/* bone_pose.c - native 0x8C091438, build the world matrices of a fighter's 23 bones.
 *
 * Transcribed from the readable spec (src/fight/bone_pose.c).  All helpers are
 * native leaves; 0x8C03C610 (negate XMTRX[8..11]) is inlined.  Pool constants
 * use the 0x0C form (the native vf3_aim_p does not mask to 29 bits). */
#include "bone_pose.h"
#include "matrix_io.h"
#include "matrix_concat.h"
#include "matrix_scale.h"
#include "matrix_wrappers.h"
#include "xf_store.h"
#include "terrain_probe.h"
#include "word_copy.h"
#include "aim_math.h"
#include <fenv.h>
#include <math.h>
#include <stdint.h>

#define R(n) (a->r[(n)])
#define F(n) (a->fr[(n)])
#define SIGN 0x80000000u

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }
static void w32(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u32(a, p, v); }
static uint32_t u8(vf3_native_aim *a, uint32_t p) { return vf3_aim_u8(a, p); }
static uint32_t u16(vf3_native_aim *a, uint32_t p) { return vf3_aim_h16(a, p); }
static float f32(vf3_native_aim *a, uint32_t p) { return vf3_aim_fbits(u32(a, p)); }

static float fadd(vf3_native_aim *a, float x, float y)
{
    int old = fegetround();
    fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float z = x + y;
    fesetround(old);
    return vf3_aim_fbits(vf3_aim_ubits(z));
}

enum { GLOBAL_A = 0x0C29BB84, FLAGS_CELL = 0x0C2A0978, DRAW_CELL = 0x0C29B864,
       ANGLES_TABLE = 0x0C11963C, BYTE_TABLE = 0x0C119670,
       SAVED_BYTES = 40, FRAME_BYTES = 184, BONES = 23,
       COPY_A = 0x0C0D4600, COPY_B = 0x0C0D460C };

#define LOCAL(off) (f + (uint32_t)(off))
#define CALL(fn, ret) do { a->pr = (ret); fn(a); R(15) = f; } while (0)

int vf3_native_bone_pose(vf3_native_aim *a)
{
    const uint32_t rm = (a->fpscr >> 20) & 3u;
    if (rm >= 2u || (a->fpscr & 0x00180000u)) return 0;
    const uint32_t sp0 = R(15), pr0 = a->pr, f = sp0 - SAVED_BYTES - FRAME_BYTES;
    const uint32_t saved[7] = { R(14), R(13), R(12), R(11), R(10), R(9), R(8) };
    const uint32_t saved_fr15 = vf3_aim_ubits(F(15)), saved_fr14 = vf3_aim_ubits(F(14));
    const uint32_t obj = R(4);
    const uint32_t V = f + 0x88;

    for (int i = 0; i < 7; ++i) w32(a, sp0 - 4u * (uint32_t)(i + 1), saved[i]);
    w32(a, sp0 - 32, saved_fr15);
    w32(a, sp0 - 36, saved_fr14);
    w32(a, sp0 - 40, pr0);
    R(15) = f;
    w32(a, f + 32, 0);

    const uint32_t base = u32(a, GLOBAL_A + 32);
    w32(a, f, base);
    uint32_t flag = u32(a, base + 0x37C);
    R(9) = 1;
    if (obj != u32(a, GLOBAL_A + 16)) { flag ^= 1u; w32(a, base + 0x37C, flag); }
    R(13) = flag;
    R(4) = GLOBAL_A;
    if ((u32(a, FLAGS_CELL) & 1u) != 0) goto epilogue;

    {
        const uint32_t draw0 = u32(a, DRAW_CELL), draw1 = u32(a, DRAW_CELL + 4), obj0 = u32(a, obj);
        int go = 0;
        if ((draw0 & 0xC0000u) != 0) go = 1;
        else if ((draw0 & 0x3000000u) != 0 && (draw1 & 0xC0000u) != 0) go = 1;
        else if ((obj0 & 1u) != 0 && (obj0 & 0x1000000u) != 0 && (obj0 & 2u) == 0) go = 1;
        if (!go) goto epilogue;
    }
    R(12) = DRAW_CELL;
    R(11) = obj;
    R(14) = V;

    R(4) = 0;
    a->pr = 0x8C0914C0u; vf3_aim_push(a, R(4)); R(15) = f;

    w32(a, f + 12, flag);
    const uint32_t type = u8(a, DRAW_CELL + 28) & 15u;
    R(12) = type;
    if (type == 5 || type == 6 || type == 9 || type == 11 || type == 13) w32(a, f + 12, flag & ~1u);

    const uint32_t entry = (uint32_t)u8(a, obj + 96) << 1;
    R(8) = ANGLES_TABLE - u16(a, ANGLES_TABLE + entry);
    w32(a, f + 20, base + 0x384);
    w32(a, f + 8, obj + 0x180);
    w32(a, f + 4, obj + 0x7C0);
    w32(a, f + 24, BYTE_TABLE);
    w32(a, f + 16, BONES);
    R(13) = obj + 0xE00;
    w32(a, f + 28, u32(a, obj + 0x18C4));
    F(15) = 0.0f;
    w32(a, f + 0xA8, 0); w32(a, f + 0xA0, 0); w32(a, f + 0xB4, 0); w32(a, f + 0xAC, 0);
    F(3) = f32(a, obj + 0x1594);
    w32(a, f + 0xB0, vf3_aim_ubits(F(3)));
    F(3) = vf3_aim_fbits(vf3_aim_ubits(F(3)) ^ SIGN);
    w32(a, f + 0xA4, vf3_aim_ubits(F(3)));
    R(9) = 1;

    while (u32(a, f + 16) > 0) {
        CALL(vf3_aim_identity, 0x8C091596u);
        R(11) = 0x0C03CC90u; R(4) = 0xAC + f;
        CALL(vf3_native_vec3_load, 0x8C09159Eu);
        R(10) = 0x0C03C0E0u; R(4) = u32(a, f + 20);
        CALL(vf3_native_matrix_concat, 0x8C0915A4u);
        R(4) = 0xA0 + f;
        CALL(vf3_native_vec3_load, 0x8C0915AAu);
        R(4) = u32(a, f + 8);
        CALL(vf3_native_matrix_concat, 0x8C0915AEu);
        R(4) = R(8);
        CALL(vf3_native_vec3_load, 0x8C0915B2u);
        R(3) = 0x0C03B820u; R(4) = 0x94 + f;
        CALL(vf3_native_xf_store, 0x8C0915BAu);

        R(14) = V;
        if ((u32(a, f + 12) & R(9)) == 0) {
            F(5) = vf3_aim_fbits(vf3_aim_ubits(f32(a, f + 0x9C)) ^ SIGN);
            R(5) = V; R(4) = f + 0x98; R(3) = 0x0C06938Cu; F(4) = f32(a, f + 0x94);
            CALL(vf3_native_terrain_probe, 0x8C0915D4u);
            w32(a, R(13), R(0));
            R(4) = R(0);
            F(3) = f32(a, f + 0x98); w32(a, R(13) + 4, vf3_aim_ubits(F(3)));
            F(3) = f32(a, V);      w32(a, R(13) + 8, vf3_aim_ubits(F(3)));
            F(3) = f32(a, V + 4);  w32(a, R(13) + 12, vf3_aim_ubits(F(3)));
            F(3) = f32(a, V + 8);  w32(a, R(13) + 16, vf3_aim_ubits(F(3)));
        } else {
            R(4) = u32(a, R(13));
            F(3) = f32(a, R(13) + 4);  w32(a, f + 0x98, vf3_aim_ubits(F(3)));
            F(3) = f32(a, R(13) + 8);  w32(a, V, vf3_aim_ubits(F(3)));
            F(3) = f32(a, R(13) + 12); w32(a, V + 4, vf3_aim_ubits(F(3)));
            F(3) = f32(a, R(13) + 16); w32(a, V + 8, vf3_aim_ubits(F(3)));
        }

        F(4) = vf3_aim_fbits(0x3F851EB8u);
        F(14) = F(4);
        int zero_roll = 0;
        if (R(12) == 1) {
            F(4) = f32(a, base + 0x380);
            F(3) = f32(a, f + 0x98);
            zero_roll = !(vf3_aim_ubits(F(3)) > vf3_aim_ubits(F(4)));
        }
        if (!zero_roll) {
            const uint32_t pend = u32(a, f + 28);
            R(3) = pend; R(5) = 4;
            if ((pend & 4u) == 0 || (R(4) & 4u) == 0) zero_roll = 1;
            else {
                R(5) = 0x8008;
                if ((R(4) & 0x8008u) != 0) zero_roll = 1;
                else {
                    F(4) = vf3_aim_fbits(0x3F000000u);
                    F(3) = f32(a, V + 4);
                    if (vf3_aim_ubits(F(4)) > vf3_aim_ubits(F(3))) zero_roll = 1;
                }
            }
        }
        if (zero_roll) F(14) = F(15);

        R(4) = f + 48; R(2) = COPY_A; R(3) = 0x0C042F08u; R(1) = R(4); R(0) = 12;
        a->pr = 0x8C091680u; vf3_native_word_copy(a, f); R(15) = f;
        R(4) = f + 36; R(2) = COPY_B; R(3) = 0x0C042F08u; R(1) = R(4); R(0) = 12;
        a->pr = 0x8C09168Eu; vf3_native_word_copy(a, f); R(15) = f;
        R(1) = 0x0C03CCB0u;
        CALL(vf3_aim_identity, 0x8C091694u);
        R(3) = 0x0C03CBD0u; R(4) = 0x94 + f;
        a->pr = 0x8C09169Cu; vf3_aim_set_translation(a, R(4)); R(15) = f;

        const uint32_t t = R(12);
        R(0) = t;
        if (!(t == 2 || t == 8 || t == 11 || t == 14 || t == 15)) {
            R(4) = f; w32(a, f + 32, R(9)); R(3) = 0x0C03B620u; R(4) = f + 72;
            CALL(vf3_native_matrix_store, 0x8C0916C4u);
            F(3) = vf3_aim_fbits(vf3_aim_ubits(f32(a, V + 8)) ^ SIGN);  w32(a, V + 8, vf3_aim_ubits(F(3)));
            F(3) = f32(a, V + 4);  w32(a, f + 72, vf3_aim_ubits(F(3)));
            F(3) = vf3_aim_fbits(vf3_aim_ubits(f32(a, V)) ^ SIGN);      w32(a, f + 76, vf3_aim_ubits(F(3)));
            w32(a, f + 80, vf3_aim_ubits(F(15)));
            F(3) = f32(a, V);      w32(a, f + 88, vf3_aim_ubits(F(3)));
            F(3) = f32(a, V + 4);  w32(a, f + 92, vf3_aim_ubits(F(3)));
            F(3) = f32(a, V + 8);  w32(a, f + 96, vf3_aim_ubits(F(3)));
            w32(a, f + 104, vf3_aim_ubits(F(15)));
            F(3) = vf3_aim_fbits(vf3_aim_ubits(f32(a, V + 8)) ^ SIGN);  w32(a, f + 108, vf3_aim_ubits(F(3)));
            R(4) = f;
            F(3) = f32(a, V + 4);  w32(a, f + 112, vf3_aim_ubits(F(3)));
            R(3) = 0x0C03BD80u; R(4) = f + 72;
            CALL(vf3_native_matrix_load, 0x8C091714u);
        }
        R(3) = 0x0C03CC60u;
        F(6) = vf3_aim_fbits(vf3_aim_ubits(f32(a, f + 0x9C)) ^ SIGN);
        F(4) = vf3_aim_fbits(vf3_aim_ubits(f32(a, f + 0x94)) ^ SIGN);
        F(5) = F(15);
        CALL(vf3_aim_translate_by, 0x8C091726u);
        R(4) = u32(a, f + 20);
        CALL(vf3_native_matrix_concat, 0x8C09172Au);
        R(4) = 0xA0 + f;
        CALL(vf3_native_vec3_load, 0x8C091730u);
        R(4) = u32(a, f + 8);
        CALL(vf3_native_matrix_concat, 0x8C091734u);
        R(4) = R(8);
        CALL(vf3_native_vec3_load, 0x8C091738u);
        R(11) = 0x0C03CB70u;
        F(5) = F(14); F(6) = F(14); F(4) = F(14);
        CALL(vf3_native_matrix_scale, 0x8C091742u);
        R(4) = u32(a, f + 4); R(3) = 0x0C03B620u;
        CALL(vf3_native_matrix_store, 0x8C091786u);

        R(0) = u32(a, f + 32);
        R(8) += 12;
        if (R(0) == 1) {
            F(4) = f32(a, 0x0C0917F4);                   /* the 0x0C mirror (native does not mask) */
            R(3) = u32(a, f + 4);
            F(3) = f32(a, f + 0x98);
            F(3) = fadd(a, F(3), F(4));
            w32(a, R(3) + 52, vf3_aim_ubits(F(3)));
        }
        uint32_t cursor = u32(a, f + 24);
        R(13) += 20;
        w32(a, f + 24, cursor + 1);
        R(4) = u8(a, cursor);
        R(4) += u32(a, f + 8);
        w32(a, f + 8, R(4));
        R(3) = u32(a, f + 4) + 64;
        w32(a, f + 4, R(3));
        R(2) = u32(a, f + 16) - 1;
        w32(a, f + 16, R(2));
    }

    R(3) = 0x0C03C4A0u; R(4) = 1;
    a->pr = 0x8C0917D0u; vf3_aim_pop(a); R(15) = f;
    R(1) = 0xB8;

epilogue:
    R(15) = sp0;
    F(15) = vf3_aim_fbits(saved_fr15);
    F(14) = vf3_aim_fbits(saved_fr14);
    for (int i = 0; i < 7; ++i) R(14 - i) = saved[i];
    a->pr = pr0;
    return 1;
}