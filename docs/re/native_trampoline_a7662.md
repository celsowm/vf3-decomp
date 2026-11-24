# Native trampoline a7662 (0x8C0A7662)

`src/native/trampoline_a7662.c` (`vf3_native_trampoline_a7662`) ports the Group
A slot handler trampoline:

- r4 = slot index, bounded by a signed halfword from the pool; the indexed
  slot is checked for null/-1, then two setup calls run;
- an optional node call fires when bit 0 of the node's second word is set,
  otherwise an optional kind call and an optional masked call fire;
- the routine tail-transfers to the closing pass; all six calls are explicit
  callbacks.  The masked callee is the still-unported 0x8C0558A0, but the
  callback boundary means this entry does not depend on that port.

The fixture had to seed the non-contiguous pool slots individually and use a
mask that overlaps the node, or the optional call arms were unreachable.

## Evidence

`tests/trampoline_a7662_native_replay.c` (`vf3nativetrampa7662`) runs the
generated translation with a family hook and the native port with callback
doubles over the same RAM.  It compares r0..r4, r14..r17, all six callbacks'
arguments and continuations, and all RAM.  Six cases cover the bounds/empty
arms and all three optional call arms: **6/6 pass**.

`tests/trampoline_a7662_native_mutations.json` has twelve mutations (bounds,
stride, both slot checks, all three optional arms, all callbacks, the tail pr
and the leave pop); the gate catches **12/12**.  No captured oracle corpus is
used; the evidence is differential against the generated translation.
