# M1 remaining work queue (2026-11-24)

Generated from `docs/native_ledger.json` after the 194th mapped row.  The
ledger has 226 rows / 224 unique addresses; 32 rows are still unmapped (30
unique addresses, the two duplicate-address pairs included).  Group letters
are the plan's proposed dependency order, not a claim that dependencies are
already native.  Recompute with `python tools/native_ledger.py` after each
batch.

| Entry | Address | Group | Work |
|---|---|---|---|
| `vtable_trampoline` | `0x0c035cba` | A | First resolve the reported disagreement with the translation; do not treat its current readable implementation as trusted evidence. Capture or reconstruct all dispatch paths. |
| `trampoline_3ecb0` | `0x0c03ecb0` | A | Identify target selection and complete call/return state; test multiple targets and failure handling. |
| `call_stack_arg` | `0x0c043064` | A | Trace stack arguments, saved registers and continuation; exercise target and stack variants. |
| `trampoline_a7662` | `0x0c0a7662` | A | Establish its distinct target and continuation rules; test callback order and state. |
| `record_state_walk` | `0x0c03550c` | B | Cover empty, single and multiple nodes, cursor progression and callback effects. |
| `record_select` | `0x0c08b5ac` | B | Establish selection and sentinel behavior; test every observed branch. |
| `record_sweep` | `0x0c0927e6` | B | Trace iteration bounds, mutations and callbacks; exercise empty and termination paths. |
| `ring_probe` | `0x0c0ca6c6` | B | Check wraparound, full/empty or sentinel conditions inferred from the body. |
| `slot_scan` | `0x0c0cc4dc` | B | Check slot bounds, free/occupied cases and return value. |
| `motion_state_exec` | `0x0c0357bc` | C | Inventory state handlers and indirect targets; exercise transitions and side effects. |
| `state_rotate` | `0x0c06dec6` | C | Compare angle, vector normalization, zero-length and FP state under both recorded FPSCR modes. |
| `state_resolve` | `0x0c08e68c` | C | Cover both fighters, record combinations and output structure. |
| `bone_pose` | `0x0c091438` | C | Connect transforms and blending; verify matrix stack, register and memory effects. |
| `joint_chain` | `0x0c091c20` | C | Cover hierarchy depth, parent transforms and termination. |
| `anim_channels` | `0x0c09d670` | C | Map channel formats, counts, interpolation and output; cover bounds and empty channels. |
| `fighter_refresh` | `0x0c0b1550` | C | Verify ordered updates and interactions with fighter state. |
| `steer_flags` | `0x0c0c6770` | C | Check flag combinations and thresholds using evidence from the body. |
| `wall_flags` | `0x0c0cab30` | C | Cover boundary/inside/outside cases and transitions. |
| `queue_flush` | `0x0c03ffd0` | D | Cover empty and populated queue, flush order and post-flush state. |
| `display_list` | `0x0c048260` | D | Trace list termination, command dispatch and output order. |
| `poly_clip_walk` | `0x0c0488e0` | D | Cover fully inside/outside, crossings, winding and degenerate cases. |
| `printf_core` | `0x0c04a6c8` | D | Derive supported formats, width, sign, termination and sink behavior from the guest; do not assume host `printf` is equivalent. |
| `submit_object` | `0x0c055646` | D | Compare object interpretation, command order and renderer side effects. |
| `tri_strip` | `0x0c0568a0` | D | Cover strip length, winding changes, degenerate vertices and output commands. |
| `timecode_digits` | `0x0c0a04dc` | D | Test digit boundaries and exact writes. |
| `glyph_quad` | `0x0c0c13c4` | D | Verify glyph positioning, UVs, colors and emitted commands, including empty or clipped cases. |
| `loader_check_dispatch` | `0x0c034a20` | E | Map loader predicates, targets and service interactions. |
| `loader_dispatch_5238` | `0x0c035238` | E | Trace dispatch, errors, tail transfers and loader state. |
| `gd_status_wrapper` | `0x0c0432de` | E | Test status branches and caller-visible results. |
| `gd_exec_server_wrapper` | `0x0c0434c8` | E | Test wrapper arguments, status and RAM effects. |
| `fight_tick_driver` | `0x0c055be0` | E | Trace top-level fight calls, transition behavior and time-dependent state. |
| `task_sched` | `0x0c09616a` | E | Reproduce scheduler ordering, state changes and calls; compare complete ticks. |

## Sequencing notes

- Group A's `call_stack_arg` now has its first caller ported natively
  (`frame_call` at `0x8C0C1208`), but `printf_core` at `0x8C04A6C8` is still
  the unresolved callee; `call_stack_arg` itself needs a callback-boundary
  port before the caller can be integrated.
- Group B's getter/predicate leaves are done; `record_select` has no retained
  generated body of its own (the body belongs to its caller), so its evidence
  standard needs an explicit decision before claiming a differential.
- Group D's `byte_sink`, `id_bytes_submit`, `text_cursor` and `frame_call` are
  done; `timecode_digits` and `glyph_quad` are the next candidates.
- Group E's GD stubs are done; the wrappers need the drive-state model carried
  by the corpus (external state, not a guest constant).

## printf_core assessment (2026-11-24)

A native port of `printf_core` (`0x8C04A6C8`) was drafted from
`src/fight/printf_core.c` with all seven helpers as explicit callbacks, but
the differential against the retained generated translation is not yet
faithful and the draft was removed rather than registered unverified.  What
the next attempt needs:

- the generated body takes its frame offsets from literal-pool halfwords at
  `0x0C04A7CE/D0/D2/D4` (`-216`, `0xF8`, `0xC8`, `0x9C`) and more pool words
  through `0x0C04AF02`; the fixture must seed that pool region from the image
  (`extract/exe/1ST_READ.unsc.bin`) or the generated side takes an early error
  path with a zero stream mode;
- the class table at `0x8C0D2420` is a 29-bit mirror of `0x0C0D2420`; native
  RAM accesses must mask addresses to 29 bits or they fault;
- the generated exit leaves r1=216 and r2/r3 from its helper bookkeeping;
  the simple readable-derived epilogue does not reproduce those leftovers;
- helper doubles must reproduce the guest helper contracts exactly (output
  writes through the state record at +4/+8, strlen, int/float formatting and
  the widen step).  The "string" conversion still faulted in the generated
  side with the current doubles.

The readable port remains the best specification; the generated body is the
authority for the differential.  No `printf_core` ledger row was added.

**Capture-evidence attempt (2026-11-24)**: the corpus
`goldens_s8b/f_0c03a140.cases` exists for `cos_u16` but a direct native replay
does not match: the captured guest entry's register effects (r3/r0 and the
angle register) differ from the native leaf's `r4 = angle` / FR0-result
contract.  Adding capture_tested evidence for these leaves needs a harness
that maps the guest entry contract onto the native leaf, not a direct register
copy.  No unverified test was registered.

Whole-tick M2 benches are also blocked in this workspace: `tools/recomp/run_state.sh`
needs `refs/dream-recomp` and `golden_tickx_vf3_*.bin`, and `run_native.sh` needs
`build/vf3(.exe)` plus `fxr_tick_s*.bin` / `oracle_tick_s*.bin` — none are present.

**State rotate attempt (2026-11-24)**: `state_rotate` (`0x8C06DEC6`) was
drafted from the readable source with `fmaf`/`fesetround` for the fused
arithmetic and a rotation-helper callback.  The differential shows the
readable's float-register shuffle and frame layout do not match the generated
body (frame/stack pointer, r0 left by the helper and several FR values all
differ), so the draft was removed rather than registered unverified.  Its
port needs the generated body's FP sequence transcribed directly, not the
readable summary.

**Second attempt (2026-11-24)**: with the pool region seeded and all RAM
accesses masked to 29 bits, the literal-only format `"abc"` replays cleanly
(result 3), but the generated body's helper calls target `0x0C04C5A0` and
`0x0C04C938`, **not** the readable port's `0x8C04B952`, `0x8C05342C`,
`0x8C04AF04`, … .  The readable port and the generated translation therefore
describe different helper contracts for this entry; `%s` and other conversion
arms fault when the generated side calls its own helpers.  A faithful port
needs those generated helpers reverse-engineered first — a dedicated task,
not another draft.  No unverified row was added.

## Mutation-gate fixture gaps

`docs/re/native_mutation_audit.md` lists 11 entries with surviving mutations.
One root cause was fixed this session: `tools/mutate.py` now normalises CRLF
source line endings when matching multi-line patterns, which makes previously
unmatched patterns (for example `tenpp_fill`'s `the_zero_accumulator_is_one`)
actually run.  A full audit re-run is in progress; update this section from
its result before closing any gap.
