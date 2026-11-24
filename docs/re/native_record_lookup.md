# Native record lookup (0x8C037788)

`src/native/record_lookup.c` (`vf3_native_record_lookup`) ports the Group B
entry that picks the record and asks the predicate whether it fits:

- the record is index 1 in the table behind the pool slot at `0x0C0377A4`;
- the two calls (the predicate at `0x8C03772A` and the table's getter, the
  pointer in the pool at `0x0C037798`) are explicit callbacks with the guest's
  continuations (`0x0C0376EC` and `0x0C037710`) in a->pr;
- the two-word frame (index, table) and the getter's three argument words sit
  below the entry sp, so their RAM traffic is part of the contract;
- the answer is 0 with the record pointer in r4, -1 when the predicate says no
  match, or the getter's negative answer; the T bit is the sign of that last
  answer.

The router serves `target_record_adapter` for this entry, whose continuations
use the fixed `0x0c` form (not the alias model), so the native port uses those
fixed addresses.  Two details the differential caught: the hook for the
generated side has to intercept the *real* predicate entry `0x0C03772A` (the
override is consulted at every dispatch), and the getter-answer sign test must
be signed - `>= 0u` is always true and silently took the wrong arm.

## Evidence

`tests/record_lookup_native_replay.c` (`vf3nativerecordlookup`) runs the
generated translation with a family hook and the native port with callback
doubles over the same RAM.  It compares r0..r7, r14, r15, pr and T, both
callbacks' continuations and arguments, and all RAM.  Four cases cover no
match, getter-found, getter-negative and getter-zero: **4/4 pass**.

`tests/record_lookup_native_mutations.json` has ten mutations (answer values,
predicate decision, record size, getter argument, table indirection, sign
test, sp adjust, skipped callback and the frame's table word); the gate
catches **10/10**.  No captured oracle corpus is used; the evidence is
differential against the generated translation.
