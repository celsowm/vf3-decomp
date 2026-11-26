# M1 remaining work queue (2026-11-26)

Regenerated from `docs/native_ledger.json` (`python tools/native_ledger.py`):
the ledger has 226 rows / 224 unique addresses; **211 are mapped** (native
definition + differential + mutation gate + contract review) and **15 are still
unmapped** (14 unique addresses plus the `cos_u16`/`sin_u16` pair, which are
mapped).  Every one of the 15 has a hand-written readable port in
`src/fight/readable.c`, so the readable source is the specification and the
retained generated body (run through `vf3_matrix_family`) is the differential
authority - the same two references the `rot_pair` / `state_rotate` native
ports used (both landed 2026-11-26).

| Entry | Address | Group | Readable spec | Work |
|---|---|---|---|---|
| `state_resolve` | `0x0c08e68c` | C | `src/fight/state_resolve.c` | Resolve the two fighters' records into the output struct.  The native port can call the now-native `vf3_native_rot_pair` for its 0x8C09553C correction.  Readable is oracle-proven (192/192, 256/256). |
| `bone_pose` | `0x0c091438` | C | `src/fight/bone_pose.c` | Connect transforms and blending; verify matrix stack, register and memory effects. |
| `joint_chain` | `0x0c091c20` | C | `src/fight/joint_chain.c` | Cover hierarchy depth, parent transforms and termination (smallest of the group). |
| `anim_channels` | `0x0c09d670` | C | `src/fight/anim_channels.c` | Map channel formats, counts, interpolation and output; cover bounds and empty channels. |
| `fighter_refresh` | `0x0c0b1550` | C | `src/fight/fighter_refresh.c` | Verify ordered updates and interactions with fighter state. |
| `steer_flags` | `0x0c0c6770` | C | `src/fight/steer_flags.c` | Check flag combinations and thresholds; large (28 ring angles + turn-rate words). |
| `wall_flags` | `0x0c0cab30` | C | `src/fight/wall_flags.c` | Cover boundary/inside/outside cases and transitions. |
| `record_select` | `0x0c08b5ac` | B | `src/fight/record_select.c` | Body belongs to its caller in the generated carrier; the readable port is the spec - decide the differential fixture explicitly. |
| `record_sweep` | `0x0c0927e6` | B | `src/fight/record_sweep.c` | Trace iteration bounds, mutations and callbacks; exercise empty and termination paths. |
| `printf_core` | `0x0c04a6c8` | D | `src/fight/printf_core.c` | Helpers differ from the generated body (see the assessment below); reverse-engineer the generated helpers first. |
| `display_list` | `0x0c048260` | D | `src/fight/display_list.c` | Trace list termination, command dispatch and output order. |
| `poly_clip_walk` | `0x0c0488e0` | D | `src/fight/poly_clip_walk.c` | Cover fully inside/outside, crossings, winding and degenerate cases. |
| `submit_object` | `0x0c055646` | D | `src/fight/submit_object.c` | Compare object interpretation, command order and renderer side effects. |
| `tri_strip` | `0x0c0568a0` | D | `src/fight/tri_strip.c` | Cover strip length, winding changes, degenerate vertices and output commands. |
| `glyph_quad` | `0x0c0c13c4` | D | `src/fight/glyph_quad.c` | Verify glyph positioning, UVs, colors and emitted commands, incl. empty/clipped (readable is whole-tick exercised). |

## Sequencing notes

- The readable port is the specification for all 15; the differential authority
  is the generated body run through `vf3_matrix_family`, exactly as
  `tests/rot_pair_native_replay.c` and `tests/state_rotate_native_replay.c` do.
  The mutation list is built with `tools/mutation_list.py` from a spec whose
  `old` text must occur exactly once in the native source.
- `state_resolve` is the best next target: it is oracle-proven on the readable
  side and its correction helper (`0x8C09553C`) is now a native leaf
  (`vf3_native_rot_pair`), so the native port composes two proved pieces.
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