/* glyph_quad.c - native 0x8C0C13C4, draw one character cell of the HUD font.
 *
 * Transcribed from the readable spec (src/fight/glyph_quad.c) into the native
 * shape.  The four known font ids use the native leaves 0x8C07B4D4
 * (tex_cell_load), 0x8C07B35C / 0x8C07B398 (sprite_rect_a/b) and 0x8C03F830
 * (sprite_quad).  Any other font id tail-calls the alternate drawer
 * (0x8C0C15E8), which is not modelled (the entry returns the cursor).
 *
 * The FP arithmetic is FPSCR-rounded (bit 0 = toward zero); FR width is four.
 * The prologue/epilogue save and restore r11..r14, fr13..fr15 and pr. */
#include "glyph_quad.h"
#include "tex_cell_load.h"
#include "sprite_rect_a.h"
#include "sprite_rect_b.h"
#include "sprite_quad.h"
#include "aim_math.h"
#include <fenv.h>
#include <math.h>
#include <stdint.h>

#define R(n) (a->r[(n)])
#define F(n) (a->fr[(n)])

enum {
    TEX_CELL_LOAD = 0x8C07B4D4, SPRITE_RECT_A = 0x8C07B35C, SPRITE_RECT_B = 0x8C07B398,
    SPRITE_QUAD = 0x8C03F830,
    CONST_8 = 0x41000000, CONST_16 = 0x41800000, CONST_24 = 0x41C00000,
    TILT_Z = 0x3F333333, TILT_X = 0x3B666666, TILT_Y = 0x3AE66666,
    COLOR_SCALE_TABLE = 0x0C10FE94, SHADE_FLAGS = 0x0C29B864, SPRITE_CELL_TABLE = 0x0C2A620C,
    FONT_ASCII = 0, FONT_NARROW = 0x53, FONT_WIDE = 0x4000, FONT_WIDE_KANA = 0x4030,
    HEADER_PLAIN = 0x0605, HEADER_SHADED = 0x1605,
    LOCAL_CTX = 0, LOCAL_V = 4, LOCAL_X1 = 8, LOCAL_Y1 = 12, LOCAL_U = 16, LOCAL_SPRITE = 20,
    SPRITE_SHADE_Z = 68
};

static uint32_t u32(vf3_native_aim *a, uint32_t p) { return vf3_aim_u32(a, p); }
static void w32(vf3_native_aim *a, uint32_t p, uint32_t v) { vf3_aim_set_u32(a, p, v); }
static uint16_t u16(vf3_native_aim *a, uint32_t p) { return (uint16_t)vf3_aim_h16(a, p); }
static float f32(vf3_native_aim *a, uint32_t p) { return vf3_aim_fbits(u32(a, p)); }

static float fop(vf3_native_aim *a, float x, float y, char op)
{
    int old = fegetround();
    fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float z;
    if (op == '+') z = x + y;
    else if (op == '-') z = x - y;
    else z = x * y;
    fesetround(old);
    uint32_t u = vf3_aim_ubits(z);
    if ((a->fpscr & 0x40000u) && !(u & 0x7f800000u) && (u & 0x7fffffu)) u &= 0x80000000u;
    return vf3_aim_fbits(u);
}
static float fmac(vf3_native_aim *a, float x, float y, float z)
{
    int old = fegetround();
    fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float r = fmaf(x, y, z);
    fesetround(old);
    uint32_t u = vf3_aim_ubits(r);
    if ((a->fpscr & 0x40000u) && !(u & 0x7f800000u) && (u & 0x7fffffu)) u &= 0x80000000u;
    return vf3_aim_fbits(u);
}
static float from_int(vf3_native_aim *a, int32_t v)
{
    int old = fegetround();
    fesetround((a->fpscr & 1u) ? FE_TOWARDZERO : FE_TONEAREST);
    volatile float z = (float)v;
    fesetround(old);
    return z;
}

#define FADD(d, m) F(d) = fop(a, F(d), F(m), '+')
#define FSUB(d, m) F(d) = fop(a, F(d), F(m), '-')
#define FMUL(d, m) F(d) = fop(a, F(d), F(m), '*')

void vf3_native_glyph_quad(vf3_native_aim *a)
{
    const uint32_t sp0 = R(15);
    const uint32_t pr0 = a->pr;
    const uint32_t frame = sp0 - 32u - 72u;
    const uint32_t ctx = R(4), cursor0 = R(5), code0 = R(6), font = R(7);
    const uint32_t saved[4] = { R(14), R(13), R(12), R(11) };
    const uint32_t saved_fr[3] = { vf3_aim_ubits(F(15)), vf3_aim_ubits(F(14)), vf3_aim_ubits(F(13)) };

    for (int i = 0; i < 4; ++i) w32(a, sp0 - 4u * (uint32_t)(i + 1), saved[i]);
    for (int i = 0; i < 3; ++i) w32(a, sp0 - 16u - 4u * (uint32_t)(i + 1), saved_fr[i]);
    w32(a, sp0 - 32u, pr0);
    w32(a, frame + LOCAL_CTX, ctx);

    R(12) = cursor0;
    R(14) = code0;
    R(11) = font;
    R(15) = frame;
    const uint32_t col = (cursor0 >> 1) & 63u, row = (cursor0 >> 7) & 63u;
    F(13) = vf3_aim_fbits(CONST_8);
    const float u = fop(a, from_int(a, (int32_t)col), F(13), '*');
    const float v = fop(a, from_int(a, (int32_t)row), F(13), '*');
    w32(a, frame + LOCAL_U, vf3_aim_ubits(u));
    w32(a, frame + LOCAL_V, vf3_aim_ubits(v));

    R(4) = font;
    a->pr = 0x0C0C1424u;
    vf3_native_tex_cell_load(a);
    const uint32_t cell = R(0);                        /* r13 = scratch block */
    R(13) = cell;
    R(15) = frame;
    float cw = 0.0f, ch = 0.0f;                        /* FR14 / FR15 */
    uint32_t cursor = cursor0, code = code0;
    int skip_check = 0;
    const float sixteen = vf3_aim_fbits(CONST_16);
    F(4) = sixteen;
    switch (font) {
    case FONT_ASCII:      ch = sixteen; cw = F(13); cursor += 2; break;
    case FONT_WIDE:       ch = F(13); cw = ch; cursor += 2; break;
    case FONT_NARROW:
        cw = ch = sixteen;
        cursor += 4;
        if (code == 32) { R(0) = cursor; goto epilogue; }
        code -= 16;
        skip_check = 1;
        break;
    case FONT_WIDE_KANA:
        if (code >= 97) code -= 32;
        cw = sixteen;
        ch = vf3_aim_fbits(CONST_24);
        code -= 32;
        cursor += 4;
        break;
    default: {                                         /* alternate font: not modelled */
        R(0) = cursor0;
        goto epilogue;
    }
    }
    R(12) = cursor;
    R(14) = code;
    F(14) = cw;
    F(15) = ch;
    if (!skip_check && code == 32) { R(0) = cursor; goto epilogue; }

    {
        const float gx = from_int(a, (int32_t)(code & 15u));
        const float x1 = fmac(a, cw, gx, f32(a, cell));
        w32(a, frame + LOCAL_X1, vf3_aim_ubits(x1));
        const uint32_t grow = (code & 0xF0u) >> 4;
        const float gy = from_int(a, (int32_t)grow);
        const float y1 = fmac(a, ch, gy, f32(a, cell + 4u));
        w32(a, frame + LOCAL_Y1, vf3_aim_ubits(y1));
        R(14) = grow;

        const float cell_w = f32(a, cell + 16u), cell_h = f32(a, cell + 20u);
        const float ew = fop(a, cw, cell_w, '*');
        const uint32_t colour = u16(a, u32(a, frame + LOCAL_CTX) + 36u);
        const float eh = fop(a, ch, cell_h, '*');
        const float scale = f32(a, COLOR_SCALE_TABLE + 4u * colour);
        const uint32_t sprite = frame + LOCAL_SPRITE;

        R(4) = sprite;
        R(13) = cell;
        F(4) = f32(a, frame + LOCAL_U);
        F(5) = f32(a, frame + LOCAL_V);
        F(6) = ew;
        F(7) = eh;
        F(8) = scale;
        R(0) = 16;
        R(2) = SPRITE_RECT_A;
        a->pr = 0x0C0C151Au;
        vf3_native_sprite_rect_a(a);
        R(15) = frame;

        R(4) = sprite;
        R(3) = SPRITE_RECT_B;
        F(9) = cell_h;
        F(8) = cell_w;
        F(5) = f32(a, frame + LOCAL_Y1);
        F(4) = f32(a, frame + LOCAL_X1);
        F(7) = ch;
        F(6) = cw;
        a->pr = 0x0C0C1536u;
        vf3_native_sprite_rect_b(a);
        R(15) = frame;

        float z = 1.0f;
        uint32_t header = HEADER_PLAIN;
        const uint32_t shade = u32(a, SHADE_FLAGS);
        w32(a, frame + SPRITE_SHADE_Z, vf3_aim_ubits(z));
        if ((shade & 0x0C00u) != 0) {
            header = HEADER_SHADED;
        } else if ((shade & 0x0300u) != 0) {
            header = HEADER_SHADED;
            z = vf3_aim_fbits(TILT_Z);
            w32(a, frame + SPRITE_SHADE_Z, vf3_aim_ubits(z));
            const float tx = vf3_aim_fbits(TILT_X), ty = vf3_aim_fbits(TILT_Y);
            w32(a, frame + 36u, vf3_aim_ubits(fop(a, f32(a, frame + 36u), tx, '-')));
            w32(a, frame + 44u, vf3_aim_ubits(fop(a, f32(a, frame + 44u), ty, '+')));
            w32(a, frame + 52u, vf3_aim_ubits(fop(a, f32(a, frame + 52u), ty, '-')));
            F(4) = ty;
        }
        const uint32_t cell_index = u32(a, cell + 32u);
        const uint32_t sprite_cell = u16(a, SPRITE_CELL_TABLE + 2u * cell_index);
        w32(a, frame + LOCAL_SPRITE, sprite_cell);
        w32(a, frame + 60u, 0);
        w32(a, frame + 64u, header);
        R(4) = sprite;
        R(3) = SPRITE_QUAD;
        R(2) = sprite_cell;
        R(5) = shade;
        a->pr = 0x0C0C15A0u;
        vf3_native_sprite_quad(a);
    }
    R(0) = cursor;
epilogue:
    R(15) = sp0;
    R(14) = saved[0];
    R(13) = saved[1];
    R(12) = saved[2];
    R(11) = saved[3];
    F(15) = vf3_aim_fbits(saved_fr[0]);
    F(14) = vf3_aim_fbits(saved_fr[1]);
    F(13) = vf3_aim_fbits(saved_fr[2]);
    a->pr = pr0;
}