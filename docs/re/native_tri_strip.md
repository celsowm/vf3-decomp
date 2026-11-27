# Native triangle-strip walker (0x8C0568A0)

Native port: `src/native/tri_strip.c` (`vf3_native_tri_strip`).
Authority: the generated body (fight_adapters_2.c; readable spec
`src/fight/tri_strip.c`).  Uses the model: `a->call` (the vertex writers +
clipper), `a->device_write`/`a->device_read` (the store queue 0xE0000000 + QACR),
`a->bank[3]` (the final cursor address).

## Contract

- In: r4 = strip block, r13 = vertex table (16 bytes/vertex), r10 = z limit,
  r12 = store-queue cursor, bank[3] = the final cursor address.
- The state machine (STRIP_TOP/RESTART/HEAD/LATER/STRIP_END/NEXT_STRIP) walks
  the strips, culls back-facing/degenerate triangles (screen area <= 0) and
  emits the rest through the vertex writers (a->call).
- The prologue saves r14/pr; the epilogue pops them, writes the final cursor to
  [bank[3]], and syncs r8..r13.

## Evidence

- `tests/tri_strip_native_replay.c` (`vf3nativetristrip`): 1 differential case
  (a degenerate area-0 triangle, dropped before the writer) vs the generated
  body through `vf3_matrix_family`.  Matches: r8..r15, pr, the exit PC and the
  final cursor at [bank[3]].
- Mutation gate: `tests/tri_strip_native_mutations.json` (7 entries),
  **6/7 caught**.

## Known limitation (gate fixture gap)

The fixture uses a degenerate (area 0) triangle, which is dropped before the
vertex writer - the generated writer 0x8C0569A8 (275 blocks) is not reached.
The r14_advance mutation isn't observable (the area is 0 regardless).  A
non-degenerate strip would exercise the writer (and close r14_advance) but needs
the writer's full data/device contract.

## Harness lessons

- The block layout: +4 = the strip count (r11), +6 = the first strip's count,
  +8/+14/+20 = the three vertex indices.
- The native uses local r8..r13 for the walk; they must be synced to a->r[] at
  the end (the generated keeps them in the register file).
- The store queue (0xE0000000) writes go to a->device_write; the QACR
  (0xFF000038/3C) reads go to a->device_read.