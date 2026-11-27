/* glyph_quad.h - native port of the on-screen font cell drawer (0x8C0C13C4).
 *
 * See glyph_quad.c and docs/re/native_glyph_quad.md. */
#ifndef VF3_NATIVE_GLYPH_QUAD_H
#define VF3_NATIVE_GLYPH_QUAD_H
#include "motion_aim.h"

/* Run 0x8C0C13C4.  In: r4 = text context, r5 = packed cursor word, r6 = char
 * code, r7 = font id.  The four known fonts (0 / 0x53 / 0x4000 / 0x4030) use
 * the native leaves tex_cell_load / sprite_rect_a / sprite_rect_b /
 * sprite_quad; any other font id tail-calls the alternate drawer
 * (0x8C0C15E8), which is not modelled.  -> r0 = the advanced cursor word. */
void vf3_native_glyph_quad(vf3_native_aim *a);

#endif