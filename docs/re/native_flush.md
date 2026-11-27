# Native stream flush (0x8C04B9AC)

Native port: `src/native/flush.c` (`vf3_native_flush`).  Authority: the generated
body (motion_adapters_0.c).  A call-free leaf: r4 -> the output state
`{ dest, stream, count @8, limit @12 }`; when its first word is 1, a 0 byte is
written at the stream pointer (state+4).  Leaves r0 = the state's first word,
r2 = the stream pointer, r3 = 0, SR.T = (state first word == 1).

This is a helper toward `printf_core` (0x8C04A6C8), which calls it at the end of
every format.  It is not a ledger entry of its own.

## Evidence

- `tests/flush_native_replay.c` (`vf3nativeflush`): 3 differential cases
  (state 1 flush, state 0/2 no flush) vs the generated body - r0/r2/r3, SR.T,
  the exit PC and the RAM (the flushed byte).
- Mutation gate: `tests/flush_native_mutations.json` (6 entries), 6/6 caught.