# Native ring probe (0x8C0CA6C6)

Native port: `src/native/ring_probe.c` (`vf3_native_ring_probe`).
Readable authority: `src/fight/ring_probe.c`. Generated body: `eighth_adapters`.

## Contract

Per-frame summary of 13 ring points around a fighter record (r4).

- The record's float pair at +0x430/+0x438 is looked up through the mirrored-z
  terrain flip 0x8C06911C; the triple it returns lands at f+4..f+12, with f = sp0-64.
  The answer word goes to +0x1890.
- Mode is the low nibble of the byte at 0x0C29B880:
  - 15: one code per point of the 13-index list at 0x0C0EA1B0, stored at
    +0x185C[index]: 0x4000 when x*x + z*z > 64.0, else 0x4004.
  - 4 or 1: 7-index list at 0x0C0EA1DA, summed, scaled by 0.125.
  - other: 13-index list at 0x0C0EA1B0, summed, scaled by 1/14.
- The summed triple goes to +0x224C/+0x2250/+0x2254. SR.T is 1 on exit.

Compared: r8..r16, fr12..fr15, SR.T, exit PC and the whole RAM window.
Not compared: r0..r7 and the other FR registers (caller-saved).

## Call structure

The callee 0x8C06911C saves r11..r14 in its frame, so the caller must set
r11 (the call target), r12 (point index) and r13 (remaining count) before
each loop lookup. Without them the RAM at sp0-0x50/-0x4C differs
(mutations `callee_target_r11_dropped`, `callee_r12_index_dropped`).

## Readable port corrections

Found by the three-way test (native == generated == readable):

- The pr save slot at sp0-48 stores pr raw, as the generated body does.
  The readable port had masked it.
- The readable exit now sets SR.T = 1, as the generated body does on every path.

The earlier suspicion of a sign inversion in probe mode was wrong:
`GT(4,5)` means F5 > F4, and the generated body agrees.

## Evidence

- `tests/ring_probe_native_replay.c`: 36 cases, all match
  (`build/vf3nativeringprobe.exe`). The fixture seeds the record's slot area with
  distinct values and places points across the 64..80 band so that both
  threshold and stride mutations are visible.
- `tests/ring_probe_native_mutations.json`: 16/16 caught by `tools/mutate.py`.

## Limits

- No captured oracle leg for this entry.
- No runtime call site; integration is unverified.
- Double-width (FPSCR.PR/SZ=1) stores are not modelled; the header states PR=SZ=0.
- The callee 0x8C06911C is proved separately by `terrain_probe_native_replay.c`
  and is bridged to the native flip in this test.
