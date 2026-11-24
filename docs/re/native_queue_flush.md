# Native queue flush (0x8C03FFD0)

`src/native/queue_flush.c` (`vf3_native_queue_flush`) ports the Group E entry
that primes the store queue and submits staged work:

- the entry primes the queue (0x8C03D260) and falls into the shared body at
  0x8C040010; a negative object word or a zero pointer at +24 returns early;
- otherwise two store-queue control addresses (read from the pool at
  `0x0C0C88`/`8C`) receive the value 12, three staging steps run, a job record
  is filled from the index/table pair at `0x0C0EA390`/`A690` and submitted,
  and the routine tail-transfers to the closing pass;
- all six calls are explicit callbacks.  The reset of r15 to the shared
  body's frame and the r5 job pointer at the submit are part of the contract.

The control "device" addresses are seeded inside the RAM window for the
differential (the guest's real QACR registers live at `0xFF000038/3C`); both
sides see the substituted addresses.  The job record's adjacent words are
seeded with a pattern, or the zero write to +4 is unobservable against zero
RAM and its mutation passes.

## Evidence

`tests/queue_flush_native_replay.c` (`vf3nativequeueflush`) runs the generated
translation with a family hook and the native port with callback doubles over
the same RAM.  It compares r0..r7, r14, r15, pr and T, all six callbacks'
arguments and continuations, and all RAM.  Three cases cover the early-exit
arms and a full flush: **3/3 pass**.

`tests/queue_flush_native_mutations.json` has twelve mutations (both gates,
the control value and its indirection, both staging arguments, both strides,
the submit destination and both final calls); the gate catches **12/12**.
No captured oracle corpus is used; the evidence is differential against the
generated translation.
