# Native id-byte submit (0x8C0A045C)

`src/native/id_bytes_submit.c` (`vf3_native_id_bytes_submit`) ports the Group B
entry that stamps four id bytes into a request block and submits it:

- r4 = value, r5 = key; a word stamper (0x8C0C66C8) answers a word written
  big-endian to block +0x8C..+0x8F (the block's base is held by the pool slot
  at `0x0C0A05D8`), then three byte stampers (0x8C0C66B8) overwrite +0x8C,
  +0x8D and +0x8E with the answers for key, key+1 and key+2, and +0x8F is
  cleared;
- the five saved words (r14, r13, r12, pr and the frame value) are popped in
  the guest's order, and the routine tail-transfers to 0x8C0C11F4 with
  r4 = ((value + 12) << 7) | 28, r5 = block + 0x8C and r6 = 1;
- all five callees are explicit callbacks.  The router serves `fifth_adapter`,
  whose continuations use the fixed `0x0c` form.

Because the three byte stampers overwrite +0x8C..+0x8E, the big-endian shifts
that produce those bytes are unobservable in the differential - only the
cleared +0x8F is left from the word store.  The mutation list therefore
targets the clear, not the shifts, and the getter of the word routine's
address is also unobservable (r3 is overwritten before the call).

## Evidence

`tests/id_bytes_submit_native_replay.c` (`vf3nativeidbytes`) runs the generated
translation with a family hook and the native port with callback doubles over
the same RAM.  It compares r0..r7, r12..r17, all five callbacks'
arguments/continuations, and all RAM.  Three cases cover an ordinary value, a
negative value and a zero word: **3/3 pass**.

`tests/id_bytes_submit_native_mutations.json` has twelve mutations (block and
clear offsets, byte arguments, a skipped callback, request flags/shift, value
offset and the tail); the gate catches **12/12**.  No captured oracle corpus is
used; the evidence is differential against the generated translation.
