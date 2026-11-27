# M1 remaining work queue (2026-11-26)

Regenerated from `docs/native_ledger.json` (`python tools/native_ledger.py`):
the ledger has 226 rows / 224 unique addresses; **216 are mapped** (native
definition + differential + mutation gate + contract review) and **10 are still
unmapped** (9 unique addresses plus the `cos_u16`/`sin_u16` pair, which are
mapped).  Every one of the 10 has a hand-written readable port in
`src/fight/readable.c`, so the readable source is the specification and the
retained generated body (run through `vf3_matrix_family`) is the differential
authority - the same two references the `rot_pair` / `state_rotate` /
`state_resolve` / `steer_flags` / `anim_channels` / `glyph_quad` / `wall_flags`
native ports used (all landed 2026-11-26/27).

| Entry | Address | Group | Readable spec | Work |
|---|---|---|---|---|
| `bone_pose` | `0x0c091438` | C | `src/fight/bone_pose.c` | Connect transforms and blending; verify matrix stack, register and memory effects. |
| `joint_chain` | `0x0c091c20` | C | `src/fight/joint_chain.c` | Cover hierarchy depth, parent transforms and termination (smallest of the group). |
| `fighter_refresh` | `0x0c0b1550` | C | `src/fight/fighter_refresh.c` | Verify ordered updates and interactions with fighter state. |
| `record_select` | `0x0c08b5ac` | B | `src/fight/record_select.c` | Body belongs to its caller in the generated carrier; the readable port is the spec - decide the differential fixture explicitly. |
| `record_sweep` | `0x0c0927e6` | B | `src/fight/record_sweep.c` | Trace iteration bounds, mutations and callbacks; exercise empty and termination paths. |
| `printf_core` | `0x0c04a6c8` | D | `src/fight/printf_core.c` | Helpers differ from the generated body (see the assessment below); reverse-engineer the generated helpers first. |
| `display_list` | `0x0c048260` | D | `src/fight/display_list.c` | Trace list termination, command dispatch and output order. |
| `poly_clip_walk` | `0x0c0488e0` | D | `src/fight/poly_clip_walk.c` | Cover fully inside/outside, crossings, winding and degenerate cases. |
| `submit_object` | `0x0c055646` | D | `src/fight/submit_object.c` | Compare object interpretation, command order and renderer side effects. |
| `tri_strip` | `0x0c0568a0` | D | `src/fight/tri_strip.c` | Cover strip length, winding changes, degenerate vertices and output commands. |

## Sequencing notes

- **Blockers for the 10 remaining (2026-11-27).**  Each needs work beyond a
  single transcription:
  - `bone_pose` (0x8C091438), `joint_chain` (0x8C091C20): the guest keeps XMTRX
    and the 0x40-byte matrix stack in the RAM cell 0x8C19D2E4; the native
    `vf3_native_aim` keeps them in-struct (`a->xm` / `a->stk`).  A native port
    either has to drive the RAM cell (and the matrix helpers with it) or the
    differential must exclude the stack region - a model decision, plus XF /
    FRCHG and the non-native 0x8C03C610.
  - `display_list` (0x8C048260), `tri_strip` (0x8C0568A0), `poly_clip_walk`
    (0x8C0488E0), `submit_object` (0x8C055646): the render walkers dispatch
    through **function tables** (GBR[+12], the writer table at 0x0C056A78) and
    use GBR + the store queue + banked r4 - none of which the native aim struct
    models, and a native port cannot call guest code through a table pointer.
  - `record_select` (0x8C08B5AC), `record_sweep` (0x8C0927E6),
    `fighter_refresh` (0x8C0B1550), `printf_core` (0x8C04A6C8): blocked on
    non-native helper leaves (0x8C08B40C/4DE/430, the nine 0x8C093xxx segment
    helpers, the 0x8C0B1xxx updaters, the generated printf helpers) that must
    be ported first.
- The readable port is the specification for all; the differential authority
  is the generated body run through `vf3_matrix_family`, exactly as
  `tests/rot_pair_native_replay.c` and `tests/state_rotate_native_replay.c` do.
  The mutation list is built with `tools/mutation_list.py` from a spec whose
  `old` text must occur exactly once in the native source.
- `state_resolve` landed 2026-11-26 (oracle-proven readable + the native
  `rot_pair` correction; 20 differential cases, 13/13 mutations).  The next
  targets are the remaining Group C transforms (`bone_pose`, `joint_chain`,
  `anim_channels`, `fighter_refresh`) and the Group D render walkers.
- Group D's `byte_sink`, `id_bytes_submit`, `text_cursor`, `frame_call`,
  `timecode_digits` and the vertex/strip leaves are done; the four big render
  walkers (`display_list`, `poly_clip_walk`, `submit_object`, `tri_strip`) and
  `glyph_quad` remain.
- Group E's GD stubs and the scheduler/tick drivers are done; the wrappers that
  need the drive-state model are closed.

## printf_core assessment (2026-11-24, still open)

A native port of `printf_core` (`0x8C04A6C8`) was drafted with all seven
helpers as explicit callbacks, but the differential against the retained
generated translation is not faithful and the draft was removed rather than
registered unverified.  The generated body calls its own helpers
(`0x0C04C5A0`, `0x0C04C938`, …), **not** the readable port's; a faithful port
needs those generated helpers reverse-engineered first.  The readable port
remains the best specification; the generated body is the differential
authority.  No `printf_core` ledger row was added.

## Mutation-gate fixture gaps

`docs/re/native_mutation_audit.md` lists surviving mutations.  The two newest
ports each leave one survivor open - `fused_mac_split` for `rot_pair`
(`docs/re/native_rot_pair.md`) and `fused_mac_becomes_split` for `state_rotate`
(`docs/re/native_state_rotate.md`): the fused and split forms differ only when
the product's rounding changes the stored bit, and no current fixture hits it.
A fixture that does would close both.