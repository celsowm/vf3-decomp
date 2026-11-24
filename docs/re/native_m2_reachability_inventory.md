# M2 reachability inventory — initial snapshot (2026-11-24)

This is the section 5.1 deliverable of the native completion plan: an
inventory of execution entry points, the native call graph currently recorded
in the ledger, service interfaces and fallback paths.  It is a snapshot, not
a claim that the runtime is integrated.  All counts come from
`docs/native_ledger.json` and the current registry (226 rows / 224 unique
addresses); recompute after each integration batch with
`python tools/native_ledger.py`.

## Execution entry points

- `src/fight/matrix_family.c` — the generated-adapter dispatcher.  Every
  unported or fallback entry lands here; the override/missing/fail hooks are
  the verification seam (`src/fight/family_hooks.h`).
- `src/fight/readable.c` — the readable-port table, installed as
  `vf3_family_override` by the replay harness and by the readable runtime.
  Its rows name the readable C function for each registered guest address.
- `src/main.c` / `src/fight/native_tick.c` — the native fight-state tick,
  driven by a captured golden state (`build/vf3 <golden> --expect ...`).
- `src/native/aim_math.h` / `vf3_native_aim` — the native execution context
  used by the native ports and their callback boundaries.

## Native call graph recorded in the ledger

47 of the 226 registry rows have at least one *known* native call site; the
remaining mapped rows are verified in isolation but their integration edge is
not yet recorded.  The call sites currently credited are all inside native
modules — the largest callers are:

| Caller | Calls into native registry |
|---|---|
| `src/native/matrix_wrappers.c` | 18 |
| `src/native/pose_orchestration.c` | 9 |
| `src/native/matrix_op_dispatch.c` | 8 |
| `src/native/terrain_probe.c` | 7 |
| `src/native/pose_post.c` | 7 |
| `src/native/matrix_frame.c` | 5 |
| `src/native/bone_transforms.c`, `pass_prep.c`, `terrain_ext.c`, `world_reset.c`, `sprite_quad.c` | 4 each |

The full per-entry list is in the `runtime_call_sites` field of each ledger
row.  Examples of entries already reached from native code: `matrix_push`,
`matrix_pop`, `matrix_concat`, all six rotation helpers, `xform_point`,
`xform_vector`, `point_wrap`, `pose_turns`, `aim_frame`/`aim_frame_b` and
`cos_u16`/`sin_u16`.

## Service interfaces

- GD-ROM: the request/status service lives in `src/sys/gdrom_hle.c` and is
  reached through the BIOS vector stubs (`src/native/gd_service_stub.c`).  Its
  drive state is external state carried by the corpus, not a guest constant.
- Maple/VMU: `src/sys/maple_hle.c`.
- The native callbacks used by the new ports are explicit boundaries: none of
  them hides a generated adapter; an unresolved dynamic target fails closed.

## Fallback paths

- Unmapped or unrouted guest entries fall through `vf3_matrix_family` to the
  generated adapter chain (`src/fight/*adapter*.c`), whose last module
  (`vf3_matrix_adapter`) serves every PC it carries.
- The readable table shadows some entries for the generated chain; where a
  native port and a generated module both carry a body, the router's claim
  arrays decide ownership (`tools/adapter_owner.py <entry>`).
- Fallback tracking is still enabled in the replay harness; no scenario-level
  native/adapter call-count report has been produced yet.

## What is not yet inventoried

1. Whole-tick native call counts for the 13 captured fight states (section
   5.4).  The per-function differential tests do not measure integration.
2. Reachability from boot/title/menus/character select/result (section 5.5).
   Only fight-state scenarios are currently captured; audio and VMU state
   across transitions are not yet part of a reproducible run.
3. The complete resolved-indirect-target set and dynamically loaded code
   (section 6.1).  The 30 unmatched registry addresses and the Group A
   blockers are unresolved edges, not proven-absent code.
4. A coverage matrix across characters/stages/modes (section 6.5).

## Next steps (M2)

1. Add per-scenario call instrumentation by guest address and native symbol;
   emit a report with entries executed, native vs generated call counts,
   unresolved addresses and device operations.
2. Wire the newly ported entries at their real call sites (the
   `runtime_call_sites` field names the callers) and re-run the 13 fight-state
   ticks from the same initial state, comparing state, RAM and external events.
3. Expand scenarios to boot/menu/select/result with scripted input and
   reproducible disc/device fixtures, using a fresh-boot reference (no
   automatically loaded savestate).
