# Native node query (0x8C053CA4)

`src/native/node_query.c` (`vf3_native_node_query`) ports the Group B leaf
that asks two handlers about the current node.  The index is looked up as a
word in the table whose base is held directly by the pool slot at
`0x0C053D44`; the two handler pointers come from `0x0C053D48` and
`0x0C053D4C`.  The first handler answers a pointer to a status byte, the
second a pointer to a flags word.  The answer is 1 only when the status byte
is non-zero and the flags word carries bit 1.  The two calls are explicit
callbacks; their continuations carry the mirror of the caller's pr.

## Evidence

`tests/(node_query_native_replay.c)` (`vf3nativenodequery`) runs the generated
translation with a family hook and the native port with callback doubles over
the same RAM image.  It compares r0..r7, r14, r15, pr and T, the callback
counts, nodes and continuations, and the whole RAM window.  Five cases cover
active, status-clear, flags-clear, index-three and 0x8C-mirror runs: **5/5
pass**.

`tests/node_query_native_mutations.json` has nine mutations (index stride,
table indirection, mirror rule, both T bits, flags mask, answer, pr pop and a
skipped callback); the gate catches **9/9**.  The first version of the fixture
seeded the node at the pointer word instead of the table base, so the
index-three case was vacuous — the stride mutation exposed it, and the
fixture now reads through the pool slot exactly as the guest does.

No captured oracle corpus is used; the evidence is differential against the
generated translation.
