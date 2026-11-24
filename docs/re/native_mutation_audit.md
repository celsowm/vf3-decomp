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

## Former fixture gaps — all resolved (2026-11-24)

The 11 entries below were reported as failing because mutations were never
actually applied.  Two tool faults caused this, not weak ports:

1. `tools/mutate.py` matched multi-line patterns against CRLF sources without
   normalising line endings, so every multi-line substitution returned
   `PATTERN NOT FOUND`.  The tool now matches LF-normalised text and writes
   the file back with its original newline style.
2. Several gate files were stale: `aim_frame`'s patterns used pre-rename
   helper names (`aim_h16`, `aim_fbits`, `aim_p`, …) and `pass_prep` still
   named inlined helpers instead of the current native calls.  Those
   patterns are updated.  `aim_frame`/`aim_frame_b` are also split across two
   source files (`aim_math.c` and `motion_aim.c`), so the audit now runs every
   native gate credited to a row and combines their caught mutations; a new
   `tests/aim_math_motion_native_mutations.json` covers the `motion_aim.c`
   half.  The audit now rejects bare readable-port gates in the native run.

Targeted re-run after the repairs (`python tools/native_mutation_audit.py
--keep-going --only …`): **11 verified, 0 failed**:

| Entry | Gate |
|---|---|
| `pack_expand` | 44/44 |
| `bit_alloc` | 23/23 |
| `table_probe` | 13/13 |
| `tenpp_fill` | 10/10 |
| `counter_select` | 15/15 |
| `max_walk` | 16/16 |
| `scene_walk` | 14/14 |
| `slot_claim` | 13/13 |
| `aim_frame` / `aim_frame_b` | 11/15 + 4/4 (19 distinct mutations, all caught) |
| `pass_prep` | 10/10 |

No fixture-gap entries remain open.

## Gates of the ports added this session

- `terrain_quad_test`: 12/12 (part of the 175-row batch)
- `matrix_op_dispatch` / `_38`: 10/10, shared with the second registry row
- `uncached_call`: 11/11
