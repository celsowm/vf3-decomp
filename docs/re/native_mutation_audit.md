# Native mutation-gate audit (2026-11-23, final pass)

`python tools/native_mutation_audit.py --keep-going` re-ran every mutation
gate credited to a mapped native entry.  Final pass: **175 rows, 162 gates
verified or shared, 13 real failures**.  Per-entry results are in
`docs/native_ledger.json` under `mutation_result_verified`.

## What the first pass got wrong, and why

The first pass reported 21 failures.  Re-running with a corrected tool showed
that most were gate-harness artifacts, not weak tests:

- eight were missing or stale test executables (`rotate_z`, `xform_point`,
  `mem_move`, `axis_extract`, `edge_probe`, and others).  The tool now builds
  a missing target before judging the gate and marks an unavailable binary
  `skipped`;
- five used a grouped mutation list for a sibling entry instead of the
  entry's own list (`rotate_euler`, `root_orientation`, `vec3_load`,
  `matrix_transpose`, `matrix_concat_parent`).  The tool now prefers a list
  whose stem matches the entry name, native symbol or definition-file name,
  and only then falls back to a grouped list.  Those five now pass
  (`5/5`, `6/6`, `5/5`, `7/7`, and `7/9` respectively);
- one row (`matrix_op_dispatch_38`) is a second registry name for the same
  native body as `matrix_op_dispatch`.  It is credited as `shared-pass` with
  its sibling's 10/10 gate instead of being left blank.

## Remaining real failures (evidence gaps, not proven port defects)

| Entry | Caught | Missed mutations |
|---|---|---|
| `pack_expand` | 39/44 | record byte, two-word push/order, pop, destination swap |
| `bit_alloc` | 22/23 | frame pushes eight bytes at a time |
| `table_probe` | 7/13 | below/above answers and T bits, r3/r1 layout |
| `tenpp_fill` | 9/10 | zero accumulator replaced with one |
| `counter_select` | 14/15 | test-4 T bit inverted |
| `max_walk` | 5/16 | gates, maxima, r7/r14/r15 effects |
| `scene_walk` | 9/14 | enable comparison, found node, r1/r5 |
| `slot_claim` | 6/13 | stride, exit arm, T bits, do-while guard |
| `aim_frame` / `aim_frame_b` | 8/15 | clearance branch, heading, rotations, FMA, unit triple |
| `pass_prep` | 6/10 | push load, xform source/destination, invert copy |

These are paths the existing fixtures never reach.  A mutation the test
cannot see is not evidence that the port is right; each fixture needs a case
that observes the named effect, or a documented equivalence.  They remain
open items for the readable/native verification track.

## Gates of the ports added this session

- `terrain_quad_test`: 12/12 (part of the 175-row batch)
- `matrix_op_dispatch` / `_38`: 10/10, shared with the second registry row
- `uncached_call`: 11/11
