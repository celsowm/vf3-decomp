# Native polygon clip walk (0x8C0488E0)

Native port: `src/native/poly_clip_walk.c` (`vf3_native_poly_clip_walk`).
Readable spec: `src/fight/poly_clip_walk.c`.
Reference for the differential: the generated walker and helper translations
run through `vf3_matrix_family`.
Replay: `tests/poly_clip_walk_native_replay.c` (`vf3nativepolyclipwalk`).
Gate: `tests/poly_clip_walk_native_mutations.json` (9 mutations).

## What the port does

A label-for-label state machine of the readable walk.  It reads a strip body
(a count word, then 8- or 32-byte vertex records), classifies each vertex
through the native-called helpers (LIGHT 0x8C048B00, RING 0x8C048C20, EMIT_SQ
0x8C048BE0, EMIT_A/EMIT_B 0x8C048C40/0x8C048C80, CLIP 0x8C048CC0), shifts the
answers into r9, and dispatches on `r9 & 7` through the case table.  The
helpers are guest calls through `a->call`; the T bit crosses every call and is
carried in SR bit 0.

## Gate result

The replay compares 4,000 random fixtures over the image.

- **Completed reference.** All 2,008 completed fixtures match the return
  value, r0..r15, PR, T and every RAM byte.
- **Reference budget exhausted.** The other 1,992 fixtures all show an
  unsigned `r3` count wrap. The per-case audit below records where the wrap
  and classifier cursor crossings occur.
- For all 1,992 budget-hit fixtures, a second replay stops both walks at the
  last walker-helper entry observed before the reference ran out of budget.
  Call target, return address, general registers, SR, FR, XF, FPSCR and FPUL
  match at every compared boundary. Every RAM byte matches at the stop.
  This covers 956,392 helper boundaries, up to 526 per fixture. It includes
  every diagnosed count wrap and seeded-body crossing. Each comparison ends
  at that helper entry and leaves later execution unverified.
- **Reference reads outside its window.**  None in the current fixture.

The replay prints the three counts.  The "all match" line refers to the 2,008
compared cases, not to 4,000.

## Reference timeout audit

```text
build/vf3nativepolyclipwalk.exe --audit extract/analysis/poly_clip_timeout_audit.csv
python tools/poly_clip_timeout_summary.py extract/analysis/poly_clip_timeout_audit.csv
```

The CSV includes the original RNG seed, budget-hit PC and helper state at
each milestone. It has one row per budget hit. The `matched_boundaries`
column records how many native helper entries matched and is set to zero
when the case fails.

- All 1,992 cases start with a count of 1 (968 cases) or 2 (1,024 cases).
  The first observed wrap reaches `0xffffffff` by helper call 13, across
  nine return sites. In 398 cases the count goes from 1 to `0xffffffff`
  before return site `0x0c048922`, following the two entry-path decrements.
- The count wrap is the first of the tracked wrap and seeded-span events in
  1,722 cases. The classifier leaves the seeded span first in 270 cases.
  In total, 614 classifier cursors leave the seeded span during the run.
  The wider replay RAM window still accepts these addresses.
- In 1,914 cases the classifier reaches or exceeds the nominal record end
  computed from the initial count and size bits. This end describes the
  synthetic input layout. It does not constrain guest reads.
- No helper boundary repeats the same target, return PC, count, cursor and
  T within the budget. An exact machine-state recurrence at these boundaries
  would require those fields to repeat. The audit therefore establishes
  no equivalent periodic loops.

## Fixture notes

- Body words are signed 32-bit values in [-127, 127], one in eight zero.
  Small words keep the classifier's indirect vertex offsets within the
  broad replay RAM window. Zeros exercise the trailer's `> 0` boundary.
- The reference's step budget is 20,000 per case.  A walk of up to four
  vertices is a few hundred steps, so the budget is never the limit for a
  terminating walk.  A larger budget does not turn the non-terminating cases
  into terminating ones (checked at 200,000).

## Directed strip suite

```text
build/vf3nativepolyclipwalk.exe --directed
python tools/poly_clip_directed_oracle.py --out extract/analysis/poly_clip_directed_seal
```

The suite enumerates the 256 near-plane patterns for eight vertices with four
layouts. The layouts use indirect records, inline records, alternating
record widths, and two alternating-width strips joined by a `0x80`
trailer. The classifier reads structured vertex data through the original
helpers. Each call to LIGHT must land on a declared record start, and each
walk must return at the final trailer. Inline records carry bit 0 in both
their first and last words, which lets the walk step in either direction.

All 1,024 runs complete and match their helper trace, final general and
floating-point registers, return address, status and RAM. The suite requires
all six mixed slots, both case-6 parities, both record widths and 256
second-strip starts. Slots 0 and 7 represent uniform classifications.
The initial uniform runs either end or reach a classification transition.
Cases 1, 2, 5 and 6 retain two differing classifications before the next
dispatch, and cases 3 and 4 resume the uniform-run scans. Thus the normal
path reaches the mixed slots 1 through 6.

The campaign exports six mixed-width chained fixtures from the same C
generator and records them with Flycast. It checks the opcode map for all
six mixed slots and both parities, then compares the generated and native
walks separately against the recorded register files, captured RAM and
device tape. All six probes matched both implementations. Use
`--replay-only` with the same output directory to verify an existing capture.

## Mutation gate

9 mutations, all caught (`tests/poly_clip_walk_native_mutations.json`):
record step 24 -> 16 (back and forward), chain bit inverted, flags `|=` ->
`&= ~`, the clip call swapped for the emit, the trailer `> 0` -> `>= 0`, the
ring index, the case mask 7 -> 3, and case 4 routed to case 5.
With the expanded trace, the forward record-step mutation diverges at helper
boundary 28 in case 6. The inverted chain-bit mutation hits the test timeout.

The directed gate also mutates the chain transfer to discard the second
strip and forces the wrong case-6 parity branch. These are separate from
the original nine mutations and run against `--directed`. Both were caught
by helper-trace differences, at boundary 16 in fixture 768 and boundary 17
in fixture 6, respectively.

Run all current polygon-walk checks with:

```text
python tools/poly_clip_gate.py
```

This builds the replay executables and runs the original 4,000 fixtures,
checks every budget-hit row for a diagnosed wrap and a matching final
helper boundary, checks the directed suite, verifies the six Flycast
specimens, and runs both directed mutations. The default output directory
is `extract/analysis/poly_clip_gate`. Use `--replay-only` to require an
existing capture there, or `--out` to choose a separate campaign directory.

## Open

- The 1,992 budget-hit synthetic fixtures have a comparison through the last
  common helper entry within the reference budget. Their later execution
  remains unverified.
- The recursion guard in the replay's `native_call` has been removed.

## Real-data capture

The retained state at
`extract/analysis/front_to_fight_capture_20261107_v1/data/vf3_7.state` reaches
this entry. Capture it with the walk's own RTS boundary (SP is still four bytes
below the entry SP before the return delay slot):

```text
python tools/tick_capture.py 0x8c0488e0 --state extract/analysis/front_to_fight_capture_20261107_v1/data/vf3_7.state --frames 240 --pairs 4 --name clip_real_boundary --exitpc 0x8c04894a --exitsp -4 --timeout 600
build/vf3nativepolyclipreal.exe extract/analysis/golden_clip_real_boundary_vf3_7.bin
```

Two complete entry/exit pairs match: the generated walk matches the recorded
exit's general registers, T, return and all RAM, and the native walk matches
the generated walk's general registers, T, return and all RAM. One trailing
entry lacks an exit and is counted separately. The 1,992 nonterminating
synthetic paths are compared through the last helper entry observed within the
reference budget. The capture is in gitignored analysis
storage, and the retained state and emulator are needed to reproduce it.
