# Native node pass (0x8C0A76EC)

`src/native/node_pass.c` (`vf3_native_node_pass`) ports the Group B entry that
runs the scene pass for one list node:

- r4 = node, FR4 = scale; the node's word at +4 is the record, whose bit 0
  closes the pass at once and whose zero value skips the record handling;
- the pass setup (0x8C03C4F0), scene setup (0x8C03C1C0) and pass (0x8C03E8C0)
  run first; a scale under 1.0 sends the record to 0x8C055BA0 (with FR4 set
  from the frame), otherwise a mask from the pool at `0x0C0A7834` sends a
  kinded record to the handler in the next slot (`0x0C0A7838`);
- the pass ends with a tail transfer to 0x8C03C4A0 with r4 = 1.  All six
  calls are explicit callbacks, r14/pr are pushed and popped, and the scale
  is written to and read back from the frame as the guest does.

Two fixture details mattered: the generated `FR(n)` lives in the state's
`v[21+n]` (not the XF region), and the kind mask and its handler occupy two
adjacent pool slots.  The generated body sets T at the closed-node and kind
tests; the port reproduces both.

## Evidence

`tests/node_pass_native_replay.c` (`vf3nativenodepass`) runs the generated
translation with a family hook and the native port with callback doubles over
the same RAM.  It compares r0..r17, all FR registers, every callback's
argument and continuation, and all RAM.  Five cases cover the closed node, a
zero record, the scaled path, a kinded record and the plain path: **5/5
pass**.

`tests/node_pass_native_mutations.json` has eleven mutations (both record
tests, the scale compare and source, the kind mask/test, both record
callbacks, the frame scale and the tail); the gate catches **11/11**.  No
captured oracle corpus is used; the evidence is differential against the
generated translation.
