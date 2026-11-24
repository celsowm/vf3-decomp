# Native loader dispatch 5238 (0x8C035238)

`src/native/loader_dispatch_5238.c` (`vf3_native_loader_dispatch_5238`) ports
the loader virtual dispatch:

- it pushes pr, follows the loader object pointer through the pool word at
  `0x0C03548C` (pool -> holder -> object), reads the vtable at object+20 and
  calls its slot +64;
- the continuation reads object+40 and either returns or tail-transfers to
  `0x8C034852`.  Both calls are explicit callbacks.

**Limitation**: the tail target `0x8C034852` is the entry of a long separate
body (register save plus further loader work).  The generated side continues
into it, so it cannot be replayed as a single callback boundary with the
current harness.  The differential covers the return arm; the tail arm is
modelled but not differentially evidenced.

## Evidence

`tests/loader_dispatch_5238_native_replay.c` (`vf3nativeloaderdispatch`) runs
the generated translation with a family hook and the native port with a
callback double over the same RAM.  It compares r0..r3, r15, pr and T, the
callback's argument and continuation, and all RAM: **1/1 pass**.

`tests/loader_dispatch_5238_native_mutations.json` has nine mutations (both
pool indirections, both offsets, the callback, the frame push/pop and both
tests); the gate catches **9/9**.  No captured oracle corpus is used; the
evidence is differential against the generated translation.
