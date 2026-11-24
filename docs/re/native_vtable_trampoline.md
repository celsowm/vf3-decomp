# Native vtable trampoline (0x8C035CBA)

`src/native/vtable_trampoline.c` (`vf3_native_vtable_trampoline`) ports the
Group A trampoline that forwards to vtable slot +0x44:

- it pushes r14, reads the object pointer behind the pool word at
  `0x0C035D60`, and either returns (null object) or tail-transfers to the
  operation in slot +0x44, popping r14 in both arms;
- the operation is an explicit callback.  The object is held in r14 as the
  guest does, so the pop in the tail arm is observable.

This replaces the earlier unverified readable port: the pool indirection and
the r14 restore are now proved against the generated translation.

## Evidence

`tests/vtable_trampoline_native_replay.c` (`vf3nativevtable`) runs the
generated translation with a family hook and the native port with a callback
double over the same RAM.  It compares r0..r3, r14..r17, the callback's
argument and continuation, and all RAM.  Three cases cover the op call, the
null-object return and a relocated op: **3/3 pass**.

`tests/vtable_trampoline_native_mutations.json` has nine mutations (both pool
indirections, the slot, both arms, the T bit, the callback, the r14 pop and
the tail pr); the gate catches **9/9**.  No captured oracle corpus is used;
the evidence is differential against the generated translation.
