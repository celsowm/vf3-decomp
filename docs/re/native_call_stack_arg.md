# Native call stack arg (0x8C043064)

`src/native/call_stack_arg.c` (`vf3_native_call_stack_arg`) ports the Group A
fifth-argument call sequencer:

- it reserves a four-word frame and stores a/b/c (r4/r5/r6), then passes
  r4=1, r5=0, r6=a, r7=b with c as the fifth word at the callee's sp;
- the callee address comes from the pool at `0x0C043088` and is an explicit
  callback — this is the boundary to the still-unported `printf_core`
  (`0x8C04A6C8`), so this entry does not depend on that port;
- pr is pushed and popped, and the frame is restored on exit.

The first fixture read the fifth word at `[sp-4]` where the generated guest
has its saved pr; the callee's sp points at the pushed fifth word itself, so
the differential caught the wrong slot.  The native port also had to advance
r15 to that pushed word before the epilogue.

## Evidence

`tests/call_stack_arg_native_replay.c` (`vf3nativecallstackarg`) runs the
generated translation with a family hook and the native port with a callback
double over the same RAM.  It compares r0..r7, r15, pr and T, the callback's
arguments, continuation and fifth word, and all RAM: **1/1 pass**.

`tests/call_stack_arg_native_mutations.json` has ten mutations (callee
indirection, frame offset, fifth word, both argument sources, the callback,
r4/r5, the stack restore and the pr pop); the gate catches **10/10**.  No
captured oracle corpus is used; the evidence is differential against the
generated translation.
