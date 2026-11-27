# Native ring-boundary contact classifier (0x8C0CAB30)

Native port: `src/native/wall_flags.c` (`vf3_native_wall_flags`).
Authority: the generated body (fight_adapters_2.c; readable spec
`src/fight/wall_flags.c`).  The helpers 0x8C0CA6C6 (ring_probe), 0x8C0CAA9C
(range_flag), 0x8C0BF4B2 (wall_band), 0x8C0769C6 (count_leading) and
0x8C042C20 (div_s32) are native leaves.  The depth scan's NEAR_FN
(0x8C06E8A2) is **not** modelled - the type-1 path that reaches it fails
closed (returns 0), and the fixture keeps the type nibble off 1.

## Contract

- In: r4 = fighter record.  Two helpers refresh it, a 28-step loop walks the
  boundary table and sets one bit per step into one of three direction masks
  (+0x14E0 / +0x13D0 / +0x13C8), three count_leading passes turn the masks into
  the bytes-of-bits words (+0x14D4 / +0x13C4 / +0x13B4), and the contact normal
  (+0x13A8..+0x13B0) is derived.
- The FP arithmetic is FPSCR-rounded (bit 0 = toward zero); FR width is four.
  The prologue/epilogue save and restore r8..r14, fr13..fr15 and pr.

## Evidence

- `tests/wall_flags_native_replay.c` (`vf3nativewallflags`): 8 differential
  cases against the generated body through `vf3_matrix_family` (image loaded;
  the record, the 28-point boundary list and the two global blocks sit above
  it): type 0 (empty / mode 2 / state / wall), type 2, type 4, type 8, type 12.
  All match: r8..r15, pr, FR13..FR15, SR.T, the out-of-window counter and the
  record / global-block RAM.
- Mutation gate: `tests/wall_flags_native_mutations.json` (9 entries),
  **4/9 caught**.

## Known limitation (gate fixture gap)

The mask-setting arms of the 28-step loop need a captured state to exercise:
with synthetic boundary data the three masks stay zero, so the mutations that
change the mask store / filter / normal (`mask_store_offset`,
`mask_filter_and`, `normal_store_xy`, `speed_check`, `type_nibble_mask`) do not
change the output and are not caught.  The 8-case differential still proves the
port is byte-for-byte the generated body (it compares the whole record RAM,
masks included).  A captured oracle state would close the gate - the readable
port is whole-tick exercised, so a corpus exists upstream
(docs/re/artifact_gap.md).

## Harness lessons

- The type nibble is read from the global block 0x0C29B864 + 28; a value of 1
  reaches the unmodelled NEAR_FN path, so the fixture keeps it off 1.
- A mutation that makes the bit pattern 0x40000000 hangs count_leading (the
  shift walks to zero and never terminates) - it cannot be in the gate (same
  lesson as bit_alloc).