# Native terrain-quad point test (0x8C068FE4)

`src/native/terrain_quad_test.c` (`vf3_native_terrain_quad_test`) is a
source-level C port of the readable entry
`vf3_terrain_quad_test_entry` (`src/fight/terrain_quad_test.c`).  It is the
native counterpart of the duplicate-address row `terrain_quad_test` at
`0x0c068fe4`, whose first registry row `quad_node` owns the address in the
dispatcher.

## Contract

- r4 is the quad record.  Its word at +0 has bit 0 = "ignore this quad"
  (answer 1); its word at +4 is the shape record's offset from the vertex
  base.  The base is a **double** indirection: the pool slot at
  `0x0C069118` holds the address of a word that holds the base
  (`0x0C113A0C` in the image).
- FR4/FR5 carry the point (x, z).  The shape record's word at +0 bit 0 says
  single-sided; its float at +24 is zero for a degenerate quad (answer 0);
  its four words at +4/+8/+12/+16 are offsets to the vertices A/B/C/D, whose
  x and z sit 8 bytes apart.
- The five edges A-B, B-C, C-A, C-D, D-A are passed to the already-native
  0x8C068F92 winding leaf with the guest's FR setup.  The answer is 2 when
  triangle A-B-C has the point on exactly one side pair and, for a
  double-sided shape, 4 when the combined A-B-C/C-D-A test does.  Otherwise
  it is 0.
- The frame is the guest's: six registers (r14..r9), FR15 and FR14 as guest
  bit patterns, and pr are stored below the entry sp; the single-sided flag
  occupies the word at the frame base.  The FR store width follows
  `FPSCR` bit 20 (4 bytes in single, 8 in double).  r14..r9, FR14/FR15 and
  pr are restored; r15 returns to the entry value; r0 is the answer.
- The registry declares only `B(0)` as an output.  The generated module's
  inlined 0x8C068F92 body leaves scratch in r2..r6 and FR4..FR9 that the
  native winding leaf does not reproduce, so those scratch values are
  explicitly outside the compared contract.  SR's T bit is compared against
  the generated translation; the readable port does not model the transient
  comparisons.

## Evidence

`tests/terrain_quad_test_native_replay.c` (`vf3nativeterrainquad`) seeds one
RAM fixture (pool, base word, quad, shape, vertices, stack) and runs three
copies: the readable port with the readable family override, the retained
generated translation through the default router, and the native port.
Nine synthetic cases cover an ignored quad, a degenerate shape, single- and
double-sided hits, the second triangle, the no-side and on-edge arms,
fractional coordinates and a negative point.  Compared: r0, r9..r14, r15,
pr, SR.T and every byte of the 2 MiB RAM window.  **9/9 cases pass.**

`tests/terrain_quad_test_native_mutations.json` changes twelve observable
decisions or effects (bit-0 gate, initial T, degenerate test, one-side
parity, single-sided gate, the w3/cda mixes, both answer constants, the FR
stack slot, the r14 restore and the frame word).  The gate run
`python tools/mutate.py --port src/native/terrain_quad_test.c --exe
build/vf3nativeterrainquad.exe --mutations
tests/terrain_quad_test_native_mutations.json --target
vf3nativeterrainquad --keep-going` catches **12/12**.

## Limitations

The evidence is differential against the readable port and the retained
generated translation; no captured oracle corpus for this entry was used.
The double-precision FR-store width is carried for fidelity but is not
exercised by a case (the fixtures use `FPSCR = 0x00040001`).  The native
port is compiled into `vf3nativeview` but has no runtime call site yet;
integration is a separate milestone.
