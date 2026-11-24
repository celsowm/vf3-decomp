# Native frame call (0x8C0C1208)

`src/native/frame_call.c` (`vf3_native_frame_call`) ports the Group B entry
that builds a private frame and calls two routines:

- r4 = argument; the entry pushes r14 and pr, then uses signed halfword
  offsets from the literal pool (`0x0C0C12D8`/`DA`/`DC`) to place the frame,
  choose one of two argument pointers by testing the frame address against 3,
  and restore the stack on exit;
- it calls the stack-argument routine (0x8C043064, the address in the pool at
  `0x0C0C12E8`) and then the text cursor (0x8C0C1754, with the object in the
  pool at `0x0C0C12E4`) through explicit callbacks.  Both answer in r0.

The first callee is the Group A blocker `call_stack_arg`, but the callback
boundary means this port does not depend on it being native: the boundary
carries the frame pointer, the argument word and the selected pointer
explicitly.  The generated body sets T at the pointer test; the port mirrors
it.

## Evidence

`tests/frame_call_native_replay.c` (`vf3nativeframecall`) runs the generated
translation with a family hook and the native port with callback doubles over
the same RAM.  It compares r0..r7, r14, r15, pr and T, both callbacks'
arguments and continuations, and all RAM.  Three cases cover the aligned and
shifted argument pointers and a deeper frame: **3/3 pass**.

`tests/frame_call_native_mutations.json` has eleven mutations (pool offsets,
the pointer test, both callbacks, their arguments, the frame restore and the
last pop); the gate catches **11/11**.  No captured oracle corpus is used;
the evidence is differential against the generated translation.
