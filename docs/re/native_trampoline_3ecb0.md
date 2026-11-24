# Native trampoline 3ecb0 (0x8C03ECB0)

`src/native/trampoline_3ecb0.c` (`vf3_native_trampoline_3ecb0`) ports the Group
A pool-driven call trampoline:

- it stores its argument in a one-word frame below the pushed pr, calls a
  pool-supplied prime (0x0c03ee50) with FR4/FR5 zeroed, calls a fixed second
  routine (0x8C03EE40), then tail-transfers through another pool-supplied
  routine (0x0c03ee54) with the frame argument and the caller's pr;
- all three calls are explicit callbacks.  The tail's callee is the
  still-unported 0x8C03EFF0, but the callback boundary means this entry does
  not depend on that port.

The prime callback rewrites the frame word in the fixture, so mutations that
skip or mis-pop that word are observable; earlier the frame word equalled the
entry r4 and those mutations were vacuous.

## Evidence

`tests/trampoline_3ecb0_native_replay.c` (`vf3nativetramp3ecb0`) runs the
generated translation with a family hook and the native port with callback
doubles over the same RAM.  It compares r0..r4, r15, pr and T, all three
callbacks' arguments, continuations and FR4/FR5, and all RAM: **1/1 pass**.

`tests/trampoline_3ecb0_native_mutations.json` has ten mutations (both pool
indirections, the two zeroed FP registers, all three callbacks, both pops and
the frame offset); the gate catches **10/10**.  No captured oracle corpus is
used; the evidence is differential against the generated translation.
