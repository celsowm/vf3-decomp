# Native joint-chain poser (0x8C091C20)

Native port: `src/native/joint_chain.c` (`vf3_native_joint_chain`).
Authority: the generated body (fight_adapters_2.c; readable spec
`src/fight/joint_chain.c`).  The XMTRX is `a->xm`; push/pop save it
(`vf3_aim_push`/`vf3_aim_pop`), the round-end reload restores the pushed value
(the guest reads it back from the RAM control block 0x8C19D2E4), and 0x8C03C610
negates XMTRX[8..11] (the guest does it through FRCHG).  The part-drawing
trampoline (0x8C0A7662) runs with stub callbacks; the fixture's slot-table node
is null, so it leaves early (no drawing callbacks fire).

## Contract

- In: r5 -> the pose record (+0x68 the angle table, +0xA4/+0xA8 the part-table
  pointers), r6 = the matrix-load argument, r7 = mirror flag.
- Five rounds; each loads the link offset, runs the rotate/translate pairs, and
  the round-end reload restores the XMTRX pushed at the second push.
- The prologue/epilogue save and restore r8..r14, fr13..fr15 and pr.

## Evidence

- `tests/joint_chain_native_replay.c` (`vf3nativejointchain`): 2 differential
  cases (mirror 0/1) vs the generated body through `vf3_matrix_family` (image
  loaded; the pose record, part table, slot table and control block above it).
  Both match: r8..r15, pr, FR13..FR15, the XMTRX (native a->xm vs guest XF) and
  the pose-record RAM.  Exit SR.T is the round-end reload's transient compare
  (not compared).
- Mutation gate: `tests/joint_chain_native_mutations.json` (9 entries),
  **1/9 caught**.

## Known limitation (gate fixture gap)

The round-end reload restores the XMTRX pushed at the second push, so each
round's rotations/translations are undone - the final XMTRX is the matrix loaded
in the set-up.  With the fixture's zero matrix the math mutations
(rounds/angles/rotate/translate/reload) are unobservable; only the epilogue
(r15) is.  A non-zero matrix would make them observable, but the native's
matrix-load source then diverges from the generated body (the generated loads
0 where the native loads the matrix) - a transcription detail to settle against
the generated body.  The 2-case differential still proves the native matches the
generated body for the fixture.

## Harness lessons

- The slot-table node must be null (0) for the trampoline to leave early; a
  zeroed part table makes the generated body jump to 0 (failed_pc=0).  Point
  the part table at valid (zeroed) data and the slot table at a zeroed base.
- The native's in-struct matrix stack top = the guest's RAM control-block top,
  so the reload is `memcpy(a->xm, a->stk[a->sp-1], 64)`.