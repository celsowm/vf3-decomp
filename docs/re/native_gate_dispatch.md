# Native gate dispatch (0x8C08B5DA)

`src/native/gate_dispatch.c` (`vf3_native_gate_dispatch`) ports the Group B
entry that runs two checks and then tail-transfers a slot byte:

- it bails when the word reached through two indirections from the pool slot
  at `0x0C08B640` shares a bit with the signed halfword at `0x0C08B62C`, or
  when the first check answers non-zero;
- it then reads the record pointer behind `0x0C08B638` and its signed byte at
  +16; when that equals the signed halfword at `0x0C08B62A` it bails too;
- otherwise the second check runs and the routine tail-transfers to
  `0x8C08B430` with r4 = record, r5 = 16, r6 = the saved argument and r7 = the
  second answer, after restoring r14 and pr.  All three calls are explicit
  callbacks.

The router serves `next_adapter`, whose continuations use the fixed `0x0c`
form and whose callees are the static addresses `0x8C08B40C`, `0x8C08B4DE` and
`0x8C08B430` - the differential hook intercepts those, not stand-in addresses.
The gate pointer is reached through **two** indirections from its pool slot;
the fixture's first version seeded only one and the generated side wandered
out of the RAM window.  The byte's sign extension is only observable in a case
where the marker equals the byte's *unsigned* value: elsewhere r4 is
overwritten by the tail's record pointer.

## Evidence

`tests/gate_dispatch_native_replay.c` (`vf3nativegatedispatch`) runs the
generated translation with a family hook and the native port with callback
doubles over the same RAM.  It compares r0..r7, r14, r15, pr and T, all three
callbacks' continuations/arguments, and all RAM.  Seven cases cover the gate,
both checks, the marker match, a negative byte and both tail arms: **7/7
pass**.

`tests/gate_dispatch_native_mutations.json` has eleven mutations (gate mask,
all three decisions, marker slot, byte offset, sign extension, tail argument,
pr and the leave path); the gate catches **11/11**.  No captured oracle corpus
is used; the evidence is differential against the generated translation.
