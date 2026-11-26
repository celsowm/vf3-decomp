# Ghidra body-range export vs. the frozen baseline (2026-11-25)

A fresh import of `1ST_READ.unsc.bin` (SuperH4:LE:32:default at 0x8C010000,
Vf3Prologue, then Vf3BodyRanges) gives a body-range CSV that does **not**
match the frozen `function_body_ranges.csv`:

- sizes agree for 2,283 of 2,398 baseline entries; 115 differ; 1,114 extra
  functions appear.
- The frozen file is kept as the authority (decomp_stats.py gates on it).
  The fresh export is saved as `extract/analysis/function_body_ranges_ghidra_2026-11-25.csv`.

## What the 115 differences are

Compared against a capstone reachability walk from each entry
(`tools/readable_reach.py`):

- 46: frozen body == reachable set; Ghidra body is shorter. Ghidra's body
  stops early.
- 64: frozen body is inside the reachable set (the walk over-includes tail
  `bra` targets that both exports exclude); Ghidra is a strict subset of the
  frozen body.
- 2 cases where Ghidra includes code the frozen body does not
  (0x8c0704f4, 0x8c0a1658).
- 3 others.

Set view over all 115: the Ghidra body is a strict subset of the frozen body
in 107 entries, and the frozen body is a strict subset of the Ghidra body in
8.  Overall the fresh export truncates bodies. The clearest case is 0x8c03ca00:
the `jsr @r3` at 0x8c03ca06 has an FPU delay slot (`fmov.s fr4,@r15` at
0x8c03ca08), and Ghidra has no instruction at 0x8c03ca0a, so the body ends
there. The import log's `Pcode error ... Program does not contain referenced
instruction` lines show the same kind of gap, but none of those addresses
fall inside the mismatched bodies, so they are not the cause.

## Attempts to fix the export

- `tools/gscripts/Vf3CallReturnFix.java` sets `FlowOverride.CALL_RETURN` on
  every jsr/bsr and disassembles the return points.  The listing gets the
  instructions, but the functions recreated with `CreateFunctionCmd` still end
  at the call: the body computation does not honour the override.  Result: 477
  of 2,398 sizes agree.  Not used.

## What is used instead

The off-baseline readable ports (ledger rows `ported-readable`) are sized with
`tools/readable_reach.py`: a control-flow walk over the image with capstone,
stopping at other function entries.  Against the frozen baseline it agrees
exactly on 2,368 of 2,398 entries (98.7%).  The 123 ports are sized with it
(8,116 B; 57 confirmed by Ghidra, 1 by hand, 65 rule only); the method column of each row says so.

Known misses (88): padding or literal pools that decode as code, large
jump-table bodies, and blocks shared between functions outside the baseline.  Following
extract/analysis/braf_tables.csv made the match worse (2,304), so it is not used.

## Structural check of the 123 off-baseline sizes

`tools/readable_verify.py` checks every word of an entry's hull that the walk did not
reach: it must be a literal the body reads, or `nop` padding.  106 of the 123 pass.
The other 17 have inline data or a jump table inside the hull (float constants,
`bra` tables behind a `braf`, e.g. 0x8c047ea0): the walk leaves those words out, which
is also what the frozen baseline does (17 of the 20 baseline entries with a `braf`
match without following the table).  Two entries need the far block rule:
0x8c09d670 and 0x8c055e00 carry a block only they reach, and it is counted.

## Current rule (2026-11-25, later)

The walk treats an undecodable delay slot as the end of the path, and a block that
another baseline entry also reaches (gap <= 8 B) goes to the entry nearest to it, as in
the frozen export.  2,368 of 2,398 baseline entries (98.7%) match; the 30 misses are
stub tables whose bodies run into literal pools (0x8c058780..94, 0x8c0477a4 family,
0x8c0673a8, 0x8c0782ea).  Baseline entries that share no words with another entry match in 2,287 of 2,294 cases (99.7%);
the shared-word classes
are where misses concentrate, and the 8 off-baseline ports with shared words were
checked against the Ghidra body one by one (0x8c048600, 0x8c039fd0 and 0x8c04a320 take the
Ghidra size).

The 30 baseline entries the rule misses are listed in tools/readable_reach_exceptions.txt and take their frozen body, so `readable_reach.py --check` reports 2,398 of 2,398.  The exceptions are all baseline entries; none of the 123 off-baseline sizes depends on them.

## Ghidra with the call-return fix, to a fixed point

`Vf3CallReturnFix.java` now repeats (override every jsr/bsr/bsrf as CALL_RETURN, disassemble the
return points that have no instruction) until no new instruction appears (5 rounds, 81 return
points), then recreates the 2,398 baseline functions plus the 185 readable entries the baseline
lacks (VF3_ENTRIES).  For the 123 off-baseline `ported-readable` rows this body has exactly the
size in the ledger (123 of 123; 120 identical word for word, and the other 3 -- 0x8c048600,
0x8c039fd0, 0x8c0488e0 -- were already set from Ghidra).  On the 2,398 baseline entries the same
run matches the frozen file in only 471 cases (it owns shared blocks differently), so the frozen
file stays the authority for the baseline; the run is the independent measurement for the
entries it does not cover.  Output: extract/analysis/function_body_ranges_callreturn.csv.
