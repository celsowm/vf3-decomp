# Native scene link (0x8C0B1A46)

`src/native/scene_link.c` (`vf3_native_scene_link`) ports the Group B entry
that runs one scene pass and advances the caller's cursor:

- r4 = object, r5 = node, r6 = cursor pointer, r7 = pass argument, and the
  caller's stack word holds the mode;
- setup (0x8C03C4F0), the shared pass (0x8C03BD80), the mode's field hook
  (0x8C0A7662), an optional node pass (0x8C0A76EC) and the closing pass
  (0x8C03C4A0) are five explicit callbacks;
- modes 1/5/9/14/17 use a field offset (0x70 for mode 1, pool halfwords at
  `0x0C0B1AA2`/`A4`/`A6`/`A8` for the others); other modes run the node pass
  when the node's record is non-zero;
- the cursor advance is a second mode switch (store node+48, reload and store,
  step the +44 link, reload only, or leave it), and the function returns the
  node pointer after popping r14/r13/r12/r11/pr.

The generated body sets T at every mode comparison; the port mirrors that so
the caller's T bit matches.  The fixture needs distinct object fields for each
mode offset and a cursor distinct from the node, or the offset and reload
mutations are vacuous.

## Evidence

`tests/scene_link_native_replay.c` (`vf3nativescenelink`) runs the generated
translation with a family hook and the native port with callback doubles over
the same RAM.  It compares r0..r17, all five callbacks' arguments and
continuations, and all RAM.  Nine cases cover every mode and the node-pass
arm: **9/9 pass**.

`tests/scene_link_native_mutations.json` has eleven mutations (field offsets,
two callbacks, three cursor actions, the close, the result and the last pop);
the gate catches **11/11**.  No captured oracle corpus is used; the evidence
is differential against the generated translation.
