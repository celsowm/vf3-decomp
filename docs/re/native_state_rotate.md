# Native fighter-vector rotator (0x8C06DEC6)

Native port: `src/native/state_rotate.c` (`vf3_native_state_rotate`).
Authority: the generated body (fight_adapters_0 carrier, listed with
`tools/adapter_body.py 0x8c06dec6 --span 0xc7`).  The readable draft in
`src/fight/state_rotate.c` disagrees with that body (docs/re/state_rotate.md,
commit 82d839b), so it is not the reference here.

## Contract

- In: r15 = the entry stack pointer; the fighter struct is reached through the
  global at 0x0C06DFCC (the pool word is the global's address, and the global
  holds the struct base).
- The angle is the sign-extended halfword at struct +30; the turned vector is
  the struct's 256 (pool 0x0C06DFC4) and +264; the rotation helper is
  0x8C09553C, called with r16 = 0x0C06DEF6 on a two-float frame at S-24
  (fr3 = -1.0 at S-24, 0.0 at S-20).
- Out: struct +984 (fr15, then fr14 at +988) and the normalised pair at +968..
  +980.  The order of the pair's four stores depends on `fr7 > fr3`
  (`fcmp/gt`, the one comparison that sets T).
- Saved and restored: r14 (S-4), fr15 (S-8), fr14 (S-12), r16 (S-16).  The exit
  leaves r15 = S and pr = the caller's return address.

## Evidence

- `tests/state_rotate_native_replay.c` (`vf3nativestaterotate`): 12
  differential cases against the generated body run through
  `vf3_matrix_family`.  The seeds fill the struct with generic floats, and the
  angles cover zero, the quarter/half/three-quarter turns, the negative wrap
  (0xF000) and the high mirror bit, with both FPSCR rounding modes.  All match:
  r8..r16, fr12..fr15, T, the exit PC and the whole RAM window.
- The fixture writes the struct base into the global at 0x0C29BBA4 and puts
  the struct at 0x0C29C000.  An earlier fixture put the floats at the global
  itself, which made the guest read an uncaptured address; the router reported
  it through `VF3_REPLAY_OOB=1`.
- Mutation gate: `tests/state_rotate_native_mutations.json` (11 entries,
  built by `tools/mutation_list.py` from a spec), run with
  `python tools/mutate.py --port src/native/state_rotate.c --exe
  build/vf3nativestaterotate.exe --mutations tests/state_rotate_native_mutations.json
  --target vf3nativestaterotate --keep-going`.  **10/11 caught.**
- Survivor: `fused_mac_becomes_split` (the fr7 fused multiply-add replaced by a
  rounded product plus add).  The fused and split forms differ only when the
  product's rounding changes the stored bit, and none of the 12 fixtures does
  that.  It is left open, the same survivor as `rot_pair`
  (docs/re/native_rot_pair.md).  A fixture that hits the case would close it.
- Note: `tools/mutate.py` stops at the first survivor unless `--keep-going` is
  given.  Without the flag the three mutations after the survivor are never
  run and the summary counts only eight.

## Harness lessons

- A pool-indirect global needs its cell in the fixture: the body reads the
  struct base from 0x0C29BBA4 before it touches the struct.
- The helper's frame words are part of the RAM the test compares, so each side
  needs its own buffer, as in the rot_pair test.
- The generated body's FR width is four (FPSCR.SZ = 0), which the port assumes.
  A double-precision fixture would need a separate case.
