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
- `vf3nativeringprobe --st0c <golden_extract output>` also matches both probes
  from ST0C state 12 against the full captured actor RAM window. It uses the
  real `ST0C.CLI` mesh and the original point index table. Capture with
  `tools/watch/stage_surface.txt`.
- A 1,201-field replay of ST0C state 12 with the same watch file and
  `tools/vf3_play_pose_capture.txt` observed ring-point writes from
  `0x8C0CA6F6` and `0x8C0CAC0E`. Both actors' `+0x1890` values were `4`.
  Their observed `+0` writes kept the `0x04000000` bit clear, and the round
  decision at `0x8C098C62` never ran. The sample measures the normal surface
  path while the actors stay inside. The transition still needs a capture
  that crosses the boundary and reaches the decision routine.
- ST0C state 47 uses actor kinds 0 and 7 (Akira and Wolf). The same
  1,201-field replay captured six probes, three per actor. All six full
  0x4800-byte actor windows match `vf3nativeringprobe --st0c`. This run also
  kept the defeat bit clear and did not enter `0x8C098C62`.

  ```powershell
  python tools/flycast_capture.py --state tools/emu/flycast-build/data/vf3_47.state `
    --play tools/vf3_play_pose_capture.txt --watch tools/watch/stage_surface.txt --ram-pairs 48 `
    --out extract/analysis/st0c_round_transition_s47
  python tools/golden_extract.py extract/analysis/st0c_round_transition_s47/instruction_trace.bin `
    --out extract/analysis/st0c_round_transition_s47/pairs
  build/vf3nativeringprobe.exe --st0c extract/analysis/st0c_round_transition_s47/pairs
  ```

## Limits

- The standalone fight still needs the retail path from the probe and its
  consumers to the ring-out round transition.
- Double-width (FPSCR.PR/SZ=1) stores are not modelled; the header states PR=SZ=0.
- The callee 0x8C06911C is proved separately by `terrain_probe_native_replay.c`
  and is bridged to the native flip in this test.

## Directed ST0C defeat and round decision

The fall worker beginning at `0x8C0BF4F2` consumes the ring probe word at
actor `+0x1890` and the boundary direction mask at `+0x13D0`. It has separate
paths for the ordinary falling pose and special motion/contact conditions.
In the branch reached through `0x8C0BF6EE`, a nonzero direction mask permits
the wall-band check. On the measured path with contact bit `0x20` clear,
the worker compares attachment row 10's Y with the stage band and checks
the support bit `0x40` of its derived contact byte (`+0x2277`). The band
float at `0x0C10FD04` is exactly 7.5 for ST0C. Scene gates at `0x8C0BF7A0`
and following decide whether the fall can end the round. The accepted
path zeros the loser's health at `0x8C0BF830`, publishes defeat bit
`0x04000000` in actor `+0`, and sets ring-out cause `0x400` at `0x0C29BCCC`.

The directed Flycast runs use ST0C state 47 with the mask and scene gates
seeded at `0x8C0BF50A`. The original resolver gives these results:

| Attachment Y | Contact word | Defeat | Health | Round flag word |
| --- | --- | --- | --- | --- |
| one float below 7.5 | `1` | set | 0 | `0x408` |
| exactly 7.5 | `1` | set | 0 | `0x408` |
| one float above 7.5 | `1` | clear | 201 | `0x8` |
| one float below 7.5 | `4` | clear | 201 | `0x8` |

The resolver replays **15/15** capsule cases. A separate redirected call
to `0x8C098C62` seeds the first actor's defeat word `0x05048001`, zero health
and round flags `0x408` from the accepted fall. It publishes Wolf as the
winner at `0x0C29BE88`, advances his round count, and records cause `1` at
`0x0C29BCDC`. Both decisions replay exactly. The test exposed a bad saved
return address in `vf3sdl`'s round-decision port. The guest's call
continuations now retain the entry mirror, while targets loaded from
literals retain their own addresses. The previous 1,003-case corpus also
passes. Some older synthetic capsule headers name the cached entry while
the instruction stream executes in the low mirror. New exports keep the
executed PC in `.entrypc.bin` so the replay can distinguish them.

Reproduce from the repository root:

```powershell
python tools/st0c_fall_fixture.py tools/emu/flycast-build/data/vf3_47.state `
  --out extract/analysis/st0c_fall_boundary_fixtures
$runs = @('below', 'at', 'above', 'supported') | ForEach-Object {
  '--run', "${_}:tools/emu/flycast-build/data/vf3_47.state:tools/vf3_play_st0c_fall.txt:601:extract/analysis/st0c_fall_boundary_fixtures/$_.patch"
}
python tools/golden_batch.py --name st0c_boundary --watch tools/watch/st0c_fall_decision.txt `
  --out extract/analysis/st0c_fall_boundary_cases --trace-dir extract/analysis/st0c_fall_boundary_runs `
  --emulator tools/emu/oracle/flycast_capsule_extended_v3.exe --capsule --max-samples 4 @runs
build/vf3matrixfamily.exe 0x8c0bf50a extract/analysis/st0c_fall_boundary_cases/f_8c0bf50a.cases
python tools/golden_batch.py --name st0c_round --watch tools/watch/st0c_fall_decision.txt `
  --out extract/analysis/st0c_round_exec_pc_cases --trace-dir extract/analysis/st0c_round_directed_runs `
  --emulator tools/emu/oracle/flycast_capsule_extended_v3.exe --capsule --max-samples 2 `
  --entry-patch tools/oracle/st0c_round_decision.patch --probe-only `
  --run ringout:tools/emu/flycast-build/data/vf3_47.state:tools/vf3_play_st0c_fall.txt:601
build/vf3matrixfamily.exe 0x8c098c62 extract/analysis/st0c_round_exec_pc_cases/f_8c098c62.cases
```

These are directed invocations of the original code. A continuous
player-controlled fall and the standalone game's motion and scene producers
remain open. The measured band alone is insufficient to award a ring-out.
