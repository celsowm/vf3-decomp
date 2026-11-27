# Native fighter slot refresh (0x8C0B1550)

Native port: `src/native/fighter_refresh.c` (`vf3_native_fighter_refresh`).
Authority: the generated body (fight_adapters_2.c; readable spec
`src/fight/fighter_refresh.c`).  The gate 0x8C0C6742 is inlined (it reads the
active word at 0x0C29B864 + 0x1CC).  The main body - the mode promotion, the 18
attach slots (0x8C091C20 and the 0x8C0B1xxx resolvers) and the 15 effect slots -
is **not** modelled: the active-word non-zero path fails closed.  The fixture
keeps the active word zero, so the routine leaves after the prologue.

## Contract

- In: r4 = flag word pointer, r5 = fighter record (r14).
- The gate 0x8C0C6742 reads `r0 = [0x0C29B864 + 0x1CC]`; r0 == 0 -> leave.
- The prologue writes r14..r8 at sp0-4..sp0-28, **pr0 unmasked** at sp0-32, and
  the frame setup words (f+4 = r4, f+12 = 0x0C2A0974, f = 0x0C29BCC4); the
  epilogue pops them and restores r8..r14/pr, leaving r15 = sp0.

## Evidence

- `tests/fighter_refresh_native_replay.c` (`vf3nativefighterrefresh`): 2
  differential cases against the generated body through `vf3_matrix_family`
  (image loaded; the global block above it): inactive (active word 0) and
  inactive with a guard word at the mutated offset.  Both match: r8..r15, pr,
  SR.T, the exit PC and the frame/save region.
- Mutation gate: `tests/fighter_refresh_native_mutations.json` (6 entries),
  **6/6 caught**.

## Known limitation

This is an **early-out** port: the main body (the modes, the attach/effect slot
walks, the non-native 0x8C091C20 / 0x8C0B1xxx helpers) is not modelled.  A full
port needs those helpers (joint_chain 0x8C091C20 among them) and the GBR /
function-table model.  The prologue/epilogue and the gate are fully covered.

## Harness lessons

- The generated writes **pr0 unmasked** at sp0-32 (the readable's
  `(pr0 & 0x0FFFFFFF) | 0x8C000000` is the same value for a 0x0C pr, but the
  generated stores pr0 directly).
- A mutation of the gate's offset is only observable if the word at the mutated
  offset is non-zero - the fixture plants a guard there.