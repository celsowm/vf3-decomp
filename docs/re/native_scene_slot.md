# Native scene slot (0x8C0A7750)

`src/native/scene_slot.c` (`vf3_native_scene_slot`) ports the Group B slot
call sequencer:

- it keeps its argument in a one-word frame below the pushed pr and makes
  four calls: the pass setup (0x8C03C4F0), a second setup whose address is in
  the pool at `0x0C0A7844`, the slot hook (0x8C0A7662) with the frame word,
  and a tail transfer through `0x0C0A7840` with r4 = 1;
- all four calls are explicit callbacks.  The router serves
  `away_batch14_adapter`; although that module computes a `code_base` from the
  run's mirror, the dispatcher masks the entry to `0x0c`, so its
  continuations are fixed `0x0c` addresses here.  The port uses those.

The second setup's address lives only in r2, which the tail fn overwrites, so
a mutation of that pool slot is unobservable in the callback model; the gate
instead mutates the setup argument.

## Evidence

`tests/scene_slot_native_replay.c` (`vf3nativesceneslot`) runs the generated
translation with a family hook and the native port with callback doubles over
the same RAM.  It compares r0..r7, r14, r15, pr and T, all four callbacks'
arguments and continuations, and all RAM.  Two cases cover the 0x8C and 0x0C
entry mirrors: **2/2 pass**.

`tests/scene_slot_native_mutations.json` has eleven mutations (callee
indirection, arguments, continuations, all four callbacks, the stack adjust
and the pr pop); the gate catches **11/11**.  No captured oracle corpus is
used; the evidence is differential against the generated translation.
