# Native loader check dispatch (0x8C034A20)

`src/native/loader_check_dispatch.c` (`vf3_native_loader_check_dispatch`)
ports the Group E loader state check:

- it increments the counter behind the pool word at `0x0C0EA2F8`, reads the
  object behind `0x0C0EA2EC` and its field at +36, and either returns (field
  == 1) or tail-transfers to `0x8C035238`;
- the tail is an explicit callback.  The callee (`loader_dispatch_5238`) has
  no retained native definition yet, but the boundary means this entry does
  not depend on it.

## Evidence

`tests/loader_check_dispatch_native_replay.c` (`vf3nativeloadercheck`) runs
the generated translation with a family hook and the native port with a
callback double over the same RAM.  It compares r0..r4, r15, pr and T, the
callback's argument and continuation, and all RAM.  Four cases cover the
ready return and three not-ready field values: **4/4 pass**.

`tests/loader_check_dispatch_native_mutations.json` has nine mutations (both
pool slots, the load/increment/store, the field offset, both compare senses,
the callback and the T bit); the gate catches **9/9**.  No captured oracle
corpus is used; the evidence is differential against the generated
translation.
