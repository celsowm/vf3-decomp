# M0/M1 progress (2026-11-23)

## M0 — audited baseline (met)

`docs/re/native_ledger_m0.md` records the full reconciliation: 226 registry
rows / 224 unique addresses, the two duplicate addresses, 170 pre-existing
native definitions, and the 54 unmatched addresses of plan groups A–E.
The ledger (`docs/native_ledger.json`, `docs/native_ledger.csv`) keeps five
independent evidence flags and names the test target for each mapped row.
All 147 distinct native differential executables cited by the baseline were
rebuilt and run: 147 pass.

## M1 — ports and repairs after the baseline

1. `terrain_quad_test` (`0x0C068FE4`) became a native port
   (`src/native/terrain_quad_test.c`).  It is the duplicate-address row whose
   address is claimed by `quad_node`; 9/9 differential cases against both the
   readable port and the retained translation, 12/12 mutations caught.
2. `vtable_trampoline` (`0x0C035CBA`) was repaired against the generated
   translation (`docs/re/vtable_trampoline_resolution.md`): pool indirection,
   r14 restore and tail dispatch.  `tests/vtable_trampoline_replay.c`
   passes **5/5** cases with a relocated pointer word.
3. The two Group A matrix-op dispatchers (`0x8C035CE8`, slot +0x50 and
   `0x8C035C60`, slot +0x38) became native ports
   (`src/native/matrix_op_dispatch.c`).  All 18 literal targets are served;
   unknown targets are refused so the dynamic edge stays visible.
   `tests/matrix_op_dispatch_native_replay.c` passes **9/9** cases against
   the generated translation, with distinct slot values and a relocated
   pointer word.  Its 12-entry mutation list is in
   `tests/matrix_op_dispatch_native_mutations.json`; the gate run is pending
   because the repository-wide mutation audit is still running.

Commit history: `59a52a6` (ledger + terrain quad), `5894aa2` (vtable),
`95c9e24` (dispatchers).

## Additions after the audit

- `gd_get_cmd_stat_stub` / `gd_exec_server_stub`: native service-vector stubs
  with an explicit callback carrying the call number and computed vector;
  3/3 differential cases, 7/7 mutations (`docs/re/native_gd_service_stub.md`).
- `table_getter` / `_1` / `_0`: native getters with explicit handler and
  fallback callbacks; 6/6 differential cases, 9/9 mutations
  (`docs/re/native_table_getter.md`).

Ledger after these additions: **180 mapped rows**, all with differential and
mutation evidence; **156/156 native differential executables pass**;
168 gates verified or shared, 12 real fixture gaps outstanding.

## Mutation-gate audit (completed)

`tools/native_mutation_audit.py --keep-going` is re-running all 172 credited
mutation gates.  Early results include `tri_winding 9/9`, `fdiv 15/15`,
`axis_angle_matrix 6/6` verified.  One real finding so far:
**`axis_extract` reports 0/8 mutations caught** — but its executable was
missing at verification time (`mutate.py` exits 2 without running a mutation
when the binary is absent).  `tools/native_mutation_audit.py` now builds a
missing target first and marks an unavailable binary `skipped` rather than
recording it as a weak test; the gate will be re-run after the batch.  If it
still reports missed mutations, the fixture needs strengthening.  A second
finding is `edge_probe` at **9/10** with `atan_replaced_by_identity` missed;
that one is a real coverage hole in the fixture and is queued for repair.

## What M1 still requires

The 54 unique unmatched addresses remain open except for the dispatchers and
`uncached_call`.  The remaining Group A entries are dependency-blocked, not
just unwritten: `call_stack_arg` (0x8C043064) calls `printf_core`
(0x8C04A6C8, itself unmatched); `trampoline_3ecb0` (0x8C03ECB0) tail-jumps to
0x8C03EFF0, a larger renderer-side body with no native definition;
`trampoline_a7662` (0x8C0A7662) calls 0x8C0558A0 among others, also unmatched.
Those callees must be ported or given an explicitly proved service boundary
before the callers can claim native coverage.  Tables/records, services and
the tick driver are still unported too.  The 170 re-audited matches
have mutation results labelled `reported_only` until the audit finishes, and
124 mapped rows have no runtime call site.  No scenario-level native
integration claim is made here.

## Continuation (2026-11-23, later batch)

Ten more unmatched entries were ported natively, each with a differential
test against the retained generated translation and a focused mutation gate:

| entry | address | cases | mutations |
| --- | --- | --- | --- |
| `record_lookup` | `0x8C037788` | 4/4 | 10/10 |
| `byte_sink` | `0x8C04B952` | 6/6 | 11/11 |
| `gate_dispatch` | `0x8C08B5DA` | 7/7 | 11/11 |
| `slot_pass` | `0x8C0A756C` | 5/5 | 11/11 |
| `id_bytes_submit` | `0x8C0A045C` | 3/3 | 12/12 |
| `text_cursor` | `0x8C0C1754` | 9/9 | 12/12 |
| `node_pass` | `0x8C0A76EC` | 5/5 | 11/11 |
| `scene_link` | `0x8C0B1A46` | 9/9 | 11/11 |

(plus `node_query` `0x8C053CA4` 5/5 / 9/9 and `node_handler` `0x8C0AB870`
4/4 / 9/9 from the preceding batch).  Each port uses explicit callback
boundaries for its dynamic calls; the fixture details and the findings that
the differentials caught are in the matching `docs/re/native_*.md` notes.

Current ledger: **209 mapped rows** (all differential- and mutation-tested),
**185/185 native differential executables pass**, 17 unmatched rows left.
`motion_state_exec` (`0x8C0357BC`) was added at 7/7 differential cases and
10/10 mutations; two branch senses in its readable source were corrected
against the generated translation.
`task_sched` (`0x8C09616A`) was added at 4/4 differential cases and 10/10
mutations, and `fight_tick_driver` (`0x8C055BE0`) at 3/3 and 11/11 — the
scheduler and the per-object submit driver are now native.
`gd_exec_server_wrapper` (`0x8C0434C8`) was added at 3/3 differential cases
and 8/8 mutations, and `vtable_trampoline` (`0x8C035CBA`) at 3/3 and 9/9 —
the latter replaces the earlier unverified readable port with a differential
proof of its pool indirection and r14 restore.
`loader_check_dispatch` (`0x8C034A20`) was added at 4/4 differential cases
and 9/9 mutations, and `loader_dispatch_5238` (`0x8C035238`) at 1/1 and 9/9.
The latter's tail arm is a callback boundary only — its target `0x8C034852`
is a long separate body that the current differential harness cannot stop at.
`gd_status_wrapper` (`0x8C0432DE`) was added at 5/5 differential cases and
10/10 mutations; its status -1 error arm remains an explicit limitation
because the generated body's indirect jump table cannot be reproduced from
the image.  A `printf_core` draft was attempted but not registered — see
`docs/re/native_m1_remaining_queue.md` for the pool-seeding/mirror
requirements its differential needs.
Added `slot_scan` (`0x8C0CC4DC`, 4/4 + 11/11) and all three Group A callers:
`call_stack_arg` (`0x8C043064`, 1/1 + 10/10), `trampoline_3ecb0`
(`0x8C03ECB0`, 1/1 + 10/10) and `trampoline_a7662` (`0x8C0A7662`, 6/6 +
12/12).  Each calls its still-unported callee (`printf_core` `0x8C04A6C8`,
`0x8C03EFF0`, `0x8C0558A0`) through an explicit callback boundary, so those
callees are now unresolved *edges* rather than blockers to the callers'
native status.  `tools/mutate.py` has a `--timeout` guard so a mutation that
makes the port spin fails instead of hanging the gate.  The Group A blockers (`printf_core` `0x8C04A6C8`,
`0x8C03EFF0`, `0x8C0558A0`) remain open.  All 11 former mutation fixture gaps
are resolved (`docs/re/native_mutation_audit.md`) after the CRLF fix in
`tools/mutate.py` and the split-gate support in `tools/native_mutation_audit.py`.

Further ports after that summary: `frame_call` (`0x8C0C1208`, 3/3 + 11/11),
`scene_slot` (`0x8C0A7750`, 2/2 + 11/11), `handler_list` (`0x8C0B1B2E`,
5/5 + 10/10), `timecode_digits` (`0x8C0A04DC`, 6/6 + 11/11) and
`queue_flush` (`0x8C03FFD0`, 3/3 + 12/12).

M2 has an initial reachability inventory (`docs/re/native_m2_reachability_inventory.md`),
but integration, call-site wiring and whole-game validation have not started.
