# Native glyph-cell drawer (0x8C0C13C4)

Native port: `src/native/glyph_quad.c` (`vf3_native_glyph_quad`).
Authority: the generated body (fight_adapters_2.c; readable spec
`src/fight/glyph_quad.c`).  The four known font ids (0 / 0x53 / 0x4000 /
0x4030) use the native leaves 0x8C07B4D4 (tex_cell_load), 0x8C07B35C /
0x8C07B398 (sprite_rect_a/b) and 0x8C03F830 (sprite_quad).  Any other font id
tail-calls the alternate drawer (0x8C0C15E8), which is not modelled (the entry
returns the cursor).

## Contract

- In: r4 = text context (u16 colour at +36), r5 = packed cursor word (bits
  1..6 column, 7..12 row), r6 = character code, r7 = font id.  -> r0 = the
  advanced cursor word.
- The font id picks the glyph cell size (FR14 wide, FR15 high) and the cursor
  advance; tex_cell_load describes the font's texture cell; the glyph's
  row/column come from the code; sprite_rect_a/b fill a sprite object on the
  stack; a flags word at 0x0C29B864 can shade it; sprite_quad submits it.
- The FP arithmetic is FPSCR-rounded (bit 0 = toward zero); FR width is four.
  The prologue/epilogue save and restore r11..r14, fr13..fr15 and pr.

## Evidence

- `tests/glyph_quad_native_replay.c` (`vf3nativeglyphquad`): 8 differential
  cases against the generated body through `vf3_matrix_family` (image loaded;
  the sprite globals - index / header tables, SQ state, scale / tint - are
  seeded as in `sprite_quad_native_replay`): ascii A, ascii blank, wide A,
  narrow A, narrow blank, kana (code 100), ascii shaded (0x0100), ascii z-tilt
  (0x0C00).  All match: r11..r15, pr, FR13..FR15, the out-of-window counter and
  the whole RAM (header table / SQ cursor / frame).
- Mutation gate: `tests/glyph_quad_native_mutations.json` (10 entries),
  **10/10 caught**.

## Harness lessons

- The exit SR.T after a non-blank glyph is the **last helper's** (sprite_quad)
  leftover, not glyph_quad's own op - the native and generated sprite_quad
  leave different T.  The test compares T only for the blank early-return paths
  (where glyph_quad's own `code == 32` compare is last), exactly as
  `state_resolve` does.
- The fixture must set the code's bit 3 (e.g. 74) for the column-mask mutation
  to be observable, a shade of 0x0100 (not 0x0300) for the z-tilt test, and a
  kana code >= 97 (e.g. 100) for the kana adjust.