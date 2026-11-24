# Native text cursor (0x8C0C1754)

`src/native/text_cursor.c` (`vf3_native_text_cursor`) ports the Group B entry
that walks a string and tracks the text cursor:

- r4 = text object, r5 = packed cursor (column in bits 1-6, row in bits 7-12),
  r6 = string, r7 = control-character flag; the object's halfword at +0x20 is
  forwarded to the glyph routine and +0x24 receives the flag;
- with the flag set, backspace returns to the starting column, tab rounds the
  column up to a multiple of eight, and newline / carriage return / backslash
  step the row and return to the starting column;
- any other character goes to the glyph routine (0x8C0C13C4) as an explicit
  callback which answers the new packed cursor in r0; eight saved registers
  and pr are pushed and popped around the walk.

The generated body leaves the T bit from the sign of the packed column on
exit (clear for the ordinary 0..63 range) - the readable port's unconditional
`set T` was not followed.  Two fixture cases (a column/row above 31 and a tab
from column 10) make the six-bit mask and the tab rounding observable in the
mutation gate.

## Evidence

`tests/text_cursor_native_replay.c` (`vf3nativetextcursor`) runs the generated
translation with a family hook and the native port with a callback double over
the same RAM.  It compares r0..r17, every glyph call's arguments and
continuation, and all RAM.  Nine cases cover printable characters, each
control character, controls disabled, an empty string, wide cursors and tab
rounding: **9/9 pass**.

`tests/text_cursor_native_mutations.json` has twelve mutations (masks, shifts,
all control characters, the flag, the callback, the answer unpack and the last
pop); the gate catches **12/12**.  No captured oracle corpus is used; the
evidence is differential against the generated translation.
