# Native display list walker (0x8C048260)

Native port: `src/native/display_list.c` (`vf3_native_display_list`).
Readable spec: `src/fight/display_list.c`.  Reference for the differential:
the generated translation, run through `vf3_matrix_family` with the
store-queue model on (`vf3_sq_model`).  Replay: `tests/display_list_native_replay.c`
(`vf3nativedisplaylist`).  Gate: `tests/display_list_native_mutations.json`.

## What the port does

It walks a list of nodes, each a polygon-header word (pcw), three header words,
a bounding sphere and a payload.  Per node it transforms the sphere centre
through XMTRX, tests it against the depth limit and four side planes, and either
skips it (drawing the sprite only when the header asks for one) or stages the
sprite and walks the node's strips.  Output goes to the store queue of the
node's list; the per-list cursors live in the table behind `0x0C16CA08`.

Changes against the readable, all deliberate:

- **Strips go through the hook.**  A strip transformer or a -2/-3 node handler
  is called through `a->call` with the register contract of the readable
  `call_strip`.  A target the hook does not map returns 0 (fail closed).  The
  beyond-the-limit arm with neither bit 3 nor bit 4 set is also a fail-closed
  return: the readable says "the original spins forever here".
- **The store queue is in the aim struct.**  `vf3_native_aim` gained `sq_buf`,
  `sq_qacr`, `sq_model`, `ta_flush` and `ta_ctx` (`motion_aim.h`).
  `vf3_aim_store32` and `vf3_aim_pref` (`aim_math.c`) mirror the reference's
  `vf3_matrix_write` and `vf3_matrix_pref`.  With `sq_model` off (the default)
  nothing changes for the other ports.
- **FTRV accumulates in double.** The sphere-centre transform now follows the
  reference's double-precision dot and rounds once under FPSCR. The separate
  `vf3nativedisplayftrv` differential compares 40,000 finite vectors and 40,000
  unrestricted bit-pattern vectors over both supported rounding modes with DN
  both enabled and disabled. It does not establish all NaN and denormal cases.

## Contract

Compared by the replay: the return value, r4..r15, PR, FR8..FR10 and
FR12..FR15, and every byte of the RAM window (the output lists are in RAM, so
the store-queue flushes are checked).

Deliberately not compared:

- **FR11.**  FR8..FR11 are caller-saved under the SH-4 ABI.  The generated code
  writes FR11 all over the walk (the centre's w, a radius, scratch values), and
  its final value is not a value the walker promises.  Modelling it would mean
  reproducing the generated code's scratch use, which is not the contract.
- **FPSCR.SZ set.**  The readable port returns 0 for it, which the native port
  follows.  The generated translation runs anyway, so the two disagree by
  design.  Those cases are not in the fixtures.

## Gate result

500 fixtures (0 to 3 strips per node in most nodes, 1 to 6 nodes, culled
and visible, sprites, selectors k = -1, 0, 3, 5, 8, 9, the far-plane straddle,
model scale 1 or 2). The last 100 emphasize selector 40; the test asserts that
the reference actually dispatches to that arm. All 500 match the generated
reference. When a random list contains an unclipped strip and a sphere
straddles the far limit, its limit is moved out to prevent the original's
intentional infinite loop; straddles without strips are still represented.

Both sides keep their store queues across cases, so the replay clears them at
the start of every case (`vf3_sq_reset()` in matrix_family.c for the reference,
a memset of `sq_buf`/`sq_qacr` for the native).  Without the reset, a case that
stops early leaves a different queue, and the next case flushes its stale words.

**Recovered reference arms.** The older generated lit body did not serve two
arms reached by the fixtures, `0x0C0488A0` (case 13) and `0x0C048894`
(case 80). `display_light_recovery_adapter.c` translates the complete lighting
jump table from the original image; the three older generated adapters now
hand its branch targets to the router. Its 133 recorded instructions match the
image (`python tools/check_adapter_image.py src/fight/display_light_recovery_adapter.c`).
The replay now fails on any reference failure instead of skipping these cases.
The handoffs must be retained when regenerating those older adapters.

The mutation gate runs 14 mutations, all caught (`tests/display_list_native_mutations.json`).
Twenty were written in all.  The two strip-dependent ones, `sprite_flag_inverted`
(the staged sprite) and `table_write_dropped` (the strip-end cursor write), are
now in the gate: the strip fixtures make them observable.  The remaining six
left out are paths the replay still cannot observe: r8, FR15 and FR12..14 are
only read by the strip transformers and restored at return, and
`k_zero_branch` ends in the same state.

## Open gap: strips

Status of the three steps:

1. **Done: the strip ports write through the store helper.**  `strip_light`,
   `quad_strip`, `strip_vertex_lit` and `tri_strip` call `vf3_aim_store32`.
   Their own replays pass (strip_light, quad_strip, strip_vertex_lit,
   tri_strip, submit_object re-run after the change).  The lit strip also
   prefetches each completed block.
2. **Done: strip fixtures.**  Nodes carry 0 to 3 strips (count word, vertex
   records, trailer), so the hook's strip dispatch and the lit arms run in the
   replay, including selector 40 in the directed portion of the fixture set.
3. **Ported with limits:** `poly_clip_walk` (0x8C0488E0), 0x8C048D60 and the
   -2/-3 handlers 0x8C049080 and 0x8C0499E0 each have a separate native port,
   differential test and mutation gate. Their remaining evidence gaps are in
   `docs/re/native_poly_clip_walk.md` and `docs/re/native_display_list_branches.md`.
   The native quad and vertex-lit strips now also flush completed store-queue
   blocks. Their tests compare the complete store-queue word streams with the
   readable guest implementation and assert the expected burst counts, as well
   as their existing flat-RAM comparisons. The streams have not been compared
   against an independently recorded emulator tape.

The three strip targets that have native ports (0x8C0487A0, 0x8C048600,
0x8C048F60) can be dispatched to them as they stand.  The walk is mapped and
proved; the strip arms are only as good as the strip ports themselves, each
proved alone.

## Opt-in runtime call site

Setting `VF3_NATIVE_DISPLAY_LIST` enables the native walker in the fight tick's
entry hook. `src/native/display_bridge.c` transfers the register state and routes
PREF and device accesses through the same store-queue model used by the guest.
`vf3nativedisplaytick` runs the hook against the generated reference. The fixtures
include empty -2/-3 nodes.

The entry was also captured from the retained `vf3_7.state` fight state, with
exit boundary `0x8C048596` and entry-relative SP 0. `vf3nativedisplayreal` runs
three complete pairs through the opt-in runtime with no unowned calls or
out-of-window accesses and compares all RAM, r4..r15 and the return against the
capture. Each TA stream is byte-identical to the readable runtime's output;
that comparison is not an independently recorded hardware TA tape. The test
uses the captured return as the stop PC so the saved PR on the stack matches.
Four additional retained states (8, 10, 12, and 14) each yield three complete
walker entry/exit pairs; all 12 also pass this recorded-RAM and register check.
They were captured with `tools/display_tick_campaign.py --kind display --name
display_walk_campaign <state paths...>`. Together with state 7 this provides 15
complete pairs across five states, rather than a complete fight replay.
Capture and replay commands:

```text
python tools/tick_capture.py 0x8c048260 --state extract/analysis/front_to_fight_capture_20261107_v1/data/vf3_7.state --frames 240 --pairs 3 --name display_real --exitpc 0x8c048596 --exitsp 0 --timeout 600
build/vf3nativedisplayreal.exe extract/analysis/golden_display_real_vf3_7.bin
```

The switch remains opt-in pending broader real-data and full-fight coverage,
and coverage beyond the finite prefixes of the nonterminating polygon-walk fixtures.

A full-tick capture from the same state reaches the new walker 170 times.
`vf3nativetickdisplayab` compares the completed readable and opt-in runs: all
54 saved register words, all RAM, the stop status and 122,552 TA words match.
Both complete with no unowned calls or out-of-window accesses. When run with
the captured return PC, both have the same 1,098 byte differences from the
recorded emulator RAM; the readable and native results match each other, but
this does not establish a bit-exact whole-tick match to the emulator. Prior
notes in `oracle_recomp.md` describe timer and interrupt differences in similar
comparisons, though the 1,098 bytes have not been fully classified here.
`vf3nativetickdisplayab <capture> --recorded` repeats the comparison at the
recorded return and fails on any recorded RAM difference, printing its clusters
and sample entry/runtime/recorded bytes. Of the 1,098 differences, 1,093 are
bytes unchanged from entry in both runtime paths but changed in the recording;
the other five changed in both. This narrows the investigation but does not
identify the cause.

The first run of this capture stopped at `0x0C0559B4` in both modes. The call
at `0x0C0A76AA` targets `0x0C0558A0`, which was missing from the runtime's
call-target inventory. The generated body hands off at `0x0C0559B4`, so the
dispatcher must treat `0x0C0558A0` as a complete call and resume its handoff.
The runtime now explicitly recognizes that target. Capture and comparison:

```text
python tools/tick_capture.py 0x8c09616a --state extract/analysis/front_to_fight_capture_20261107_v1/data/vf3_7.state --frames 300 --pairs 4 --name tick_real_native_display --exitpc 0x8c0961a0 --exitsp -4 --timeout 600
build/vf3nativetickdisplayab.exe extract/analysis/golden_tick_real_native_display_vf3_7.bin
```

The reusable `tools/display_tick_campaign.py` repeats the capture and the
readable/native comparison on additional retained fight states. States 5, 8,
and 12 matched, with respectively 169, 99, and 203 native walker calls. States
10 and 14 also matched, with 270 and 116 calls. States 8 and 14
have complete entry/exit captures; states 5, 10, and 12 have an entry only. States 6
and 13 did not produce a full-RAM entry in 300 frames, so the campaign reports
failure for those states rather than counting them as matches; states 9, 11,
and 15 likewise yielded no entry. These comparisons
are between the two runtime paths. For state 8 the recorded exit also differs:
1,439 RAM bytes, including 791 changed only by the runtime and 180 changed by
both sides to different values. The wider runtime-versus-emulator discrepancy
remains open.
