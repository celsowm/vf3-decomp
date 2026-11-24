/* text_cursor.h - native port of 0x8C0C1754.  See text_cursor.c and
 * docs/re/native_text_cursor.md. */
#ifndef VF3_NATIVE_TEXT_CURSOR_H
#define VF3_NATIVE_TEXT_CURSOR_H

#include "aim_math.h"

/* The glyph routine (0x8C0C13C4) gets r4 = object, r5 = packed cursor,
 * r6 = character, r7 = the object's halfword, and answers a new cursor in
 * r0.  It is an explicit callback with the guest's continuation in a->pr. */
typedef int (*vf3_native_text_glyph)(vf3_native_aim *);

int vf3_native_text_cursor(vf3_native_aim *a, vf3_native_text_glyph glyph);

#endif
