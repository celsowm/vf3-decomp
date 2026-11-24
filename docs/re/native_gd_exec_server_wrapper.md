# Native GD exec-server wrapper (0x8C0434C8)

`src/native/gd_exec_server_wrapper.c` (`vf3_native_gd_exec_server_wrapper`)
ports the Group E service wrapper:

- it pushes pr, calls the exec-server stub named by the pool word at
  `0x0C0434F4`, pops pr and forces r0 = 1 in the return's delay slot;
- the stub is an explicit callback, so the BIOS/exec-server side effect is a
  boundary rather than a hidden adapter.

## Evidence

`tests/gd_exec_server_wrapper_native_replay.c` (`vf3nativegdexec`) runs the
generated translation with a family hook and the native port with a callback
double over the same RAM.  It compares r0..r5, r15, pr and T, the callback's
argument and continuation, and all RAM.  Three stub answers (0, 7 and −1) are
covered: **3/3 pass**.

`tests/gd_exec_server_wrapper_native_mutations.json` has eight mutations
(callee indirection, both result paths, the popped pr, the frame, the callback,
the pushed pr and the continuation); the gate catches **8/8**.  No captured
oracle corpus is used; the evidence is differential against the generated
translation.
