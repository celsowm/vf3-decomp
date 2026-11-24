# Native task sched (0x8C09616A)

`src/native/task_sched.c` (`vf3_native_task_sched`) ports the per-frame task
scheduler:

- it walks 27 task records from the table behind the pool at `0x0C0961E0`,
  writing the remaining count through the pool at `0x0C0961F0`, calling each
  enabled record's handler (slot +0x0C) with r4 = the task and stepping by the
  record's stride (slot +0x08);
- every handler is an explicit callback; r14/r13/r12 and pr are saved and
  popped in the guest's order.  The count is re-read after each handler, so a
  handler that changes it is visible on the next iteration.

The fixture's handler reads the remaining count, making the initial slot
count observable (without that, a wrong count was masked because both paths
ended at zero).

## Evidence

`tests/task_sched_native_replay.c` (`vf3nativetasksched`) runs the generated
translation with a family hook and the native port with callback doubles over
the same RAM.  It compares r0..r4, r12..r17, every handler's argument and
continuation, and all RAM.  Four cases cover no handlers, one, two and a
zero stride: **4/4 pass**.

`tests/task_sched_native_mutations.json` has ten mutations (both pool slots,
the slot count, the count write, the enabled test, the callback, the stride,
the decrement, the T bit and the last pop); the gate catches **10/10**.  No
captured oracle corpus is used; the evidence is differential against the
generated translation.
