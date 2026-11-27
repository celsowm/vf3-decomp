# Native object submitter (0x8C055646)

Native port: `src/native/submit_object.c` (`vf3_native_submit_object`).
Authority: the generated body (fight_adapters_2.c; readable spec
`src/fight/submit_object.c`).  Uses the model extension: `a->gbr` (the fight GBR
block 0x0C16B880), `a->bank[]` (banked r0..r7), `a->call` (the GBR[+20]/[+16]/
[+12] + header-writer dispatches).  0x8C03C4F0 push / 0x8C03C4A0 pop /
0x8C03DD00 concat_pair are native.

## Contract

- In: r4 = object record (+0 flags, +4/+8 args, +12 command list, +16/+20/+24
  centre, +28 radius).
- **The generated epilogue is a separate tail-called function (0x8C0557E0)**;
  the matrix_family records the state at that entry, before it runs.  The native
  therefore stops at the epilogue entry (pc = 0x0C0557E0) rather than running
  it.
- The queue pointers at [[0x0C16CA08]+0/8/16] are cut to 26 bits, tagged
  0xE0000000, parked at GBR+72/80/88.

## Evidence

- `tests/submit_object_native_replay.c` (`vf3nativesubmitobject`): 1
  differential case (the object culled behind the near plane) vs the generated
  body through `vf3_matrix_family`.  Matches: r8..r15, pr, the exit PC
  (0x0C0557E0) and the RAM.
- Mutation gate: `tests/submit_object_native_mutations.json` (7 entries),
  **2/7 caught**.

## Known limitation (gate fixture gap)

The fixture culls the object, so the body runs prologue + transform_centre +
depth cull and stops at the epilogue entry.  The depth-computation mutations
(depth_scale/cull_test/centre_z/radius_scale) don't change the output (the cull
goes to the epilogue regardless), and gbr_block isn't observable.  A survivor
case (the body continues into the GBR[+20]/[+16]/[+12] dispatches) would close
them, but needs the full a->call fixture.

## Harness lessons

- The generated epilogue is a **separate function** (0x8C0557E0); the native
  stops at its entry (pc = 0x0C0557E0, the 0x0C masked form), not after it.
- The queue state [0x0C16CA08] must point at a valid cursor cell (whose [0]/[8]/
  [16] are 0 for r11/r12 = 0xE0000000).