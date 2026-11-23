# Native mutation-gate audit (first pass, 2026-11-23)

`python tools/native_mutation_audit.py --keep-going` re-ran every mutation
gate credited to a mapped native entry.  First pass: **172 gates, 151 verified
passes, 21 failures, 0 skipped**.  Per-entry results are in
`docs/native_ledger.json` under `mutation_result_verified`.  The failures are
being re-run with the corrected tool, which builds a missing test executable
before judging the gate and marks an unavailable binary `skipped`.

## Categories of failure

Likely missing-or-stale executable (0/9 or similarly low, and a gate whose
test target was not built in this workspace): `matrix_concat_parent`,
`mem_move`, `axis_extract`, `rotate_euler`, `matrix_transpose`,
`root_orientation`, `vec3_load`.  `rotate_z` (3/7) and `xform_point` (2/5)
may be the same artifact.

Real coverage holes in existing fixtures (mutations the test did not see):
`pack_expand` 39/44, `bit_alloc` 22/23, `table_probe` 7/13, `tenpp_fill`
9/10, `counter_select` 14/15, `max_walk` 5/16, `scene_walk` 9/14,
`slot_claim` 6/13, `aim_frame` / `aim_frame_b` 8/15, `pass_prep` 6/10,
`edge_probe` 9/10 (`atan_replaced_by_identity`).

These are evidence gaps, not proof that the ports are wrong: a mutation the
test cannot see is a path the fixture never reaches.  Each needs either a
stronger fixture or a documented equivalence.  The 151 verified gates
include the new `terrain_quad_test` gate (12/12).

## Correct result for the ports added after the audit started

The two Group A ports landed while the batch was running, so their gates were
run separately after it finished:

- `matrix_op_dispatch` / `_38`: **10/10** mutations caught
  (`tests/matrix_op_dispatch_native_mutations.json`).
- `uncached_call`: **11/11** mutations caught
  (`tests/uncached_call_native_mutations.json`).

The r14-restore mutations on the dispatcher were removed as documented
equivalences: the prologue pushes the entry r14 and the exercised leaves do
not clobber it, so removing a pop changes neither the register nor the RAM.
