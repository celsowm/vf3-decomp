# Native fight-state resolver (0x8C08E68C)

Native port: `src/native/state_resolve.c` (`vf3_native_state_resolve`).
Authority: the generated body (fight_adapters_1.c, listed with
`tools/adapter_body.py 0x8c08e68c --span 0x272`).  The readable spec
(`src/fight/state_resolve.c`) is oracle-proven (192/192 and 256/256,
`tests/state_resolve_oracle.c`); the native port is a faithful transcription of
it into the native shape.

## Contract

- In: r4 = the output struct, r15 = the entry stack pointer.
- The two records are picked from the tables the pool names
  (0x0C08E764 -> 0x0C29BB84, 0x0C08E768 -> 0x0C29BCC4): the output struct's flag
  word (its word 48) chooses the row (0x40 -> the second table's row 452, 0x80 /
  0x100 -> row 456, none -> the first table's entry at 16), and the second record
  follows the first.
- A handful of words (6340, 0x48, 0x4c, 6660, the halfword 0x3e) are copied into
  the output struct, and one 3-float vector per record is resolved out of three
  sources (the record's own words at 0x10, the words at the pool's 1072, the
  words at the pool's 496); the third component is always negated.
- The correction helper is **0x8C09553C = the native `vf3_native_rot_pair`**
  (the pool words 0x0C08E858 / 0x0C08E90C hold it).  It is called with
  r4 = the negated halfword at the record's 5268, r5 = the private frame, r6 =
  frame+4, r16 = the continuation; it writes the correction into the frame's
  first and fourth words, which the body adds to the vector.
- Out: the two corrected vectors in the output struct, r8..r15 and pr restored,
  the guest's return address in pr.

## Evidence

- `tests/state_resolve_native_replay.c` (`vf3nativestateresolve`): 20
  differential cases against the generated body run through
  `vf3_matrix_family` with the **real** helper chain (the generated rot_pair and
  its sine/cosine leaves, reading the 1ST_READ image).  The fixture lays the two
  tables, the two records and the output struct above the loaded image and reuses
  the readable test's scenarios (record choice, vector source, correction and its
  negation).  All match: r8..r15, pr, FR12..FR15, the exit PC, the out-of-window
  counter and the whole RAM window.
- Mutation gate: `tests/state_resolve_native_mutations.json` (13 entries, built
  by `tools/mutation_list.py`), **13/13 caught** with
  `python tools/mutate.py --port src/native/state_resolve.c --exe
  build/vf3nativestateresolve.exe --mutations
  tests/state_resolve_native_mutations.json --target vf3nativestateresolve
  --keep-going`.

## Harness lessons

- **The native FR bank must be seeded from the guest's, not zeroed.**  The
  prologue saves FR12..FR15 and the epilogue restores them, so the compared
  FR12..FR15 at exit are the *initial* values; the guest starts with the test's
  `0x76543210+i` pattern and a zeroed native bank diverged by exactly those four
  registers (and the stack slot they are saved to).
- **The exit SR.T is the correction helper's leftover, not this body's.**  When
  the second record's correction runs, the last thing to touch SR.T is the
  helper's sine/cosine leaves (an internal `cmp/ge` / `tst` over a leftover
  register), so the native port - which calls the native leaves that do not model
  SR.T - leaves a different T there.  The test compares SR.T only when the second
  correction did **not** run; the helper-leftover T is the leaves' contract, the
  same reason `tests/rot_pair_native_replay.c` does not compare SR.  Making the
  native sine/cosine leaves reproduce SR.T is a follow-up on the `sin_cos` entry.
- The pool, the two tables and the records live in RAM (the pool is ROM in the
  image), so the fixture loads `extract/exe/1ST_READ.unsc.bin` and the generated
  helper chain reads its own pools from it - a zeroed window makes the router
  return NaN.