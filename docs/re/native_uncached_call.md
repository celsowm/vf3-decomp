# Native uncached-mirror call (0x8C011984)

`src/native/uncached_call.c` (`vf3_native_uncached_call`) is the native port
of the Group A entry whose readable port is described in
`docs/re/uncached_call.md`.

## Contract and dynamic boundary

The guest adds a base in r3 to an offset in r0, ORs the mask word at
`0x0C011A78` (0xA0000000 in the image) into the result and calls that address
through the uncached mirror.  The answer is 1 for a non-zero callee r0 and 0
for zero; T ends up set exactly when the answer is zero.  The `mov #1,r0` is
the `rts`'s delay slot, not the plain `bt`'s.  The registry declares
`B(0)|B(2)|B(3)|B(15)|B(16)|B(17)`.

The target is computed at run time, so the native port takes an explicit
callback (`vf3_native_uncached_handler`).  It is called with `a->pr` set to
the guest's continuation (written with the run's code base) and with the two
native alias words set to the mirror the callee was jumped to; the handler
leaves the answer in `a->r[0]`.  No handler means the dynamic edge stays
unresolved and the native call fails closed.  The caller sets
`vf3_native_call_alias` / `_pc` before the hand-off, mirroring the generated
module's `vf3_matrix_call_alias` words.

## Evidence

`tests/uncached_call_native_replay.c` (`vf3nativeuncached`) runs the same
callback double on both sides: a family hook for the generated translation
and a native handler for the port.  It compares the declared registers, the
callee's view (target, continuation and alias words), the exit state and both
RAM windows over one flat image.  Five cases cover a non-zero and a zero
answer, the 0x8C and 0xAC mirrors and a negative offset: **5/5 pass**.

`tests/uncached_call_native_mutations.json` has eleven mutations (mask slot,
add/OR, T, answer, pr push/pop, continuation, alias, mask register and base
selection).  The gate run is pending while the repository-wide mutation audit
is in progress.

## Limitations

The callback is a test double; linking it to the real guest-family caller is
integration work (milestone M5), not part of this proof.  No captured oracle
corpus is used here; the evidence is differential against the generated
translation, as with the existing readable test.
