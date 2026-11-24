# Native byte sink (0x8C04B952)

`src/native/byte_sink.c` (`vf3_native_byte_sink`) ports the Group B entry that
pushes a run of bytes into an output descriptor:

- r4 = source bytes, r5 = count, r6 = descriptor (+0 mode, +4 destination or
  context, +8 running total, +12 per-byte sink);
- mode 1 copies the whole run with one block-copy callback (0x8C043018) and
  advances the destination and total by the count; any other mode with a
  positive count calls the per-byte sink with a sign-extended byte, advancing
  the total, and stops early on a -1 answer;
- five saved registers and pr are pushed in the guest's order and popped in
  the epilogue; the two callees are explicit callbacks.

The fixture initially seeded the copy routine's address instead of the pool
slot at `0x0C04B9E0` that names it, so the generated side never reached the
callback; the differential exposed it.  A signed first byte (`0xFE`) is kept
in the fixture so the sign extension the guest performs is observable.

## Evidence

`tests/byte_sink_native_replay.c` (`vf3nativebytesink`) runs the generated
translation with a family hook and the native port with callback doubles
operating on each side's own RAM.  It compares r0..r7, r11..r17, the callback
counts/arguments/results and all RAM.  Six cases cover block copy, empty
block, per-byte, signed byte, early stop and a non-positive count: **6/6
pass**.

`tests/byte_sink_native_mutations.json` has eleven mutations (mode, count,
both advances, both callbacks, early stop, total increment, loop bound, sign
extension and the last pop); the gate catches **11/11**.  No captured oracle
corpus is used; the evidence is differential against the generated
translation.
