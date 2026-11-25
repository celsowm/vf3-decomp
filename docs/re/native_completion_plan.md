# Native completion plan

Baseline: 2026-11-23, commit `8519b15`. This is a working plan, not a
claim that the work below is already implemented or verified.

## 1. Scope and completion criteria

`python tools/native_coverage_inventory.py` finds 170 matching native
definitions among 224 unique entries in `src/fight/readable.c`. It identifies
definitions compiled into `vf3nativeview` by name and a small set of reviewed
aliases. The remaining 54 are **unmatched**, not necessarily all absent. A
match proves neither behavioral equivalence nor use by the game loop.

Track three separate outcomes:

1. **Registry implementation complete**: all 224 entries have an explicitly
   reviewed mapping to a native implementation, with a documented contract
   and differential evidence. A symbol or alias alone does not qualify.
2. **Registry integrated**: the native runtime reaches those implementations
   in the relevant scenarios, with their dependencies connected and validated.
   Entries that cannot naturally occur in a scenario need another applicable
   scenario or a documented limitation; a synthetic call is not evidence of
   runtime reachability.
3. **Complete native game**: establish a separately measured whole-game scope,
   replace or explicitly account for every reachable adapter and service, and
   validate the real boot, menus, fights, transitions, audio and persistence.
   Completing the 224-entry registry is an intermediate milestone, not proof
   of this outcome. The body-range ledger is also a different metric.

Do not freeze 224 as a whole-game denominator. Build a reachability inventory
from actual scenarios and static/resolved call edges, include roots, indirect
targets, callbacks, tail transfers, services and dynamically loaded code, and
report unresolved edges separately. A finite set of traces cannot prove that
all possible paths or inputs have been observed.

## 2. Establish evidence before adding ports

1. Record the branch revision, build configuration, available image, disc,
   reference emulator, captures and test commands. Preserve existing local
   changes and capture artifacts. Confirm the identity image and reference
   state rather than assuming an old log is a boot.
2. Create a machine-readable native ledger keyed by guest entry address. For
   every registry entry record: name, source and symbol, alias rationale,
   observable contract, direct and indirect dependencies, test target, cases,
   mutation list and result, capture provenance, runtime call site, scenario,
   limitations and status. Suggested independent status fields: mapped,
   differential-tested, mutation-tested, capture-tested and integrated.
3. Audit all 170 existing matches, not just the 54 unmatched. Check that the
   definition implements the whole registered entry and is compiled in the
   intended configuration. Review aliases against the entry's complete
   contract and test; do not add aliases merely to improve the count.
4. For each unmatched entry inspect its readable source, retained translation,
   disassembly, callers, callees, tests and available capsules. Distinguish
   already-equivalent functions, partial helpers, stubs, genuinely missing
   functions and uncertain behavior. Preserve that assessment in the ledger.
5. Improve the inventory to cross-check ledger rows, symbols, build membership
   and test targets, and report each evidence level independently. Fail on
   duplicate addresses, stale mappings and missing tests. A count of mapped
   definitions must remain separate from a count of verified runtime behavior.

The initial mapping audit may reduce the 54 without any new implementation;
any such reduction must cite evidence. It may also uncover existing matches
that do not satisfy the stronger completion criteria.

## 3. Shared implementation and proof rules

For each entry, first describe inputs, outputs, touched memory, preserved and
clobbered registers, SR/T, FR/XF, FPUL, FPSCR, stack and return behavior, and
external effects. Treat the readable C as an aid, not automatically as the
oracle: compare its behavior to the retained generated translation and, where
available, original capture. Resolve disagreements before relying on it.

Use the existing native context and memory helpers where they accurately model
the contract. Make dependencies explicit: native callbacks or service interfaces
must carry the state and ordering actually observed; avoid hiding a generated
adapter behind a function counted as native. Keep guest address mirrors,
continuation addresses and tail transfers when observable. For floating point,
test the supported FPSCR modes, rounding, signed zero, exceptional values and
matrix/register effects as applicable. Any tolerance must be justified and
cannot mask an incorrect branch, memory write or NaN mismatch.

Every new or materially changed port should have:

- Differential cases against the retained translation, including both normal
  and boundary paths, full relevant state and RAM, call ordering and external
  effects. Exercise direct calls and the actual integration path separately.
- Captured oracle cases when available, including sidecars for devices and GD
  state. Label synthetic differential-only evidence honestly. Seek natural
  captures or valid recaptures when a corpus is absent or incomplete; never
  count a missing RAM shadow or device tape as a successful comparison.
- A focused mutation list that changes observable decisions or effects, and
  `tools/mutate.py --target <target>` to verify the test detects each change.
  Investigate surviving mutations; document equivalent or unreachable ones
  instead of silently counting them as caught.
- A small RE note stating the contract, call graph, cases, comparison rules,
  mutation results and remaining uncertainty. Register the test in the build
  and the repository's verification flow as appropriate.

Test implementations in dependency order. Use controlled callback doubles to
cover a caller's dispatch contract, then replace them with real dependencies in
integration tests. A double by itself cannot prove the whole call tree.

## 4. Remaining registry work, in dependency order

Addresses below identify the exact 54 unmatched entries at the baseline. Group
names indicate a proposed work order, not a claim that dependencies are already
fully mapped. Recompute the inventory before each batch.

### A. Call and dispatch infrastructure — 7 entries

| Entry | Address | Work and distinguishing checks |
|---|---|---|
| `uncached_call` | `0x0c011984` | Model uncached alias and return normalization; test all relevant mirrors, offset, T bit and callback continuation. See `docs/re/uncached_call.md`. |
| `call_stack_arg` | `0x0c043064` | Trace stack arguments, saved registers and continuation; exercise target and stack variants. |
| `trampoline_3ecb0` | `0x0c03ecb0` | Identify target selection and complete call/return state; test multiple targets and failure handling. |
| `trampoline_a7662` | `0x0c0a7662` | Establish its distinct target and continuation rules; test callback order and state. |
| `vtable_trampoline` | `0x0c035cba` | First resolve the reported disagreement with the translation; do not treat its current readable implementation as trusted evidence. Capture or reconstruct all dispatch paths. |
| `matrix_op_dispatch_38` | `0x0c035c60` | Verify node field +0x38, dispatch targets, null/error behavior and register effects. |
| `matrix_op_dispatch` | `0x0c035ce8` | Verify its node/global lookup and target selection separately from the +0x38 variant. |

Deliverable: an explicit dynamic-call boundary with target and continuation
tests. Unknown targets remain visible as unresolved edges; do not convert an
unresolved callback into an assumed successful no-op.

### B. Tables, records and nodes — 13 entries

| Entry | Address | Work and distinguishing checks |
|---|---|---|
| `table_getter` | `0x0c044068` | Test the handler's three frame words, lookup and mirror-aware continuation. |
| `table_getter_1` | `0x0c04409c` | Test the one-word variant and its own continuation. |
| `table_getter_0` | `0x0c0440c8` | Test the zero-word variant, target selection and alias. |
| `record_match` | `0x0c03772a` | Cover every predicate outcome, fields read and T flag. |
| `record_lookup` | `0x0c037788` | Integrate predicate and getter; cover first/last/missing matches and callbacks. |
| `record_state_walk` | `0x0c03550c` | Cover empty, single and multiple nodes, cursor progression and callback effects. |
| `record_select` | `0x0c08b5ac` | Establish selection and sentinel behavior; test every observed branch. |
| `record_sweep` | `0x0c0927e6` | Trace iteration bounds, mutations and callbacks; exercise empty and termination paths. |
| `node_query` | `0x0c053ca4` | Compare both handler calls, their order and combined result. |
| `node_handler` | `0x0c0ab870` | Reproduce the object's frame layout and callback contract. |
| `node_pass` | `0x0c0a76ec` | Map the traversal and handlers; cover multiple nodes and early exit. |
| `slot_scan` | `0x0c0cc4dc` | Check slot bounds, free/occupied cases and return value. |
| `ring_probe` | `0x0c0ca6c6` | Check wraparound, full/empty or sentinel conditions inferred from the body. |

Start with getter and predicate leaves, then integrate lookup and walks. Test
actual table layouts and relocated fixture addresses so hard-coded addresses
or a coincidental first element do not make the tests pass.

### C. State, motion and scene — 14 entries

| Entry | Address | Work and distinguishing checks |
|---|---|---|
| `state_rotate` | `0x0c06dec6` | Compare angle, vector normalization, zero-length and FP state under both recorded FPSCR modes. |
| `state_resolve` | `0x0c08e68c` | Cover both fighters, record combinations and output structure. |
| `anim_channels` | `0x0c09d670` | Map channel formats, counts, interpolation and output; cover bounds and empty channels. |
| `bone_pose` | `0x0c091438` | Connect transforms and blending; verify matrix stack, register and memory effects. |
| `joint_chain` | `0x0c091c20` | Cover hierarchy depth, parent transforms and termination. |
| `motion_state_exec` | `0x0c0357bc` | Inventory state handlers and indirect targets; exercise transitions and side effects. |
| `steer_flags` | `0x0c0c6770` | Check flag combinations and thresholds using evidence from the body. |
| `wall_flags` | `0x0c0cab30` | Cover boundary/inside/outside cases and transitions. |
| `fighter_refresh` | `0x0c0b1550` | Verify ordered updates and interactions with fighter state. |
| `scene_slot` | `0x0c0a7750` | Trace slot selection, invalid/sentinel cases and writes. |
| `slot_pass` | `0x0c0a756c` | Verify iteration and callbacks on empty and populated slots. |
| `scene_link` | `0x0c0b1a46` | Test link/unlink or traversal semantics established by disassembly. |
| `handler_list` | `0x0c0b1b2e` | Test handler order, mutation during traversal if supported, and termination. |
| `gate_dispatch` | `0x0c08b5da` | Map gates and targets; test every reachable decision and continuation. |

Build a layered integration fixture: animation channels -> pose -> joints,
and state/scene handlers -> fighter update. Compare intermediate state to
localize errors before testing whole ticks. The exact order depends on the
call graph recovered in section 2.

### D. Rendering, formatting and output — 11 entries

| Entry | Address | Work and distinguishing checks |
|---|---|---|
| `byte_sink` | `0x0c04b952` | Verify byte order, cursor advancement, bounds and sink callbacks. |
| `printf_core` | `0x0c04a6c8` | Derive supported formats, width, sign, termination and sink behavior from the guest; do not assume host `printf` is equivalent. |
| `timecode_digits` | `0x0c0a04dc` | Test digit boundaries and exact writes. |
| `text_cursor` | `0x0c0c1754` | Verify cursor update, control characters and bounds as supported by the guest. |
| `glyph_quad` | `0x0c0c13c4` | Verify glyph positioning, UVs, colors and emitted commands, including empty or clipped cases. |
| `id_bytes_submit` | `0x0c0a045c` | Check byte layout, ordering and sink calls. |
| `queue_flush` | `0x0c03ffd0` | Cover empty and populated queue, flush order and post-flush state. |
| `submit_object` | `0x0c055646` | Compare object interpretation, command order and renderer side effects. |
| `poly_clip_walk` | `0x0c0488e0` | Cover fully inside/outside, crossings, winding and degenerate cases. |
| `display_list` | `0x0c048260` | Trace list termination, command dispatch and output order. |
| `tri_strip` | `0x0c0568a0` | Cover strip length, winding changes, degenerate vertices and output commands. |

Compare the command stream and guest-visible state before comparing rendered
pixels. Then use deterministic scenes to compare frames; record resolution,
timing and pixel metric. A visual match alone does not prove command or state
equivalence.

### E. Service, loader and scheduling — 9 entries

| Entry | Address | Work and distinguishing checks |
|---|---|---|
| `gd_get_cmd_stat_stub` | `0x0c0430a0` | Identify the actual service boundary and test request state and returned status. |
| `gd_exec_server_stub` | `0x0c0430b4` | Test state progression, call count and timing against the service model. |
| `gd_exec_server_wrapper` | `0x0c0434c8` | Test wrapper arguments, status and RAM effects. |
| `gd_status_wrapper` | `0x0c0432de` | Test status branches and caller-visible results. |
| `loader_check_dispatch` | `0x0c034a20` | Map loader predicates, targets and service interactions. |
| `loader_dispatch_5238` | `0x0c035238` | Trace dispatch, errors, tail transfers and loader state. |
| `frame_call` | `0x0c0c1208` | Verify frame callback order, continuation and state. |
| `task_sched` | `0x0c09616a` | Reproduce scheduler ordering, state changes and calls; compare complete ticks. |
| `fight_tick_driver` | `0x0c055be0` | Trace top-level fight calls, transition behavior and time-dependent state. |

Reuse the existing GD service only after confirming the native entry's contract
and integration. Request counters, transferred byte counts and device state
are external state, not constants to infer from the guest. When old corpora
lack drive state, report that limitation and seek a valid natural capture or a
separately validated observer; do not fabricate state or credit a replay with
missing sidecars. Device reads and writes require ordered evidence and a model
of side effects. Synthetic probes that cannot restore device state must not be
treated as equivalent to natural execution.

Complete scheduler and fight-driver integration after their required native
callees are available. Run the existing 13 captured fight-state ticks and
compare full state and RAM to their reference, then add independent scenes
and transitions. Count unresolved dynamic calls and adapter fallbacks.

The groups total 7 + 13 + 14 + 11 + 9 = 54. Each group can be split into
smaller reviewed batches; no batch is complete solely because it compiles.

## 5. Integrate the native runtime

1. Document the current execution entry points, native call graph, service
   interfaces and every path that can fall back to generated code. Instrument
   calls by guest address and native symbol, including indirect and tail calls.
2. Add each completed port at its real call site. Verify calling convention,
   memory mapping, ownership and service lifetime; do not count a function
   merely because it is linked. Keep fallback tracking enabled until the
   corresponding path is proved native.
3. Run component integration scenarios, then compare whole-tick captures.
   Report failures, missing sidecars, unsupported inputs and unresolved calls
   explicitly. Exercise native and existing reference paths from the same
   initial state and compare state, RAM and external events.
4. Produce a coverage report per scenario: entries executed, native versus
   generated call counts, unresolved addresses, device operations and
   correctness result. Distinguish code that is linked, reached and verified.
5. Expand scenarios from fight states to boot, title, menus, character select,
   each stage transition, victory and return. Exercise input, sound and VMU
   operations with reproducible fixtures. Record disc, state, input script,
   timestamps or frame counts, emulator version and configuration.

## 6. Beyond the registry: complete native game

1. Inventory all code reachable from actual boot and gameplay roots, including
   dynamically loaded modules and every resolved indirect target. Combine
   static discovery with natural traces; flag unknown indirect targets and
   unobserved states rather than treating them as absent. Classify each body
   as native, adapter, SDK/service, unreachable with evidence, or unresolved.
2. Build a dependency graph, prioritize systems needed for boot-to-fight,
   and port in layers: platform services and loading; scheduler and scene
   control; menus and input; fight and animation; rendering; audio and VMU;
   remaining gameplay, error and recovery paths. Re-evaluate after each batch.
3. Replace reachable generated adapter paths with native code, or record an
   explicit scope decision if the goal changes. Distinguish a native service
   model from executing original ARM7/SH-4 instructions; validate service
   state transitions and external effects under realistic timing.
4. Establish a fresh-boot reference without automatically loaded savestates.
   Capture a reproducible title -> character select -> fight -> result -> menu
   run, with scripted inputs, disc reads, device events, audio and VMU state.
   Compare each transition and meaningful state, not just a final screenshot.
5. Expand to all characters, stages, game modes, settings, input combinations,
   save/load outcomes and relevant error paths. Use a coverage matrix and
   explicit test selection; finite testing remains evidence, not a proof of
   every possible input. Track any unsupported feature as an open item.
6. Run the full repository verification gate and native suite on the final
   build. Publish exact commands, revision, scenario logs, native/adapter call
   report, open uncertainties and reproducibility requirements. Investigate
   discrepancies before declaring the milestone complete.

## 7. Milestone gates and progress reporting

| Milestone | Gate |
|---|---|
| M0: audited baseline | 224 rows reconciled; every existing match classified; remaining 54 reviewed; unresolved evidence identified. |
| M1: call and data foundations | Groups A and B mapped, differential- and mutation-tested; dynamic targets and missing captures reported. |
| M2: state and presentation | Groups C and D individually tested and exercised in component integration; no unexplained output differences. |
| M3: services and tick | Group E tested with stateful services; scheduler and fight-driver comparisons pass on available whole-tick captures; limitations recorded. |
| M4: registry complete | All 224 entries satisfy the ledger's verified mapping criteria; existing 170 re-audited; mutation and capture status reported individually. |
| M5: registry integrated | Scenario reports show the actual native paths and their reference comparisons; no unexplained fallback on scenarios claimed as native. |
| M6: full native game | Whole-game reachability inventory and scenario matrix are complete for the agreed scope; no unaccounted reachable adapters or unsupported services; reproducible end-to-end and regression gates pass. |

M1-M3 can overlap where dependencies permit. M4 is not M5, and neither
establishes M6. Keep a current blocker list and distinguish missing evidence,
implementation defects, environmental requirements and scope decisions.
