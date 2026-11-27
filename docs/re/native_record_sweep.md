# Native motion-segment record sweep (0x8C0927E6)

Native port: `src/native/record_sweep.c` (`vf3_native_record_sweep`).
Authority: the generated body (fight_adapters_1.c; readable spec
`src/fight/record_sweep.c`).  The nine per-segment helpers (0x8C0930DE ...
0x8C092C3E) and the pose builder (0x8C09341E) are **not** modelled - the paths
that reach them (segment flags with bit 1 clear, or bit 2 clear after the
budget step) fail closed.  The fixture keeps every segment's flags at 7 (bits
0/1/2 set), so the walk takes the store-flags path (R9 = 88) and none is
reached.

## Contract

- In: r4 = owner record (r13), r5 = second record (r11), r6 = first segment
  (r14), r7 = stored at f+12; the segment budget is the caller's stack arg at
  sp+8 (f+104).
- Each segment's halfword at +0x34 is flags: bit 0 = live (clear -> done), bit 1
  clear -> the helper run, bit 2 clear -> the budget step then a helper.  With
  bits 0/1/2 set the walk decrements the budget, rewrites the flags (unchanged)
  and advances r14 by 88.
- The prologue/epilogue save and restore r9..r14 and pr.

## Evidence

- `tests/record_sweep_native_replay.c` (`vf3nativerecordsweep`): 5 differential
  cases against the generated body through `vf3_matrix_family` (image loaded;
  the segments and records above it, the budget at sp+8): walk-then-done,
  budget 1, budget 4, three live segments with budget 2, first-done.  All match:
  r9..r15, pr, SR.T, the exit PC, the segment RAM and the budget word.
- Mutation gate: `tests/record_sweep_native_mutations.json` (7 entries),
  **7/7 caught**.

## Harness lessons

- The flag bits are easy to invert: bit 0 **clear** = done (live = set), bit 1
  **clear** = run the helpers, bit 2 **clear** = the budget step then a helper.
  The walk needs bits 0/1/2 **set** (flags = 7).
- The store rewrites the flags **unchanged**, so the segment RAM is not an
  observable output - the observable is the **budget word at sp+8** (decremented
  once per walked segment).  The fixture compares it, and uses a case with more
  live segments than the budget so the decrement count (and the stride) change
  it.