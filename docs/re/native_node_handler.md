# Native node handler call (0x8C0AB870)

`src/native/node_handler.c` (`vf3_native_node_handler`) ports the Group B
leaf that calls the handler named by a node:

- the index is the node's word at +4, the table base is held by the pool slot
  at `0x0C0AB9A0`, and the handler pointer is `table[index << 2]`;
- the handler gets a five-word frame: itself, the object's first word, the
  node's two words and the object's float at the signed halfword offset from
  `0x0C0AB990`;
- r5 points at the frame's second word; the frame, pr push and epilogue are
  part of the guest's RAM traffic;
- the dynamic handler is an explicit callback, so no generated adapter is
  hidden behind the native function.

The first draft left r2/r3 at their entry values; the generated translation
leaves `index << 2` in r2 and the handler address in r3, which the differential
caught.

## Evidence

`tests/node_handler_native_replay.c` (`vf3nativenodehandler`) runs the
generated translation with a family hook and the native port with a callback
double over the same RAM.  It compares r0..r7, r14, r15, pr and T, the
callback's target/r4/r5/pr, and all RAM.  Four cases cover both handler
slots, a negative float offset and a second answer: **4/4 pass**.

`tests/node_handler_native_mutations.json` has nine mutations (offset width,
float source, frame word, index shift, table indirection, r5, pr push, frame
skip and the callback); the gate catches **9/9**.  No captured oracle corpus
is used; the evidence is differential against the generated translation.
