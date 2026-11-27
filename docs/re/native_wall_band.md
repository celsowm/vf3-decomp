# Native wall-band probe (0x8C0BF4B2)

Native port: `src/native/wall_band.c` (`vf3_native_wall_band`).
Authority: the generated body (fight_adapters_2.c, listed with
`tools/adapter_body.py 0x8c0bf4b2 --span 0x16`).  A small call-free leaf that
`wall_flags` (0x8C0CAB30) needs; it is the one non-native helper in that body
(the other four - `div_s32`, `count_leading`, `ring_probe`, `range_flag` - are
already native).

## Contract

- In: r4 = the output float pointer.
- It reads the global block pointer from the pool (0x0C0BF550 -> 0x0C29B864)
  and the band table from 0x0C0BF554 (-> 0x0C10FCD4), takes the low nibble of
  the byte at block+0x1C as a table index (entry stride 4), loads
  `fr3 = table[index]`, stores it to `*r4`, and leaves `fr0 = fr4 - fr3`.
- The pool words and the table live in the 1ST_READ image (read at run time);
  the global block (above the image) carries the index byte.  FR width is four
  (FPSCR.SZ = 0); the subtract is FPSCR-rounded.

## Evidence

- `tests/wall_band_native_replay.c` (`vf3nativewallband`): 8 differential cases
  against the generated body through `vf3_matrix_family` (image loaded), over
  the sixteen nibble indices (0, 1, 7, 15, a high-nibble-set byte, and both
  FPSCR rounding modes).  All match: r0, r1, r4, r5, r15, pr, FR0, FR3, FR4,
  SR.T, the out-of-window counter and the whole RAM window.
- Mutation gate: `tests/wall_band_native_mutations.json` (7 entries, built by
  `tools/mutation_list.py`), **7/7 caught**.

## Note

This is a helper leaf, not one of the 226 M1 call targets, so it does not change
the `native_ledger` count; it is recorded here because it unblocks the
`wall_flags` native port.