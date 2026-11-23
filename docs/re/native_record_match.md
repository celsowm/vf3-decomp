# Native record predicate (0x8C03772A)

`src/native/record_match.c` (`vf3_native_record_match`) ports the Group B
predicate that asks two helpers (the pointers in the literal pool at
`0x8C03779C` and `0x8C0377A0`) about an object.  The first answers a record
pointer, the second fills a twelve-byte header on the stack and answers a
status.  The answer is 1 only for a non-negative status, a record whose first
word is 14, header halfwords 1 / the global at `0x8C03778E` / 1 and two zero
flag bytes.  Both helpers are explicit callbacks.

The generated translation leaves r2 with the second helper's address and r3
with either the first helper's address or the expected global, depending on
which check fails; the first draft left both at their entry values and the
differential caught it.

## Evidence

`tests/record_match_native_replay.c` (`vf3nativerecordmatch`) runs the
generated translation with a family hook and the native port with callback
doubles over the same RAM.  It compares r0..r7, r14, r15, pr and T, both
helpers' continuations and arguments, and all RAM.  Six cases cover a full
match and each failing check: **6/6 pass**.

`tests/record_match_native_mutations.json` has nine mutations (record kind,
status sign, header words, expected source, flag byte, pr push, header skip,
a skipped callback and the final flag test); the gate catches **9/9**.
No captured oracle corpus is used; the evidence is differential against the
generated translation.
