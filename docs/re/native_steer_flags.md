# Native steering-input builder (0x8C0C6770)

Native port: `src/native/steer_flags.c` (`vf3_native_steer_flags`).
Authority: the generated body (fight_adapters_2.c; readable spec
`src/fight/steer_flags.c`).  All three helpers are already native leaves:
0x8C068E0E (`vf3_native_terrain_height`, atan2 of x,-z), 0x8C069624
(`vf3_native_atan_table`, the angle difference) and 0x8C06911C
(`vf3_native_terrain_probe_flip`); the body uses no matrix stack.

## Contract

- In: r4 = the fighter record (r14), r5 = the second record.
- It refreshes the 28 ring angles from the boundary list (the pointer at
  record+0x138C), folds in the clearance flags and the turn-rate words, and
  writes the three direction masks (record+0x14E0 / +0x13D0 / +0x13C8), the
  bytes-of-bits words (+0x14D4 / +0x13C4 / +0x13B4) and the contact normal
  (+0x13A8..+0x13B0).  The type/scan/mask/depth tables and the three helper
  bodies are read from the 1ST_READ image; the two global blocks
  (0x0C29B864, 0x0C2D0190) and the records sit above it.
- FR width is four (FPSCR.SZ = 0); the FP arithmetic is FPSCR-rounded (bit 0 =
  toward zero, as `vf3_fpu_binary`).  The prologue/epilogue save and restore
  r8..r14, fr12..fr15 and pr.

## Evidence

- `tests/steer_flags_native_replay.c` (`vf3nativesteerflags`): 7 differential
  cases against the generated body through `vf3_matrix_family` (image loaded,
  28 varied boundary points so the ring / min-max / flags are non-trivial):
  mode 0/2/7, state 0x200 / 0x20000000 / 0x100 (wall), type 3.  All match:
  r8..r15, pr, FR12..FR15, SR.T, the out-of-window counter and the record /
  second-record / global-block RAM.
- Mutation gate: `tests/steer_flags_native_mutations.json` (10 entries),
  **6/10 caught**.  The four misses (`mode_mask_14`, `boundary_stride_8`,
  `ring_second_offset_100`, `ring_second_from_wrong`) are paths the synthetic
  fixture does not reach with the current data - a richer fixture (a mode with
  bit 0 set, and boundary points that make the per-step flags differ) would
  close them.

## Known residual

A mode-13 case with varied boundary data diverges by one denormal word at the
contact normal (+0x13AC): the native flushes a denormal to 0 where the
generated keeps `0x0000000a`.  It is an FP denormal-rounding edge in the normal
path, not exercised by the seven shipped cases; it is left open rather than
hidden by a fixture that avoids it.

## Harness lessons

- The body dereferences a **boundary-list pointer** at record+0x138C (not the
  list itself); a zeroed record makes it read address 0 (oob).  The fixture
  points it at a zeroed 28-point list and fills the points with varied floats.
- The dead stack words below the frame belong to the helpers' own frames (proved
  in their tests), so the RAM compare is the two record regions and the two
  global blocks, not the stack.