# Native 63-channel animation sampler (0x8C09D670)

Native port: `src/native/anim_channels.c` (`vf3_native_anim_channels`).
Authority: the generated body (away_batch18_adapter; readable spec
`src/fight/anim_channels.c`).  The only reachable helper is FINISH 0x8C09D408
(`vf3_native_negate_run`); the wide 16-bit-key copy (0x8C09D838) is a tail-call
taken only when the frame length exceeds 255 and is not modelled (the captured
fights never reach it - the entry sets SR.T and returns).

## Contract

- In: r4 = animation object, r5 -> the output-float cursor cell, r6 = time
  (1/256 units).
- The record at obj+0x1D00 is `{ u8 *stream @0, u8 *key_counts @4, float *data
  @8, u8 type[63] @12 }`.  Each of the 63 channels yields one float at the
  output cursor (which advances by 4):
  - type 0: 0.0
  - type 1: the next float of the data stream
  - type 2: keyed, linear - `v[i] + (v[i+1]-v[i])*(t-t0)/(t1-t0)`
  - type 3+: keyed, cubic Hermite - data is triples (value, tangent in, tangent
    out) per key.
- The FP arithmetic is FPSCR-rounded (bit 0 = toward zero, as `vf3_fpu_binary`);
  FR width is four (FPSCR.SZ = 0).  The prologue/epilogue save and restore
  r8/r9/r11/r12/r13/r14 and pr.

## Evidence

- `tests/anim_channels_native_replay.c` (`vf3nativeanimchannels`): 8
  differential cases against the generated body through `vf3_matrix_family`
  (image loaded): all type 0, all type 1 (t=0 and t=5), linear type 2 (t=15 and
  t=10), cubic type 3 hit (t=2560, t=5120) and cubic miss (t=2816).  All match:
  r8..r15, pr, FR4..FR11, SR.T, the out-of-window counter and the output buffer
  / object record / anim record / cursor cell RAM.
- Mutation gate: `tests/anim_channels_native_mutations.json` (10 entries),
  **10/10 caught**.

## Harness lessons

- The literal-pool constants `LIT_SCALE`/`LIT_MINUS_ONE` are **0x8C09D830/34**
  in the readable (the 0x8c mirror).  The native `vf3_aim_p` resolves a guest
  address through `ram_base` **without** masking to 29 bits, so a 0x8c constant
  reads ~2 GB past the RAM window and faults.  The native uses the 0x0C form.
- The stream cursor **pre-increments** before the per-channel key count, so the
  fixture's stream[0] is never read - a mutation that drops the pre-increment is
  invisible unless stream[0] differs from stream[1] (the fixture sets stream[0]
  = 0).
- The final cursor store (`w32(cell, out)`) is only observable if the **cell**
  region is in the compared set; the cursor cell is the one place the advanced
  output pointer lands.