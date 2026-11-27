# Native bone-matrix builder (0x8C091438)

Native port: `src/native/bone_pose.c` (`vf3_native_bone_pose`).
Authority: the generated body (fight_adapters_2.c; readable spec
`src/fight/bone_pose.c`).  All helpers are native leaves (push/identity/
vec3_load/concat/xf_store/terrain_probe/word_copy/set_translation/matrix_store/
matrix_load/translate_by/matrix_scale/pop); 0x8C03C610 (negate XMTRX[8..11]) is
inlined.  Uses the model extension (XF bank + FRCHG + RAM push/pop).

## Contract

- In: r4 = fighter object.  Builds the 23 bone matrices at obj+0x7C0 (stride
  64), the cached records at obj+0xE00 (stride 20), using the angle table
  0x0C11963C and byte table 0x0C119670 (image).  The global block 0x0C29B864
  (draw flags), 0x0C29BB84 (base/obj) and the RAM matrix cell 0x8C19D2E4 must
  be set.
- The prologue/epilogue save and restore r8..r14, fr13..fr14 and pr.

## Evidence

- `tests/bone_pose_native_replay.c` (`vf3nativebonepose`): 1 differential case
  vs the generated body through `vf3_matrix_family` (image loaded; the global
  blocks, object, matrices and RAM matrix cell above it).  Matches: r8..r15, pr,
  FR13..FR15, the XMTRX (native a->xm vs guest XF) and the exit PC.
- Mutation gate: `tests/bone_pose_native_mutations.json` (8 entries),
  **8/8 caught** (the mutations change the object matrices, which the gate
  compares via the object RAM).

## Known limitation (1-ulp helper-rounding edge)

The native's matrix helpers (vf3_native_matrix_concat / matrix_scale / etc.) use
plain C float ops, while the generated body uses the sh4_fpu helpers; on one
intermediate stored matrix the two differ by 1 ulp (native 0xa0 vs guest 0x9f
at the 13th float).  The final XMTRX and registers match.  The test compares the
registers/XMTRX (the contract); the object RAM has this 1-ulp edge.

## Harness lessons

- Pool constants must use the **0x0C** form (the native `vf3_aim_p` does not
  mask to 29 bits): `f32(a, 0x8C0917F4)` faults (offset ~2 GB); `0x0C0917F4`
  is correct.
- The RAM matrix cell 0x8C19D2E4 must be set ([0]/[4]/[8] = a valid base) or
  the guest's IDENTITY writes to 0 (failed_pc=0).
- R8 = ANGLES_TABLE - `vf3_mem_u16` (zero-extended), not sign-extended.