# Native motion state exec (0x8C0357BC)

`src/native/motion_state_exec.c` (`vf3_native_motion_state_exec`) ports the
motion state executor:

- it validates the record (null record and zero state both reject with −10),
  checks the pointed-to object and the mode mask, derives a bounded interval,
  calls the record's selected handler (an explicit callback) and commits the
  result to the record and its object;
- the guest's r10..r14, pr and stack are saved and popped in order.

Two branch senses in the readable source were reversed relative to the
retained generated translation (the zero-state and non-null-object tests);
the port follows the generated body, which the differential confirms.  The
fixture needed distinct state/object values and an interval-exceeded case,
or most paths rejected early and six mutations were vacuous.

## Evidence

`tests/motion_state_exec_native_replay.c` (`vf3nativemotionstate`) runs the
generated translation with a family hook and the native port with a callback
double over the same RAM.  It compares r0..r7, r10..r17, the callback's
argument and continuation, and all RAM.  Seven cases cover all rejection
paths, both handler results and the interval-exceeded path: **7/7 pass**.

`tests/motion_state_exec_native_mutations.json` has ten mutations (all four
validation tests, the interval compare, the callback, a commit offset, the
result test, a status write and the last pop); the gate catches **10/10**.
No captured oracle corpus is used; the evidence is differential against the
generated translation.
