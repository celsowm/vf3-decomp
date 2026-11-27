# Native record-select wrapper (0x8C08B5AC)

Native port: `src/native/record_select.c` (`vf3_native_record_select`).
Authority: the generated body (fight26_mod.c / fifth_leaf_adapters_1.c; readable
spec `src/fight/misc_wrappers.c`, `vf3_record_select_entry`).  The checker
0x8C08B40C is inlined (it reads the global block 0x0C29B864 and the image
constants at 0x0C08B4FA / 0x0C08B504 / 0x0C08B62A).  The string scan
0x8C08B4DE and the action 0x8C08B430 (matrix + function pointer at 0x0C08B514)
are **not** modelled - the path that reaches them fails closed (returns with the
caller's pr); the fixture keeps the checker returning 1, so neither is reached.

## Contract

- In: r4 = owner record.  The checker reads the global block 0x0C29B864 (word
  at +0 = r4, byte at +9) and the image mask 0x33F03000; it returns 1 when the
  block's word shares no bit with the mask (and the byte at +9 <= 0x20, or the
  0xC00 mask also misses), else 0.
- When the checker returns 0 the record's byte at +16 is compared to 0xFF: equal
  -> done; otherwise the string scan + action run (unmodelled).
- The prologue writes r14 at sp0-4 and **pr0 unmasked** at sp0-8; the epilogue
  pops both and restores r14/pr, leaving r15 = sp0.

## Evidence

- `tests/record_select_native_replay.c` (`vf3nativerecordselect`): 2
  differential cases against the generated body through `vf3_matrix_family`
  (image loaded; the global block and record above it): checker 1 with the
  block byte <= 0x20 and > 0x20.  Both match: r0, r4, r14, r15, pr, SR.T, the
  exit PC and the two dead stack words.
- Mutation gate: `tests/record_select_native_mutations.json` (8 entries),
  **6/8 caught**.

## Known limitation (fixture gap)

The two misses (`r5_gt_branch`, `r4_leftover_zero`) need the checker's r4
(the global-block word) to be non-zero, but a non-zero word that makes the
checker return 0 sends the *guest* into the unmodelled action path (an
out-of-window read at 0x61 in the generated body), so the fixture keeps r4 = 0.
The checker's return-1 logic and the epilogue are fully covered.

## Harness lessons

- The generated epilogue pops pr and r14 from the stack (r16 = [sp0-8], r14 =
  [sp0-4]); the prologue's sp0-8 store is **pr0 unmasked** (the readable's
  `(pr0 & 0x0FFFFFFF) | 0x8C000000` is the same value for a 0x0C pr, but the
  generated writes pr0 directly).
- After the checker the generated does `cmp/eq r0,r0` (SET_T(R0==0)) before the
  byte check, so the exit SR.T is 0 on the checker-1 path and the byte compare's
  T on the checker-0 path.