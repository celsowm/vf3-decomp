# Display-list branch port investigation

All three targets below have native ports with differential and mutation
evidence. The opt-in fight-tick display bridge routes these targets to them;
the ordinary runtime path still uses the existing readable/generated chain.

| Entry | Generated reference | Initial instruction path |
| --- | --- | --- |
| `0x8C048D60` | `device_adapters_0.c` (also `phase1_adapters_0.c` and `vf3_sweep_adapters_0.c`) | If T is set, tail-transfer to `0x8C0480C0`; otherwise save r10, r11 and PR, read a count from r4, and call `0x8C048EC0`. The path then calls the `0x8C048B00` and `0x8C048C20` helpers. |
| `0x8C049080` | `matrix_adapters.c` | Begins with floating-point scaling and conversion, and reads values relative to r4. |
| `0x8C0499E0` | `matrix_adapters.c` | Saves floating-point registers and PR; reads values relative to the incoming stack pointer. |

The entry instructions were decoded from `extract/exe/1ST_READ.unsc.bin` using
`tools/sh4.py`; the first target's T-dependent tail transfer was also checked
against `tools/adapter_dump.py --module device_adapters_0`.

`extract/analysis/phase3_jsr_cap/f_8c048d60.ops.json` exists, but is an opcode
capture, not a fixture with input data. At the start of this work no per-entry
data capture was found for these addresses; the triangle walk now has three
captured cases as described below. The synthetic differentials include the
incoming T flag and tail-call register/PR contract for `0x8C048D60`, and supply
a caller stack frame for `0x8C0499E0`.

## Triangle walk

`src/native/triangle_clip_walk.c` translates `0x8C048D60`, including the six
computed-jump cases. `tests/triangle_clip_walk_native_replay.c` compares 400
fixtures against the translated reference; all 400 completed and matched.
Eight directed fixtures vary vertex positions to exercise each classification;
two additional cases take the T-set tail transfer. The mutation gate catches
12 of 12 mutations, including one in each clipping case, the tail transfer,
and an altered case-six edge. The test invokes existing generated helpers, not
native implementations of them; this synthetic replay is not an integrated
render test.

Three complete triangle-walk entry/exit pairs were subsequently captured from
the retained `vf3_7.state` fight state and checked with
`vf3nativepolyclipreal <capture> --triangle`: the generated walk matches the
recorded exit's general registers, T, return and all RAM, and the native walk
matches the generated walk. Capture command:

```text
python tools/tick_capture.py 0x8c048d60 --state extract/analysis/front_to_fight_capture_20261107_v1/data/vf3_7.state --frames 600 --pairs 3 --name triangle_real --exitpc 0x8c048dd0 --exitsp -4 --timeout 600
```

This evidence covers these three inputs, not every clipping path or a complete
fight scenario. The capture is kept in the gitignored analysis directory.

## Selector -3 node handler

`src/native/display_node_m3.c` ports the dispatch at `0x8C0499E0` and calls
its four strip helpers through the guest-call hook. The differential replay
`tests/display_node_m3_native_replay.c` compares 400 fixtures (eight positive
descriptors and 392 immediate exits) against the generated reference; all
400 complete and match. The positive fixtures reach both ordinary strip helpers
and both depth-clipping helpers. The test compares all general and floating
registers, FPUL, PR, T and RAM. Its mutation gate catches 9 of 9 mutations.

This does not prove the helper bodies as native ports: the replay calls their
generated translations. It also does not establish behavior on arbitrary float
inputs. Setup multiplication uses an exact double intermediate and adjusts for
round-toward-zero; one rounding-sensitive value is covered, but the full range of
special and denormal values is not. FPSCR.SZ is rejected.
The opt-in bridge routes this handler. Direct watch campaigns over retained
states 7, 8, 10, 12, and 14 each produced no entry snapshot in 300 frames, so
none supplies a real-data comparison for the handler.

Controlled Flycast probes now provide three additional, synthetic immediate-exit
specimens for this entry. With FPSCR `0x00040001`, the native entry matches
the recorded registers, XF, FPUL, device tape and captured RAM windows in all
three cases. Three further specimens with FPSCR `0x00140001` match through
the generated fallback: the native implementation does not implement SZ-mode
FMOV. These are synthetic inputs, not the missing real strip data, and do not
exercise the positive-descriptor strip calls.

## Selector -2 node handler

`src/native/display_node_m2.c` ports the dispatch at `0x8C049080`, calling
its four strip helpers through the guest-call hook. The test
`tests/display_node_m2_native_replay.c` compares the generated reference to the
port on synthetic inputs; all 400 fixtures complete and match, including both
depth helper dispatches. The mutation gate catches 8 of 8 mutations. Earlier
fixtures ran into random words after their vertex records and exhausted the
reference budget; zeroing that trailing fixture area gives terminating cases.
The original generated reference lacked the clipping helper's jump table.
`src/fight/display_clip_recovery_adapter.c` recovers all eight slots and their
reachable code from the identity image, and the older adapter now hands those
slots to the router. Eight directed fixtures vary the three vertices across
the near plane; they exercise slots 1 through 6 and both the reference and
native handler complete and match. The test fails if those slots are not
reached. The 195 recovered instruction words match the image and the module
regenerates byte for byte:

```text
python tools/oracle/translate_adapters.py extract/analysis/_empty_caps --watch tools/watch/display_clip_gaps.txt --out extract/analysis/display_clip_regen.c --function vf3_display_clip_recovery --reuse-adapter "src/fight/*.c" --reuse-exclude "src/fight/display_clip_recovery_adapter.c"
python tools/check_adapter_image.py src/fight/display_clip_recovery_adapter.c
build/vf3nativedisplaynodem2.exe
```

This is an image translation, not an independent emulator replay of each
clipping case. The handoff at `P_0c04952a` in `matrix_adapters.c` must be
preserved if that older adapter is regenerated. The float setup needs broader
special-value and rounding coverage. The opt-in display bridge calls this
native handler; direct watch campaigns over retained states 7, 8, 10, 12, and
14 produced no entry snapshot in 300 frames, so there is no real-data capture.

Three controlled Flycast immediate-exit specimens match the native entry with
FPSCR `0x00040001`; three SZ-mode specimens match through the generated
fallback. They do not independently validate the positive-descriptor clipping
paths. The bridge declines the whole native walker before changing state when
SZ is set, so the runtime can dispatch it to the existing implementation; an
individual node call made by the bridge likewise falls back to the generated
handler under SZ. The probes and native oracle replay can be repeated with:

```text
python tools/oracle/isolated_probes.py --watch tools/watch/display_nodes.txt --out extract/analysis/display_node_probes_sz0 --states 28 --frames 120 --max-samples 8 --pointer-fixtures --arena-seeds --timeout 180 --emulator tools/emu/flycast-build/flycast_v3.exe --fpscr 0x40001
build/vf3nativedisplaynodeoracle.exe 0x8c049080 extract/analysis/display_node_probes_sz0/display_node_probes_sz0_8c049080/f_8c049080.cases
build/vf3nativedisplaynodeoracle.exe 0x8c0499e0 extract/analysis/display_node_probes_sz0/display_node_probes_sz0_8c0499e0/f_8c0499e0.cases
```

Omit `--fpscr` and use a separate output directory to record the SZ-mode
specimens from state 28. The capture tool preserves the emulator's default
save state and NVRAM around each run. The replay materializes the captured RAM
windows in a zero-filled 16 MiB map, so it checks the recorded windows but
cannot detect an extra RAM read outside those windows.
