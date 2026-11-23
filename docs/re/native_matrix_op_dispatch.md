# Native matrix-op dispatchers (0x8C035CE8 / 0x8C035C60)

`src/native/matrix_op_dispatch.c` ports the two Group A dynamic dispatchers:

- `vf3_native_matrix_op_dispatch` — 0x8C035CE8, the node's `+0x50` word,
- `vf3_native_matrix_op_dispatch_38` — 0x8C035C60, the node's `+0x38` word.

## Contract

The word at `0x0C035D60` is the address of the node pointer.  A null node
sets T, answers `r0 = 0`, pops r14 (the `rts` delay slot) and returns through
pr.  Otherwise the dispatcher sets `r0` to its own slot, reads the operation
pointer from `node + slot`, restores r14 in the jump's delay slot and tail
transfers to the operation with pr unchanged.  The generated module switches
on 18 literal targets; all are served natively: the 17 registered matrix
leaves plus the unregistered 0x8C03C610 leaf (`frchg; fneg FR8..FR11;
frchg; rts`, which negates XF8..XF11).  An unknown target is **not** silently
accepted: the native function returns 0 so the dynamic edge stays visible.

The registry declares `B(0)|B(3)|B(14)|B(15)|B(16)|B(17)`; these are exactly
the registers the differential compares, along with XMTRX and the whole RAM
window.

## Evidence

`tests/matrix_op_dispatch_native_replay.c` (`vf3nativeopdispatch`) runs the
native dispatchers and the retained generated translation over the same RAM
fixture.  Eleven cases cover both slots, a null node, distinct slot values, a
relocated pointer word (to catch a hard-coded global), the negate leaf,
matrix_store, matrix_load and an unknown target.  **11/11 cases pass**; the
unknown-target case asserts the native side refuses the target.  The
per-operation `target_in_r0` flag is needed because matrix_store's generated
body leaves the destination in r0 while the other leaves leave the operation
address.

`tests/matrix_op_dispatch_native_mutations.json` changes ten observable
decisions or effects.  The two tempting r14-restore mutations are absent: the
prologue pushes the entry value of r14 and the exercised leaves never clobber
it, so removing either pop leaves the same register and the same RAM word —
documented as equivalent, not counted as caught.  The intended run is:

```
python tools/mutate.py --port src/native/matrix_op_dispatch.c \
  --exe build/vf3nativeopdispatch.exe \
  --mutations tests/matrix_op_dispatch_native_mutations.json \
  --target vf3nativeopdispatch --keep-going
```

## Limitations

Four of the 18 operation targets (matrix_identity, the negate leaf,
matrix_store and matrix_load) are exercised by the differential fixture so
far; the other native leaves
are individually proved by their own tests, but the dispatcher-to-leaf wiring
for those targets is not yet covered.  No captured oracle corpus is used; the
evidence is differential against the generated translation.
