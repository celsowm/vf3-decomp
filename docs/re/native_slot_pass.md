# Native slot pass (0x8C0A756C)

`src/native/slot_pass.c` (`vf3_native_slot_pass`) ports the Group B entry that
runs the scene pass for one slot:

- r4 = slot index; indices at or above the signed halfword limit at
  `0x0C0A75B2` are ignored, as are slots that read 0 or -1 from the table
  whose base is held by `0x0C0A75E8`;
- otherwise the pass setup (`0x8C03C4F0`), scene setup (`0x8C03C1C0`),
  optional record pass (`0x8C03FFD0`, when the record's word at +4 has bit 0
  set) and the final tail transfer (`0x8C03C4A0`, with r4 = 1) run as four
  explicit callbacks; r14 and pr are pushed and popped around them.

The router serves `matrix_adapters`, whose continuations use the fixed `0x0c`
form and whose callees are the static addresses above - the differential hook
intercepts those.  The slot table is reached with one indirection (the pool
slot holds the base directly).

## Evidence

`tests/slot_pass_native_replay.c` (`vf3nativeslotpass`) runs the generated
translation with a family hook and the native port with callback doubles over
the same RAM.  It compares r0..r7, r14, r15, pr and T, all four callbacks'
arguments/continuations, and all RAM.  Five cases cover the limit, both empty
forms, the full pass and the record-bit-clear path: **5/5 pass**.

`tests/slot_pass_native_mutations.json` has eleven mutations (limit, both
empty checks, stride, table indirection, record bit, three callback args/skips,
tail pr and the leave path); the gate catches **11/11**.  No captured oracle
corpus is used; the evidence is differential against the generated
translation.
