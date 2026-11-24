# Native record state walk (0x8C03550C)

`src/native/record_state_walk.c` (`vf3_native_record_state_walk`) ports the
Group B entry that walks a record's node state:

- each round reads the node kind from the vtable (slot 9 / offset 36); only
  kind 2 skips the node callback, and the state getter (0x8C035A20) reads the
  record's busy/state field pair;
- states 0/1 end with -32/0, states 2..4 continue the walk, states 5/6 answer
  the halfword at +0x4E, and anything else answers -25;
- each continuing round measures the cursor step against a signed limit from
  the pool and ends with -21 when the step is too large; the "previous"
  cursor is re-read from the global when the node pointer moved;
- both calls are explicit callbacks; six registers and pr are pushed/popped.

The fixture needed a scenario where the getter actually moves the node cursor,
or the cursor re-read branch is never taken and its mutation is vacuous.  A
mutation that inverted the step comparison made the walk spin forever; the
gate now uses a `--timeout` guard (`tools/mutate.py`) so such a mutation fails
instead of hanging, and that gate tests the step-over result instead.  When a
run is killed mid-mutation the tool cannot restore the source (the port is new
and untracked), so source integrity must be re-checked after an interrupted
gate.

## Evidence

`tests/record_state_walk_native_replay.c` (`vf3nativerecordwalk`) runs the
generated translation with a family hook and the native port with callback
doubles over the same RAM.  It compares r0/r1/r3/r4/r10..r17, both callbacks'
arguments and continuations, and all RAM.  Eight cases cover every state arm,
the loop, the step-over path, the node-moved re-read and kind 2: **8/8 pass**.

`tests/record_state_walk_native_mutations.json` has eleven mutations (kind,
three results, two offsets, the step result, the re-read, the compare, both
callbacks and the last pop); the gate catches **11/11** with `--timeout 10`.
No captured oracle corpus is used; the evidence is differential against the
generated translation.
