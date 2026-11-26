# Native 2D rotation helper (0x8C09553C)

Native port: `src/native/rot_pair.c` (`vf3_native_rot_pair`).
Authority: the generated body (the away_batch carriers). No readable port exists,
so the reference is the generated body run through `vf3_matrix_family`.

## Contract

- In: r4 = 16-bit angle (sign-extended), r5 = pointer to A, r6 = pointer to B,
  r16 = return address.
- Out: `*r5 = cos*A + sin*B`, `*r6 = cos*B - sin*A`.
  sin is the first lookup (pool 0x0C0956F0 -> 0x0C03A6E0), cos the second
  (pool 0x0C0956F4 -> 0x0C03A140).  Both pool words are little-endian in the image.
- Frame (SZ = 0): S-4 fr15, S-8 r16, S-12 sign-extended angle, S-16 r4,
  S-20 r6, S-24 r5.  The exit restores fr15 and r16 and leaves r15 = S.

Compared by `tests/rot_pair_native_replay.c`: r8..r16, FR12..FR15, the exit PC,
the whole RAM window, and the router's sine/cosine against the native leaves.
r0..r7 and the other FR registers are caller-saved and not compared.

## Evidence

- 12 differential cases (zero, quarter/half/three-quarter turns, generic angles,
  negative wrap, the high mirror bit, both FPSCR rounding modes, and inexact and
  full-mantissa operands): all match.
- Mutation gate: `tests/rot_pair_native_mutations.json` (13 entries), 12 caught.
- Survivor: `fused_mac_split` (the X' fused multiply-add replaced by a rounded
  product plus add).  The fused and split forms differ only when the product's
  rounding changes the stored bit, and none of the 12 fixtures hits that.  It is
  left open rather than counted as caught.  A fixture that does hit it would close it.

## Harness lessons

- The generated sine/cosine read their literal pools from RAM, so the guest side
  must load the image (`extract/exe/1ST_READ.unsc.bin`); a zeroed window makes the
  router return NaN.
- The leaves write dead stack words.  A callee check that shares a RAM buffer with
  the main run corrupts the comparison; each run needs its own buffer.

## Tooling

`tools/mutation_list.py` builds and checks a mutation list from a spec: every old
text must occur exactly once in the port, and no-op mutations are rejected.
