# Native handler list (0x8C0B1B2E)

`src/native/handler_list.c` (`vf3_native_handler_list`) ports the Group B
entry that walks a table of handlers:

- r4 = argument, r5 = list index (clamped to 17, with the clamped value left
  in r5); the table base is held by the pool slot at `0x0C0B1B78` and the
  index selects a sub-table pointer, whose non-null entries are called in
  turn with the saved argument as an explicit callback;
- three saved registers and pr are pushed/popped, and the terminating null
  test leaves T set on exit.

The table is reached through two indirections (pool → base → sub-table).  A
mutation that inverted the loop's null test or dropped its counter increment
would make the port spin forever, so those are not in the gate; the gate
instead covers the bounds, strides, indirection and callback effect.

## Evidence

`tests/handler_list_native_replay.c` (`vf3nativehandlerlist`) runs the
generated translation with a family hook and the native port with a callback
double over the same RAM.  It compares r0..r7, r12..r17, every handler call's
argument and continuation, and all RAM.  Five cases cover empty, one/two
handlers, a non-zero index and the clamp: **5/5 pass**.

`tests/handler_list_native_mutations.json` has ten mutations (the clamp, both
strides, both indirections, the callback, the argument, the counter seed and
the last pop); the gate catches **10/10**.  No captured oracle corpus is
used; the evidence is differential against the generated translation.
