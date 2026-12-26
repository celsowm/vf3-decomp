# VF3tb decomp - progress log

## The game's own sound in engine matches (2026-12-25)

`vf3port` runs `SNDDRV.BIN` with the match's banks and plays the requests of the
retail tick: effects, voices, stage sounds and the stage's music, chosen by the
executable's tables. Not compared with emulator audio yet:
[port_sound](re/port_sound.md).

## Every fighter's moves in vf3port (2026-12-25)

The move task and the command interpreter are readable C and run inside the
original engine, which `vf3port` now uses for all twelve fighters against Pai,
one local memory snapshot each. RAM equals the translation over 7200 frames
with Akira and 2400 with each other fighter. Fixed a selection bug: on the
bottom row the port started a different fighter from the one shown; the labels
of Lion and Taka-Arashi were also swapped. Details: [moves](re/moves.md),
[port_engine](re/port_engine.md).

## The whole CPU AI in readable C (2026-12-25)

Every part of the CPU AI is now readable C, and the original engine inside
`vf3port` calls it in place of the translated CPU task: equal RAM on every one
of 7200 compared frames. Details: [cpu_ai_recon](re/cpu_ai_recon.md).

## Normal Mode ladder in vf3port (2026-12-25)

Nine fights as in retail: eight opponents by lot and then Dural, their costumes,
stages and CPU level, three 30-second rounds, continue after a loss. Matches run
in the original engine from 156 local snapshots (twelve players by thirteen
opponents). The screens between matches are previews; endings, name entry,
and some second-colour headwear are missing. Dural is drawn with her retail
environment-mapped metal texture. Details:
[port_engine](re/port_engine.md).

## One executable: the retail fight tick and CPU AI inside vf3port (2026-12-25)

`vf3port` hands Akira against Pai in Normal Mode to the translated retail tick
(moves, damage, reactions, AI) on its own thread; it needs a local memory
snapshot, so it is not the product, and rounds and the K.O. pause are previews.
The other matches are the port's own fight, now against the retail CPU AI when
`1ST_READ.BIN` is there. The separate `vf3port_engine` program is gone. Details:
[port_engine](re/port_engine.md).

## Retail CPU AI and fight behavior in vf3port (2026-12-24)

The retail CPU decision layer is readable C and can drive the opponent
(`VF3_RETAIL_CPU`, experimental). `vf3port` also gained retail dashes, catches,
strike travel, body push-apart and Pai's P,P,P,back+K with reactions. Most
moves, reactions, guard follow-up, get-up, jump and crouch are still missing,
and nothing was checked in a window. Details: [cpu_ai_recon](re/cpu_ai_recon.md).

## Fight scheduler loop recovered (2026-10-14)

PC-predecessor analysis on `trace_fight1.bin` resolved WHY entry-PC screens
miss the fight-hot unported owners: the trace capsule starts mid-frame,
mid-iteration of the task-VM scheduler loop (`0x8c096170`: table walk over
`0x0c1fe864` records, `jsr` each enabled handler with `r14`=record). The
bytecode interpreter (`0x8c08b476..c4`), the vtable trampoline
(`0x8c0ab870` via image table `0x0c10f414`), the op-thunk bra-table
(`0x8c0786c4`+) and poll owner `0x8c059aea` (86M trace hits) all belong to
this one family. Map + capture consequences:
[fight_scheduler_loop](re/fight_scheduler_loop.md). The Phase-2 campaign
is now well-defined: model the scheduler's table/cursor state, then
fixture-capture through the front-door tick. No coverage credit claimed.

## Fight-trace reachability audit (2026-10-14)

New committed tool `tools/fight_reach.py` scans a vf3trace record stream for
per-owner body-range hits. Against `trace_fight1.bin` (197M records), 26 of
the 853 unported owners execute in real fights (4,334 bytes), the largest
being `0x8c09575c` (1,780 B, 4,627 hits). Crucially, all of them are reached
**mid-body via dispatch-table targets**, never at their Ghidra entry PC —
which is why the fixed entry-PC hit screens reported zero. The audit report
is `extract/analysis/fight_reach_r76.csv` and the queue table + capture-
campaign consequences are in [fight_reach](re/fight_reach.md). No coverage
credit claimed from trace evidence.

## VBR + REIOS services + image fallback: 72.87% (2026-10-14)

Three independent blockers fell during the "leave nothing on the table"
triage:

- The game's VBR is `0x8c00f400` (set by the startup DC init at
  `0x8c01010e`); the `stc vbr` + vbr-relative exception-context leaf at
  `0x8c0370a6` is now modeled in the generated adapters. `0x8c046220`
  (130 B) promotes on the strength of in-corpus REIOS evidence.
- `vf3_matrix_read` serves identity-image bytes for reads outside captured
  windows (code/literal pages; runtime state still OOB) — see
  [reios_exec_server](re/reios_exec_server.md); fixes the leaf-window class
  without touching the byte-exact compare.
- The REIOS gate pointers at `0x8c0000b0..e0` route the REIOS service
  vectors (`0x8c001000` SYSINFO, `0x8c001004` FLASHROM, `0x8c001006` GDROM)
  through dedicated stubs in `vf3_aica_stub_adapter.c`; the legacy adapter
  dispatch escalates only those vectors to the family, everything else
  still fails closed. Each service contract is measured from the captures:
  `SYSINFO_INIT`'s 24-byte record is invariant across corpora, and the
  observed FLASHROM_READ copies the two console-variant bytes.

Regression discipline: the unscoped legacy escalation + a 16-deep family
guard were tried and reverted after they regressed green owners
(`0x8c06f9ac` class) into budget exhaustion; the SYSINFO-service owners
themselves stay unpromoted because their descriptor-flush loops still
diverge from the recorded driver state (`docs/re/reios_exec_server.md`).
Verified C is **316,730 / 434,656 bytes (72.87%)**.

## Generator PR-form fix + menu/sweep batch: 72.71% (2026-10-14)

Root cause found for the `got 0c want 8c` stored-pointer class: the adapter
generator emitted **masked** `pr` return addresses (`r[16]=0x0c…`) while the
original hardware (and the capture shadows) carry the raw `0x8c…` form.
`tools/oracle/translate_adapters.py` now emits the hardware form at bsr/jsr
sites; the rts path already propagates the stored raw value. The `0x8c035da6`
corpus is confirmed internally inconsistent on this convention (same store
recorded masked and raw in different cases) and stays excluded.

A generated batch (`tools/watch/vf3_sweep1.txt`, module
`src/fight/vf3_sweep_adapters*.c`, 32,273 statements) plus the menu module
(`src/fight/tenpp_menu_adapters.c`) replay strictly across all corpora of
**49 previously unported owners (+11,588 B)**, including `0x8c07e294`
(1,256 B × 42 cases), `0x8c05a538` (888 B), `0x8c07dd04` (714 B) and
`0x8c05c4bc` / `0x8c07cbda` (670 B × 48). Verified C is **316,050 /
434,656 bytes (72.71%)**; rigorous accounted 1,652 fns / 329,892 bytes
(75.9%). Full gate: 39 native suites, 1,662 bindings, 418 oracle tool
tests + 2,567 subtests.

The 30 sweep entries that still fail cluster in three documented walls:
REIOS HLE state (8), missing shadow windows (5), mixed 0c/8c corpora (4+),
misc residual paths — see [reios_exec_server](re/reios_exec_server.md).

## GDROM_EXEC_SERVER stub + post-70% rescan (2026-10-14)

The strict replay bench (`tools/replay_scan.py --deep`) re-probed all 134
unported entries that have capture corpora. Owner `0x8c064246` was blocked
at the REIOS vector `0x8C001006` on `GDROM_EXEC_SERVER` (r6=0, r7=2), which
flycast-HLE treats as a no-op on an idle queue; the stub in
`src/fight/vf3_aica_stub_adapter.c` now models it. Trampoline `0x8c0434c8`
(14 B) subsequently replayed strictly across all 1,922 cases in 9 corpora
and was promoted. Verified C is **304,462 / 434,656 (70.05%)**.

The remaining `0x8c064246` failures are the `GET_CMD_STAT` transfer-size
words (REIOS-internal history) and stay excluded; the recorded triage of
that wall, the pointer-canonicalization corpus split, and the unrestorable
shadow-missing capsules is in [reios_exec_server](re/reios_exec_server.md).

## Reach 70% verified C byte coverage (2026-10-13)

Batch replay-scan promotion seals the 70% milestone. `tools/replay_scan.py`
probed every unported baseline entry against every capture corpus;
`tools/promote_replay.py` promoted 168 replay-clean entries (186 ledger rows),
each only after an individual strict re-run with zero skips against its
shadowed corpus, resolving the owning router via `owned_pcs` scans. RAM
shadows are byte-identical regenerations of the recorded capsules
(`tools/regen_ram_shadows.py`).

Verified C address union is **304,448 / 434,656 bytes (70.04%)**: ported
1,492 fns / 305,406 body bytes (70.3%); rigorous accounted (ported+SDK)
1,619 fns / 321,166 bytes (73.9%); 1,627 fns / 322,194 bytes (74.1%)
including trace-executed. The full gate passes on the unchanged build:
39 native suites and 1,612 bindings under `tools/portcheck.py`, plus
418 oracle tool tests and 2,567 subtests.

An aborted same-day attempt on selection/unlock owner `0x8C0C321E` was
screened out before integration (case-hardened outputs, no caller/whole-body
proof); the owner stays excluded per
`tools/oracle/selection_unlock_observable_quarantine_v1.json`.
Ledger: `docs/decomp_status.csv`; dashboard: `docs/coverage.md`.

## Paired replay callback qualified (2026-10-11)

The paired playback callback adds **238 verified C bytes**. Development
matches 109/109 valid cases; independent holdout matches 116/116. Both
execute the whole frozen owner with no skips or incomplete invocations.
Eight original windows prove descriptor predicate, callback load, delay
argument, save stack and return; the installer target is checked against
original image bytes. The unchanged 389-file source freeze precedes
holdout. Two affected bindings, 39 native suites and 257 tool tests pass.
Each campaign excludes nine interruptions and three budget-limited cases.

Verified C is **267,230 / 434,656 (61.48%)**; **15,297 bytes remain to
65%**. See [paired replay callback](re/replay_callback.md).

## Replay record restoration qualified (2026-10-11)

The full replay-record reader adds **348 verified C bytes**. Development
matches 108/108 valid cases; independent holdout matches 116/116. Both
execute the whole frozen owner, with zero skips and no incomplete
invocations. Eight original windows prove both BSR callers, delay
arguments, scene literal, save stack and return. The unchanged 388-file
source freeze precedes holdout. The 50-binding affected/conservative
gate, 39 native suites and 249 tool tests pass. Interrupted and non-RAM
pilots remain pinned without qualification.

Verified C is **266,992 / 434,656 (61.43%)**; **15,535 bytes remain to
65%**. See [replay record restoration](re/replay_record.md).

## Paired history recording qualified (2026-10-11)

The paired history callback adds **96 verified C bytes**. Development and
independent holdout each match 128/128 strict cases with complete owner
execution, zero skips and no rejected specimens. Eight original windows
prove callback installation, the initializer tail, saved return stack,
nested saves and return. The unchanged 387-file source freeze precedes
holdout. The affected binding, 39 native suites and 242 tool tests pass.
The larger playback pilot's exceptions, limits and incomplete invocations
remain pinned without qualification.

Verified C is **266,644 / 434,656 (61.35%)**; **15,883 bytes remain to
65%**. See [history recording](re/history_record.md).

## History-ring scan qualified (2026-10-11)

The history-ring scan adds **176 verified C bytes**. Development and
independent holdout each match 126/126 valid strict cases with complete
owner execution and zero skips. Each retains two interrupted specimens.
Eight original windows prove both BSR callers, zero-count arguments,
saves, pools and returns. The unchanged 386-file source freeze precedes
holdout. Three affected bindings, 39 native suites and 235 tool tests pass.

Verified C is **266,548 / 434,656 (61.32%)**; **15,979 bytes remain to
65%**. See [history scan](re/history_scan.md).

## Replay-history packing qualified (2026-10-11)

Replay-history packing adds **222 verified C bytes**. Development matches
118/118 valid strict cases and independent holdout 120/120, with complete
owner execution and zero skips. Interrupted specimens remain excluded.
Eight final original literal-JSR windows prove stack arguments, saves,
pools and return. The unchanged 385-file source freeze precedes holdout.
The affected binding, 39 native suites and 228 tool tests pass. Incomplete
capture and interrupted caller pilots remain pinned and unqualified.

Verified C is **266,372 / 434,656 (61.28%)**; **16,155 bytes remain to
65%**. See [replay history](re/replay_history.md).

## Five-lane render commands qualified (2026-10-11)

The five-lane command routine adds **370 verified C bytes**. Development
passes 128/128 strict cases and independent holdout 127/127; both execute
the complete body with zero skips. One interrupted holdout remains
excluded. Eight original BSR windows prove the count argument, saves,
literal pools and return. The 384-file source freeze precedes holdout.
The affected binding, 39 native suites and 221 tool tests pass. Owned RAM
command destinations grant no hardware coverage.

Verified C is **266,150 / 434,656 (61.23%)**; **16,377 bytes remain to
65%**. See [render lanes](re/render_lanes.md).

## Settings menu qualified (2026-10-11)

The settings-menu routine adds **640 verified C bytes**. Development and
independent holdout each match 128/128 cases with full owner execution,
zero skips and no rejected specimens. Eight original dispatcher windows
prove scene index 98, the untouched table, saves, cursor tail and return.
The 383-file source freeze and executable precede holdout. Eight affected
bindings, 39 native suites and 214 tool tests pass. Signed selector
boundaries use original ROM pointers; partial-body and non-RAM pilots
remain pinned without qualification.

Verified C is **265,780 / 434,656 (61.15%)**; **16,747 bytes remain to
65%**. See [settings menu](re/settings_menu.md).

## Scene-nine round transition qualified (2026-10-11)

The round-transition routine adds **338 verified C bytes**. Development
matches 128/128 cases and independent holdout 127/127, with full owner
execution and zero skips. One interruption remains excluded. Eight
original dispatcher windows prove the untouched scene table, saves and
return. The 382-file source freeze and executable precede holdout. Eight
affected bindings, 39 native suites and 207 tool tests pass. Owned RAM
audio queue fixtures grant no hardware credit; superseded pilots remain
pinned without whole-body qualification.

Verified C is **265,140 / 434,656 (61.00%)**; **17,387 bytes remain to
65%**. See [round transition](re/round_transition.md).

## Round contact scoring qualified (2026-10-11)

The round-score routine adds **512 verified C bytes**. Development and
independent holdout each match 128/128 cases with full owner execution,
zero skips and no rejected specimens. Eight original literal-JSR windows
prove stack argument setup, saves, MACL preservation and return. The
381-file source freeze and executable precede holdout. The affected
binding, 39 native suites and 200 tool tests pass. The superseded holdout
remains pinned without whole-body qualification.

Verified C is **264,802 / 434,656 (60.92%)**; **17,725 bytes remain to
65%**. See [round scoring](re/round_score.md).

## Contact-history fallback qualified (2026-10-11)

The enabled fallback selector adds **204 verified C bytes**. Development
passes 122/122 valid cases and independent holdout 121/121; both execute
the entire owner without skips. Thirteen interruptions remain excluded.
Eight original BSR windows prove setup, saves, MACL preservation and return.
The unchanged executable's 380-source freeze precedes holdout. Two affected
bindings, 39 native suites and 193 tool tests pass. Incomplete earlier
campaigns remain excluded; the adjacent search's unreachable branch is
documented without credit.

Verified C is **264,290 / 434,656 (60.80%)**; **18,237 bytes remain to
65%**. See [history fallback](re/history_fallback.md).

## Five-entry contact history qualified (2026-10-11)

The complete contact-history updater adds **648 verified C bytes**.
Development passes 126/126 valid cases and fresh holdout 127/127, with full
owner execution and zero skips. Three interruptions remain excluded.
Eight original BSR windows prove setup, saves and return. The accepted
executable's 380-source freeze precedes holdout. The affected binding,
39 native suites and 186 tool tests pass. Superseded development captures
and failed helper candidates remain pinned without credit.

Verified C is **264,086 / 434,656 (60.76%)**; **18,441 bytes remain to
65%**. See [contact history](re/contact_history.md).

## Scene contact initializer qualified (2026-10-11)

The eighteen-slot contact initializer adds **636 verified C bytes**.
Development passes 125/125 valid cases and independent holdout 127/127;
both cover every owner instruction with zero skips. Four interruptions
remain excluded. Eight original BSR caller windows verify the saved prefix,
argument delay slot and matrix-pop tail return. The executable's 379-source
freeze precedes holdout. Four affected bindings, 39 native suites and 179
tool tests pass; the percentage chain and final audit are sealed.

Verified C is **263,438 / 434,656 (60.61%)**; **19,089 bytes remain to
65%**. See [contact initialization](re/contact_init.md).

## Eighteen-entry scene insertion qualified (2026-10-11)

The complete scene-table insertion adds **374 verified bytes**. Development
and independent holdout each pass 127/127 valid cases, cover every owner
instruction and skip none; two retained interruptions remain excluded.
Eight real literal-JSR windows prove the saved prefix and return. The
378-source freeze precedes holdout. The affected binding, 39 native suites
and 172 tool tests pass; the final audit and percentage chain are sealed.

Verified C is **262,802 / 434,656 (60.46%)**; **19,725 bytes remain to
65%**. See [scene insertion](re/scene_insert.md).


## Scene contact frame qualified (2026-10-11)

The complete eighteen-slot scene contact frame adds **458 verified bytes**.
Development passes 125/125 valid cases and independent holdout passes
126/126; both cover every frozen owner instruction with no skips. Five
interruptions remain excluded. Eight actual BSR windows verify the prefix
and return. The corrected executable's 377-source freeze precedes holdout;
the failed FPUL-index candidate remains an excluded diagnostic. Four
related bindings, 39 native suites and 165 tools pass. The final audit and
percentage chain are sealed.

Verified C is **262,428 / 434,656 (60.38%)**; **20,099 bytes remain to
65%**. See [scene contact frame](re/contact_frame.md).



## Aggregation frame qualified (2026-10-11)

The complete frame adds **518 verified bytes** using the existing vector-sum
helper. Expanded development passes 128/128 and fresh acceptance passes
127/127 valid cases, retaining one interruption. Zero/tiny/ordinary vector
norms and signed angle wraparound are covered. Eight actual literal-JSR
windows qualify the saved prefix and argument setup. The 376-source freeze
precedes acceptance; the affected binding, 39 native suites and 158 tools
pass. The final audit and percentage chain are sealed.

Verified C is **261,970 / 434,656 (60.27%)**; **20,557 bytes remain to
65%**. See [aggregation frame](re/aggregate_frame.md). The adjacent
308-byte routine is already credited; its fresh 128-case pilot earns no
extra bytes. The earlier larger 640-byte pilot remains unqualified.


## Two-actor radial wrapper qualified (2026-10-11)

The exact 32-byte scene-mask wrapper now has readable C. Development and
independent acceptance each pass 128/128 cases, covering both two-actor
calls and bypass. The 375-source freeze precedes acceptance. The affected
binding, 39 native suites and 151 tools pass. The qualification proves the
captured uncached standalone invocation; no production callback is claimed.

Verified C is **261,452 / 434,656 (60.15%)**; **21,075 bytes remain to
65%**. See [two-actor wrapper](re/radial_wrapper.md).


## Arena and radial correction qualified (2026-10-11)

Two complete correction owners add **424 verified bytes**. The final
integrated C build passes 252/252 development and 254/254 independent
acceptance cases. Four development and two acceptance interruptions remain
excluded. Twenty-four original caller windows qualify both saved prefixes.
The three affected bindings, 39 native suites and 151 tools pass, with the
374-source freeze and preceding full 60% inventory checkpoint sealed.

Verified C is **261,420 / 434,656 (60.14%)**: **21,107 bytes remain to
65%**. See [arena correction](re/ring_bound.md) and
[radial correction](re/radial_bound.md). Their following 32-byte wrapper
passes 128/128 development cases but remains uncredited until independent
acceptance and its own final gates pass.


## Vector aggregation and full 60% checkpoint (2026-10-11)

Readable vector aggregation adds **386 verified bytes**. Development
passes 128/128 and independent acceptance passes 127/127 valid cases,
with one interruption retained and excluded. Eight real caller windows
qualify the saved prefix and stack arguments. The full **1,378-binding**
inventory, **39 native suites**, and **151 tool tests** pass. The final
372-source compilation audit is sealed.

Verified C is **260,996 / 434,656 (60.05%)**. The full 60% checkpoint is
complete; **21,531 bytes remain to 65%**. See
[vector aggregation](re/vector_sum.md). Two uncredited correction candidates
cover another 424 eligible bytes, and their 32-byte wrapper passes its
separate development pilot; integration and fresh acceptance follow.

## Polygon intersection qualified (2026-10-11)

Readable polygon intersection adds **308 verified bytes** with 128/128
development and 127/127 valid acceptance cases, retaining one interruption.
Sixteen original BSR windows qualify the saved integer/FR prefix and actual
stack-loaded caller arguments. All 11 affected bindings, 39 native suites,
and 130 tool tests pass.

Verified C is **260,610 / 434,656 (59.96%)**, with 1,377 bindings:
**184 bytes to 60%**, **21,917 to 65%**. See
[the sealed polygon proof](re/polygon_hit.md).

## Homogeneous point projection qualified (2026-10-11)

The exact 126-byte projection leaf now uses readable C and the existing
matrix helpers. Both independent original campaigns pass 128/128 and cover
the complete body. The affected binding, 39 native suites and 124 tools pass.
The proof establishes standalone behavior; a production caller is unproven.

Verified C is **260,302 / 434,656 (59.89%)**, with 1,376 bindings:
**492 bytes to 60%**, **22,225 to 65%**. See
[the sealed projection proof](re/project_point.md).

## Clipped vertex output qualified (2026-10-11)

The 254-byte render caller now uses readable reciprocal-depth interpolation
and vertex output, reusing the packed-direction encoder. Both independent
original campaigns pass 128/128 and cover the complete body. The affected
binding, both prior encoder corpora, 39 native suites and 124 tools pass.

Verified C is **260,176 / 434,656 (59.86%)**, with 1,375 bindings:
**618 bytes to 60%**, **22,351 to 65%**. See
[the sealed clipped vertex proof](re/clipped_vertices.md).

## Packed direction qualified (2026-10-11)

The exact 234-byte packed direction leaf now uses readable C, with both
independent original campaigns passing 128/128 and covering the complete
body. Paired floating-register entry mode is qualified; two earlier
incorrect-mode campaigns remain excluded diagnostics. The affected binding,
39 native suites and 124 tool tests pass.

Verified C is **259,922 / 434,656 (59.80%)**, with 1,374 bindings:
**872 bytes to 60%**, **22,605 to 65%**. See
[the sealed packed direction proof](re/packed_direction.md).

## Structured wrapping and inventory eligibility (2026-10-11)

The strict matrix route for hidden helper `0x8c09f6fc` now uses structured
C loops. Development and independent relocated acceptance both pass
128/128 cases and execute the complete 254-byte body. All 28 affected
bindings, 39 native suites and 124 tool checks pass. The selector now
excludes helpers absent from the locked function inventory.

This helper earns **zero percentage credit**: coverage remains
**259,688 / 434,656 (59.75%)**, with 1,373 bindings. The gaps remain
**1,106 bytes to 60%** and **22,839 to 65%**.
See [wrapping evidence and the retained promotion rejection](re/angle_wrap.md).

## Two-axis geometry qualified (2026-10-11)

Readable geometry caller and two intersection helpers add **404 verified
inventory bytes**, bringing C coverage to **259,688 / 434,656 (59.75%)**
with 1,372 bindings. Development passes 128/128; fresh relocated acceptance
passes 127/127 valid cases, retaining and excluding one interruption.
Eight original literal-JSR windows qualify integer/FR saves and return.
All five affected bindings, 39 native suites and 122 tool checks pass.
The gaps are **1,106 bytes to 60%** and **22,839 bytes to 65%**.
See [geometry evidence and diagnostics](re/geometry_angles.md).

## Secondary controller merge qualified (2026-10-10)

Readable packet-word +16 merge adds **64 verified bytes**, bringing C
coverage to **259,284 / 434,656 (59.65%)**, with 1,371 bindings. All selector
branches pass 128 development and 128 independent acceptance cases.
Sixteen original BSR observations qualify the save prefix and return at
four call sites. All 18 affected bindings, 39 native suites and 116 tool
checks pass. The gap to 65% is **23,243 bytes**.
See [secondary controller evidence](re/controller_secondary.md).

## Selected-port getter qualified (2026-10-10)

Readable controller getter adds **32 verified bytes**, bringing C coverage
to **259,220 / 434,656 (59.64%)**, with 1,370 bindings. Both ports and both
status return branches pass 128 development and 128 independent acceptance
cases. All 17 affected bindings, 39 native suites and 110 tool checks pass.
The remaining gap to 65% is **23,307 bytes**.
See [controller getter evidence](re/controller_port.md).

## Controller packet merge qualified (2026-10-10)

Readable full controller merge adds **78 verified bytes**, bringing C coverage
to **259,188 / 434,656 (59.63%)**, with 1,369 bindings. Development and fresh
acceptance each pass 128/128 cases and cover the full frozen owner. Eight
original BSR observations qualify the three-register save prefix and return.
Acceptance uses disjoint saves, changed packet/selector inputs, relocated
stack and the other FPU bank. The 19 affected bindings, all 39 native suites
and all 110 tool checks pass. The remaining gap to 65% is **23,339 bytes**.
See [controller evidence](re/controller_merge.md).

## Complete resource job retirement (2026-10-10)

The opt-in explicit return recorder now preserves complete second ticks.
Readable C follows restored job returns through real retirement and cleanup,
including unsigned counter wrap. Development and fresh relocated acceptance
match the original registers and RAM; interrupted holdouts stay excluded.
Driver development/acceptance each pass 128 cases, and the genuine wrapper
passes eight fresh cases. Coverage remains **59.61%** because whole object
caller qualification and four driver bytes remain missing. A controller-merge pilot and 64-case development set pass and cover its
78-byte frozen owner. An isolated readable C candidate also matches all 64;
eight original BSR observations and six attribution mutation checks prepare
its normal integration and independent acceptance. Final verification passes
**1,368/1,368 bindings**, **39 native suites** and **110 tool checks**.
See [completion evidence](re/task_driver.md).

## Resource task driver and FPU bank fix (2026-10-10)

Pulled merged PR #1 (`52bd8ef`) before continuing. Added the readable resource
task driver and its genuine file-subsystem wrapper, preserving real saved
continuation transfers. Independent original campaigns pass 128 development
and 128 acceptance cases; natural resumes and normal-return pilots also
match. Original wrapper tests exposed and fixed FPSCR register-bank switching
in these full C entries. The object first-yield development and holdout each
match 2/2 original cases; a host continuation scope correctly unwinds SDK
stack restores. The one-shot tool now preserves execution aliases. Four unobserved frozen bytes prevent promotion, so
verified C coverage remains **59.61%**, with no new bytes claimed. Final
verification passes **1,368/1,368 bindings**, **39 native suites** and **104
tool checks** against the frozen version. See
[task driver evidence](re/task_driver.md).

## Motion frame caller qualified (2026-10-10)

Readable full motion descriptor/frame caller adds **188 verified bytes**,
bringing coverage to **259,110 / 434,656 (59.61%)**, +608 from the 65% plan's
start. Development/acceptance pass 109/109 and 118/118 distinct valid native
cases with full frozen-body execution; eight original-only captures verify
both BSR edges and balanced saves/return. Fresh full regression passes all
1,368 bindings, 39 native suites, 104 tool checks and repository gates. Rejected
raw exception probes remain recorded and excluded. See [motion proof](re/motion_frame.md).

## Input caller promotion toward 65% (2026-10-10)

The literal-loaded original JSR now has a verified entry/prefix/return
contract. Fresh disjoint 64-case development and acceptance sets pass every
native/live comparison and execute all 188 frozen bytes; real queue corruption
is rejected. Coverage is **258,922 / 434,656 (59.57%)**, +420 bytes from the
65% plan's start, with 1,367 bindings and 98 passing tool checks. The next
motion-frame pilot exposes an unsupported full entry and remains uncredited.
See [execution toward 65%](re/coverage_65_execution.md).

## Fight caller promotion toward 65% (2026-10-10)

The original scene-table dispatch edge and ordered two-register prefix now
have a narrow verified attribution contract. Sixteen fresh original caller
captures pass, and the existing independent 128-case native/live behavior
proof qualifies the full 232-byte owner. Coverage is **258,734 / 434,656
(59.53%)**, with 1,366 bindings and 91 passing tool checks. Compiled C and
frozen behavior proofs are unchanged. See [execution toward 65%](re/coverage_65_execution.md)
and [the staged plan](re/coverage_65_plan.md).

## Fight audio caller and callback (2026-10-09)

Readable `0x8c099060` now includes its real scene callback and rendering/
registration dependencies. **128/128 live comparisons and native cases** pass,
with independent held-out states, relocated actors and stack, complete execution
of the 232-byte frozen body, and a corruption negative control. Eight pilot
live comparisons also pass; 80 qualification cases execute the real callback
and PVR write. Existing audio dependency corpora, **39 native suites**, **86
tool checks** and the full milestone hash chain pass. The accepted 1,364-binding
baseline is reused; the added uncredited callable brings the inventory to 1,365.
Coverage remains **258,502 / 434,656 (59.47%)**: the unchanged promotion gate
does not accept this table-dispatched entry and two-register prefix. See
[fight audio evidence and remaining scope](re/audio_fight_caller.md).

## Live encoder and audio callers (2026-10-09)

The general encoder now passes **128/128 live and native comparisons** with
independent held-out states and stack, complete body execution and a queue-word
corruption negative control. Readable request and selection-input callers pass
another **68/68 live and native comparisons**. Actor cleanup reuses the shared
encoder, with **8/8 fresh live comparisons** and **256/256 native cases** passing.
All **39 freshly linked native suites** and **86 tool checks** pass.
The accepted 1,363-binding baseline is reused with focused checks of the changed
audio bindings, and an uncredited input pilot brings the inventory to 1,364.
The complete milestone hash chain passes. Coverage stays
**258,502 / 434,656 (59.47%)**: the request owner was already credited and the
input owner still needs formal caller promotion. Further fight/scene callers,
attributed song/reset transitions and standalone ARM/DSP playback remain open.
See [encoder](re/audio_encoder.md) and [caller evidence](re/audio_callers.md).

## Readable general audio encoder (2026-10-09)

The general A0 command encoder now uses readable C, covering parameter packing
and the seven-channel two-request loop. **128 original callable captures**,
**126 distinct native cases** and **8 historical fragment cases** pass with zero skips; the pilot executes
all 226 frozen body bytes. The existing owner was already credited, so coverage
stays **258,502 / 434,656 (59.47%)**. The accepted 1,363-binding baseline is
reused with focused verification of the changed fragment; **39 freshly linked
native suites** and **86 tool checks** pass. General-encoder live C scheduling,
held-out acceptance, song/reset attribution and standalone playback remain open.
See [encoder evidence and scope](re/audio_encoder.md).

## Audio submission and actor cleanup (2026-10-09)

Readable actor cleanup adds **72 unique bytes**, reaching
**258,502 / 434,656 (59.47%)**. Its two disjoint corpora pass **256/256 live
comparisons** and **256/256 native replays**, with relocated acceptance actors
and stack. Submission/style also pass a 32-pair pilot; the existing submission
binding now uses readable C and 26 complete-body cases, without extra credit.
The **1,363-binding** inventory, **39 freshly linked native suites**, **86 tool
tests** and full milestone hash chain pass. A small ARM A0 handoff model matches
nine observed ordered-store sequences; it supplies no ARM/SH-4 coverage credit.
The remaining style/scene callers, attributed song/reset transitions and
standalone ARM/DSP playback remain open. See [audio execution](re/audio_execution.md).

## Audio channel allocation and ARM observation (2026-10-09)

Complete readable C channel allocation adds **786 unique bytes**, reaching
**258,430 / 434,656 (59.46%)**. Both disjoint 128-case corpora pass native and
live-device comparisons, including relocated acceptance stack and real AICA
events. All 1,362 bindings, 39 native checks, 83 tool checks and the full
artifact hash chain pass. ARM observation preserves state/PCM in two states;
complete resident-bank equality identifies BGM_VAN and its active sample slots.
Sound-dependent callers, reset/transition attribution and standalone playback
remain open. See [audio execution](re/audio_execution.md).

## Percentage campaign: readable packed motion command (2026-10-08)

The complete 406-byte motion-transition command passes **4,860 development
and 3,783 independent relocated acceptance cases**, zero skips. Both corpora
execute the full frozen body. New readable C preserves packed decoding,
flag-pair selection, threshold behavior and the real motion dispatcher.
The hash-audited milestone reaches **249,566 / 434,656 (57.42%)**, exceeding
the old target by 38 bytes. The new 65% campaign needs **32,961 more bytes**.
All 43 tool checks pass; integrated checkpoint regression is still due.
See [percentage_campaign.md](re/percentage_campaign.md).

## Percentage campaign: resource and callback milestone (2026-10-08)

Nine independently accepted complete bodies add **406 unique C bytes**,
reaching **249,160 / 434,656 (57.32%)**. Readable C now models callback
selection and two resource helpers (262 bytes); six other roots use existing
owners. Strict replay passes **1,368 development and 4,400 acceptance cases**,
zero skips, with complete bodies and disjoint relocated acceptance inputs.
The milestone hash audit passes. The campaign continues toward **65%**;
the full integrated regression is due at its planned checkpoints.
See [percentage_campaign.md](re/percentage_campaign.md).

## Callable matrix clipping proof (2026-10-07)

Directed original-helper captures close the no-emission exit: **256/256**
development and **256/256** independent relocated acceptance cases pass
strict replay with zero skips against the unchanged immutable executable.
Both corpora execute all **644 helper bytes**, including the entire frozen
**506-byte** body owned by `0x8c04a4c4`. Explicit callable-entry attribution
preserves the frozen inventory and checks two original BSR callers, the
straight entry prefix, image-identical instructions and complete coverage.
The hash-audited promotion adds **506 unique bytes**, reaching
**248,754/434,656**; **774 bytes** remain to the campaign target.
The input planner and attribution checks pass **43** tool tests. The full
repository gate passes **1,281/1,281** bound replays, native tests and final
audits (`verify_all: PASS`).
See [matrix_clip_dispatch.md](re/matrix_clip_dispatch.md) for retained
capture artifacts and reproduction commands.

## Matrix clipping continuation (2026-10-07)

The blocked `0x8c04a4c4` helper now passes **852/852** retained strict cases:
five BRAF destinations and their interpolation paths are translated, and
two-NaN payload selection matches the capture interpreter independent of
compiler allocation. **213,056** FPU checks and **41** campaign-tool tests
pass. Coverage remains **248,248/434,656**: the missing six body bytes require
the real `0x8c04a320` entry's no-emission exit and independent acceptance.
The full repository gate passes **1,280/1,280** bound replays and all native
tests (`verify_all: PASS`), using an immutable replay snapshot.
Fresh captures are held by the existing disk reserve. See
[matrix_clip_dispatch.md](re/matrix_clip_dispatch.md).

## Target continuation checkpoint (2026-10-05)

Twelve independently accepted batches add **80 frozen roots and 9,418 unique C
bytes**, reaching **243,256/434,656 (55.9652%)**. The 249,528-byte campaign
target remains **6,272 bytes away**. Nine sound command roots now have
readable C; other gains include newly verified existing static translations.
All new roots execute complete development bodies and pass independent
acceptance with strict architectural/RAM/device replay and zero skips.
Reusable Python tools cover caller fixtures, parent selection and the
independently audited PVR checkpoint; no infrastructure bytes receive credit.
The expanded full checkpoint passes **1,232/1,232 bindings**, native tests and
31 tool checks against an immutable closure snapshot. Individual strict
development and acceptance gates pass for all 80 newly credited roots.
Additional original development leads receive no credit yet.
See [target_campaign.md](re/target_campaign.md) for immutable proofs and
remaining work. The campaign continues beyond this checkpoint.

## Sixteenth coverage batch — Campaign B (2026-10-03)

- [x] Re-ran the three "wide-input seed extension needed" entries from
  the 14th batch (`0x8c04853a`, `0x8c048480`, `0x8c064246`) with
  `--ramn=4` against 6 scenarios in `extract/analysis/campaign_b_wide4`.
  See `tools/watch/vf3_campaign_b.txt` and the batch's
  `batch_manifest.json`.
- [x] Promoted **`0x8c048480`** (180 B). Strict replay 309/314 dev,
  123/126 holdout, 122/126 fresh. Body cover 132/180 B (73.3 %).
- [x] Held back `0x8c04853a` and `0x8c064246`: dev passes well but
  holdout and fresh strict-replay pass rates stay below the gate.
- [x] Fixed 21 `MISSING-GOLDEN` bindings that broke `portcheck.py`
  (entries already credited; the fix just exercises the strict-replay
  gate). See `tools/fix_miss.py`.
- [x] Fixed `tools/body_cover.py` P1-bit bug (line 57) that masked
  body-cover numbers to 0 % across every corpus.
- [x] Rigorous accounted: 998/2398 (41.6 %) → 999/2398 (41.6 %) fns;
  202,782/434,656 (46.7 %) → 202,962/434,656 (46.7 %) bytes. See
  `docs/re/campaign_b_coverage_batch.md`.

## Fifteenth coverage batch (2026-10-03)

- [x] Generated the broadest adapter yet
  (`src/fight/vf3_ultimate_adapter.c`) covering every non-Phase-3 case
  dir under a single dispatch entry. **5,452 guest statements, 0
  unsupported instructions**.
- [x] Promoted **3 additional leaves** that previously fell through to
  `vf3_matrix_adapter` and rejected. **208 B unique C-byte credit**;
  **62 strict cases**. See `docs/re/fifteenth_coverage_batch.md`.
- [x] Rigorous accounted: 995/2398 (41.5 %) → 998/2398 (41.6 %) fns;
  202,574/434,656 (46.6 %) → 202,782/434,656 (46.7 %) bytes.

## Fourteenth coverage batch (2026-10-03)

- [x] Promoted 28 owned-partial-cover leaves (body cover 7.4–78.9%)
  that pass strict replay end-to-end. **7,020 B unique C-byte credit**;
  **601 strict cases** across dev/holdout/fresh corpora. See
  `docs/re/fourteenth_coverage_batch.md`.
- [x] The capture-driven pool is now exhausted: every owned-partial entry
  with a passing corpus is in the ledger; the 15 remaining failures are
  listed by entry.
- [x] Rigorous accounted: 967/2398 (40.3 %) → 995/2398 (41.5 %) fns;
  195,554/434,656 (45.0 %) → 202,574/434,656 (46.6 %) bytes.

## Thirteenth coverage batch (2026-10-03)

- [x] Generated two more adapter modules
  (`src/fight/vf3_motion_unowned_extra_adapter.c` and
  `src/fight/vf3_fifth_leaf_extra_adapter.c`) from existing captures with
  broader watch lists. Together: **4,776 guest statements, 0 unsupported
  instructions**.
- [x] Promoted **8 additional no-owner partial-cover leaves** (4 + 4 from
  the two new adapters). Total **1,052 B unique C-byte credit**. First
  batch to cross the **45% rigorous-byte threshold**. See
  `docs/re/thirteenth_coverage_batch.md`.
- [x] Rigorous accounted: 959/2398 (40.0 %) → 967/2398 (40.3 %) fns;
  194,502/434,656 (44.7 %) → 195,554/434,656 (45.0 %) bytes.

## Twelve coverage batch (2026-10-03)

- [x] Promoted 29 partial-body-cover leaves (80–99% body cover) that pass
  strict replay end-to-end. **3,534 B unique C-byte credit**;
  **1,297 strict cases** across dev/holdout/fresh corpora. First batch
  to cross the **40% rigorous-function threshold**. See
  `docs/re/twelfth_coverage_batch.md`.
- [x] Rigorous accounted: 930/2398 (38.8 %) → 959/2398 (40.0 %) fns;
  190,968/434,656 (43.9 %) → 194,502/434,656 (44.7 %) bytes.

## Eleventh coverage batch (2026-10-02)

- [x] Generated two new adapter modules
  (`src/fight/vf3_motion_final_adapter.c` and
  `src/fight/vf3_fifth_leaf_unowned_adapter.c`) from the existing capture
  corpora. Together: **8,011 guest statements, 0 unsupported instructions**.
- [x] Promoted **70 additional executed leaves** (38 + 32 from the two new
  adapters). Total **8,870 B unique C-byte credit**. See
  `docs/re/eleventh_coverage_batch.md`.
- [x] Build and portcheck pass: `tools/portcheck.py` succeeds across all 724
  bindings (was 654; +70).
- [x] Rigorous accounted: 860/2398 (35.9 %) → 930/2398 (38.8 %) fns;
  182,098/434,656 (41.9 %) → 190,968/434,656 (43.9 %) bytes.

## Tenth coverage batch (2026-10-02)

- [x] Promoted 65 additional executed leaves that already had adapter
  dispatch (next/device/fifth/phase1/fifth_leaf/eighth/seventh/seventh_c3/
  motion/fight) but no oracle binding. Each entry was replayed under
  `VF3_STRICT_REPLAY=1`; **2,335 strict cases** across dev/holdout/fresh
  corpora. See `docs/re/tenth_coverage_batch.md`.
- [x] Build and portcheck pass: `tools/portcheck.py` succeeds across all 654
  bindings (was 589; +65).
- [x] Rigorous accounted: 797/2398 (33.2 %) → 860/2398 (35.9 %) fns;
  177,952/434,656 (40.9 %) → 182,098/434,656 (41.9 %) bytes;
  verified C address union 136,958 B → 141,626 B.

## Ninth coverage batch (2026-10-02)

- [x] Promoted 9 additional executed leaves that were already owned by
  existing adapters (`fifth_adapters.c`, `motion_adapters.c`,
  `fight_adapters.c`, `device_adapters.c`, `phase1_adapters.c`,
  `matrix_adapters.c`) but had no oracle binding. Each entry was replayed
  under `VF3_STRICT_REPLAY=1`; **366 strict cases** across dev/holdout/fresh
  corpora. See `docs/re/ninth_coverage_batch.md`.
- [x] Build and portcheck pass: `tools/portcheck.py` succeeds across all 589
  bindings (was 580; +9).
- [x] Rigorous accounted: 788/2398 (32.9 %) → 797/2398 (33.2 %) fns;
  176,958/434,656 (40.7 %) → 177,952/434,656 (40.9 %) bytes;
  verified C address union 135,964 B → 136,958 B.

## Eighth coverage batch (2026-10-02)

- [x] Added 10 baseline invocation ports under the new
  `src/fight/eighth_adapters.c` kernel. Each entry was captured with the
  V6 strict invocation capsule format and replayed under
  `VF3_STRICT_REPLAY=1` with full registers/banked/XF/FPUL/GBR/return-PC/
  touched-RAM/device-tape equality; 1,376 strict cases across dev/holdout/
  fresh corpora (572 dev + 389 holdout + 415 fresh). See
  `docs/re/eighth_coverage_batch.md`.
- [x] Promoted 32 additional executed leaves that were already owned by
  existing adapters (`fifth_leaf_adapters.c`, `fifth_adapters.c`,
  `device_adapters.c`, `next_adapters.c`, `motion_adapters.c`,
  `fight_adapters.c`, `matrix_adapters.c`, `c788.c`) but had no oracle
  binding. Each was re-tied to its dev/holdout/fresh cases with ≥64 cases
  per scenario; >2,500 strict invocation cases.
- [x] Build and portcheck pass: `tools/portcheck.py` succeeds across all
  580 bindings; 544 matrix-family invocations verified under strict replay.
- [x] Rigorous accounted: 765/2398 (31.9 %) → 788/2398 (32.9 %) fns;
  170,450/434,656 (39.2 %) → 176,958/434,656 (40.7 %) bytes;
  verified C address union 129,456 B → 135,964 B.

## Motion, task and callback batch (2026-09-30)

- [x] Added 56 baseline invocation ports. Verified C union increases
  **48,220 -> 69,300 (+21,080 bytes)**, exceeding the 20,000-byte target and
  reaching **15.94%**. Combined C+SDK accounting is **438/2,398 functions**
  and **111,512 bytes (25.7%)**, excluding trace-only observations.
- [x] All 57 strict bindings pass **28,501 distinct complete cases**, with
  at least 64 cases and two independent state/input scenarios per binding.
  Full registers/XF/FPUL/GBR/return-PC/RAM, zero skips and zero OOB accesses.
- [x] Reused existing adapter modules, resolved original callback tables and
  added a readable motion-record initializer. Five previously blocked callers
  now pass their earlier and new cases. Sixteen new captures plus 13 reused
  runs preserve all shutdown and rejected-specimen accounting.
- [x] Fresh acceptance finds no failures among selected ports. Regeneration
  reproduces all five adapter sources. Unit checks and corpus hash audit pass.
  The complete verification gate passes, including all historical bindings.
  See [motion batch](re/motion_batch.md) for evidence and remaining exclusions.

## Fight worker and shared-helper batch (2026-09-29)

- [x] Added 36 baseline invocation ports. Verified C union increases
  **28,538 -> 48,220 (+19,682 bytes)**, exceeding the 15,000-byte target and
  reaching **11.09%** of the frozen denominator. Combined C+SDK count is
  **383/2,398**; SDK attribution contributes no new C-byte credit.
- [x] All 55 strict bindings pass **18,523 cases** with zero skips and OOB
  accesses. At least 64 distinct cases and two state/input scenarios per entry.
- [x] Replaced the incomplete mesh worker claim with a complete invocation
  port: **414/414 PASS** using actual cell-table and linked-record reads.
  Shared angle and mesh algorithms are C; caller adapters retain per-PC labels.
- [x] Thirteen captures, fresh held-out states, source regeneration, hash audits,
  unit checks and the full verification gate pass. Known failing callbacks,
  context switching and the insufficiently sampled large worker remain
  uncredited. See [fight batch](re/fight_batch.md).

## Matrix, pose and vector batch (2026-09-29)

- [x] Added 36 baseline C invocation ports through shared matrix/vector
  algorithms and static caller adapters. Unique verified C bytes increase
  **16,822 -> 28,538 (+11,716)**, exceeding the 10,000-byte batch target.
- [x] All 59 strict bindings pass **9,314 cases**, comparing full registers,
  XF/FPUL/GBR, return PC and touched RAM, with zero skips and out-of-bounds reads.
  Existing regressions and the complete verification gate pass.
- [x] Registered 21 verified off-baseline helpers without additional byte credit.
  Withheld `0x8C072B50` because a rare context-switch path fails. Caller adapters
  retain per-PC labels and still need high-level restructuring. Evidence and
  limitations: [matrix batch](re/matrix_batch.md).

## Batch pipeline milestone (2026-09-29)

- [x] Invocation-ID capture with sparse touched RAM, XF, FPUL and GBR;
  interrupted/device-dependent/overflow samples are rejected and unfinished
  invocations are accounted separately. Eight capture-integrity checks pass.
- [x] General FSCA/FSRRA/FIPR/FTRV arithmetic: 212,992 isolated opcode cases
  match across six FPSCR modes. Five vector ports no longer use finite
  normalization catalogs; existing replay bindings pass.
- [x] Exported real Ghidra body ranges for union coverage. Starting C source
  union is **16,822 bytes**; generated code and SDK attribution get no new
  C credit without a strict replay binding. See `docs/re/batch_pipeline.md`.

## Coverage increment (2026-09-29, twelfth)
- [x] Closed baseline `0x8C070CF0` (208 B) across four observed branch
  boundaries. All 128 chronological register+RAM cases pass, including ten
  normalization calls using a finite observed FSRRA scale table. Coverage is
  now **310/2,398 (12.9%)**, leaving 220 functions to the 530-function floor.
  Details: `docs/re/fvecnorm070cf0.md`.

## Coverage increment (2026-09-29, eleventh)
- [x] Closed baseline `0x8C07030C` (208 B) across two tail-transfer routes
  and the normalization transfer. All 128 chronological register+RAM cases
  pass. The 20 captured normalization calls use a finite observed FSRRA scale
  catalog; unknown norms are rejected. Coverage is now **309/2,398 (12.9%)**,
  leaving 221 functions to the 530-function floor. Details:
  `docs/re/fvecnorm07030c.md`.

## Coverage increment (2026-09-29, tenth)
- [x] Closed baseline `0x8C070120` (206 B) through two observed tail transfers
  and the end of its inventory fragment. All 128 chronological register+RAM
  cases pass; the unobserved `0x8C0701C8` branch is rejected by the model.
  Rigorous coverage is now **308/2,398 (12.8%)**, leaving 222 functions to the
  530-function floor. Details: `docs/re/fvecnorm070120.md`.

## Coverage increment (2026-09-29, ninth)
- [x] Closed baseline `0x8C070A84` (208 B) across four observed transfer
  sites. All 128 chronological register+RAM cases pass, including seven
  captured in-place normalization calls; the finite scale catalog rejects
  unobserved normalization inputs. Rigorous coverage is now
  **307/2,398 (12.8%)**, leaving 223 functions to the 530-function floor.
  Details: `docs/re/coverage_roadmap.md`.

## Coverage increment (2026-09-29, eighth)
- [x] Closed baseline `0x8C0708B0` (208 B) at all four observed transfer
  boundaries. The 64 chronological register+RAM cases pass across six windows;
  four captured FSRRA inputs use exact oracle results, and unknown inputs fail
  closed. Rigorous coverage is now **306/2,398 (12.8%)**, leaving 224 functions
  to the 530-function floor. Details: `docs/re/fvecmix2_tail.md`.

## Coverage increment (2026-09-29, seventh)
- [x] Ported baseline `0x8C09D452` (46 B) at its C6C0 tail-transfer boundary.
  The shared FSCA/FTRV kernels replay against captured XF sidecars; all 512
  paired register+RAM+XF wrapper cases pass. Rigorous coverage is now
  **305/2,398 (12.7%)**, leaving 225 functions to the 530-function floor.
  Details: `docs/re/sh4_matrix_helpers.md`.

## Coverage increment (2026-09-29, sixth)
- [x] Closed the 17 FPU continuations of baseline `0x8C09F9A8` with the
  paired 18-vector helper port `0x8C09F354`. Replays pass 64/64 at the parent
  and 43/43 at the helper, including all captured RAM windows. The caller was
  already counted from its guard-path port and the helper is off-baseline, so
  rigorous coverage remains **304/2,398 (12.7%)**, with 226 functions to the
  530-function floor. See `docs/re/f9f9a8_fpu_closure.md`.

## Coverage increment (2026-09-29, fifth)
- [x] Ported the signed-guard return path of baseline `0x8C09F9A8` (46 B).
  All 47 cases on that path match registers and eight RAM windows. The other
  17 cases continue into the FPU helper at `0x8C09F354` and are explicitly
  skipped until that closure is modeled. Rigorous coverage is now
  **304/2,398 (12.7%)**.

## Coverage increment (2026-09-29, fourth)
- [x] Ported baseline function `0x8C09D9EC` (50 B) for the captured
  identity-XF setup path. The replay checks 64 paired register, ten-window RAM,
  and XF cases. Its exact SH-4 FSCA coefficients are currently modeled only
  for observed angles `0x663D`, `0xCC16`, and `0xCC17`; other angles, nonzero
  `+0x1F50/+0x1F52` fields, and non-identity XF input remain unsupported.
  Rigorous coverage is now **303/2,398 (12.6%)**.

## Coverage increment (2026-09-29, third)
- [x] Ported baseline function `0x8C096258` (178 B), including indexed node
  lookup, three global mask merges, the PR stack write, and callee-save
  restoration. All 128 paired register+RAM cases pass over five RAM windows
  from states 37, 40, and 41. Rigorous coverage is now **302/2,398 (12.6%)**.
  Oracle and function-boundary notes: `docs/re/f096258.md`.

## Coverage increment (2026-09-29, second)
- [x] Ported baseline function `0x8C08C788` (120 B). Four 64-case
  register+RAM suites cover captured guard exits, the RNG success path, a
  nonzero remainder, and the zero-bound error helper. Rigorous coverage is now
  **301/2,398 (12.6%)**. Oracle and forced-path details:
  `docs/re/c788.md`.

## Coverage increment (2026-09-29)
- [x] Ported baseline function `0x8C08D0FA` (68 B), including its absolute-pointer byte-table lookup and observable caller/helper stack writes. Its 64 unique paired register+RAM oracle cases pass. Rigorous coverage is now **300/2,398 (12.5%)**.

## Batch: todos sweep (2026-09-28)
- [x] 0x8C0674FC PARKED (scenario-blocked): in FUN_8c0673a8 (3796 B, 0 hits);
  sole static caller 0x8C066E02 also 0 hits, no static callers (dyn only).
- [x] MT record map M53 (tools/mt_record_map.py): byte/float region split
  verified on file bytes (tuples 4/4 + 16/16 + 8/8 sane; counts/times fail
  float-sanity as expected); ops[63]+link need live headers.
- [x] BGM M57 gate: 0 mova users of mpdrv strings, sound block 14/15 zero-hit,
  1 bogus G2 pool — trace-gated (song-change scenario + AICA trace class).
- [x] 0x8C0AC252 scenario FOUND in trace_long.bin: 73 prologue calls
  (P2 alias, late bursts), 242-PC footprint over 8-fn tail chain
  (tools/ac252_foot.py); value capture needs long-soak rerun (provenance
  undocumented).
- [x] Main-loop model M58: per-frame composition over 8 verified units;
  jsr-~3% ceiling is dyn-dispatch structure.
- [ ] 0x8C06F6F8 remains uncredited: the 88 B scope is artificial — the
  pipeline runs through 0x8C06F98E+ with caller tails, and the paired exit
  fires at the caller rts (no in-chain rts over 74k records). The full-closure
  capture first differs at r0 (epilogue `mov #36`), but advancing past that
  exposes further register mismatches, so the head port still does not replay
  the capture. See the M59 note in `src/fight/g06f6f8.h`.
- [ ] 0x8C09D9EC tail-boundary study: added local Flycast `exitpc` and `xfpc`
  capture support; 64 distinct entry/transfer pairs are available from the
  180-frame fight state. The function is a 50 B FPU setup plus four helper
  calls and a tail jump to 0x0C03C6C0. Register and XF vectors are captured,
  but the callee's FPU transform and helper effects are not yet modeled, so it
  remains uncredited. Recipe: `tools/watch/vf3_d9ec_tail.txt`.
- [x] 0x8C068FE4 node classifier: the 64-case paired register+RAM replay passes by delegating polygon classification to the verified 0x8C068FF6 port. This entry is absent from the current baseline inventory, so it does not change the rigorous 299/2,398 count.
- [ ] 0x8C0C678E mesh walk: fresh 64-case paired RAM capture (eight windows)
  reproduces the checked-in partial model on 41/64. Eighteen later odd cases
  disagree on FR9; the final five also disagree on FR4. Cell-table reads
  expose linked-list head `0x0CBD9608`; the 0x8C068FE4 classifier is now
  independently ported, but the parent node lookup and walk still need exact
  modeling. No credit yet; details:
  `docs/re/coverage_roadmap.md`.

## 782EA port 8/8 (fork fix #5 + interrupt footprint) (2026-09-28)- [x] Fork fix #5 (pr-match exit): async exception through 0x0C00FA00 leaks
  +12 call depth (handler noreturn tails), so 0x8C0782EA's own rts never
  depth-matched and exits landed ~741 instrs late in the caller (d=+36/-248
  instead of +12). Arms now also record entry pr; rts-to-entry-pr closes.
  Rebuilt fork, recaptured: all 35 exits prompt own-rts (r15=in+12).
- [x] Detour dissected: FA00 stub (push r0/r1, jmp [FA14]=0x8C004C66) + full
  context save (banked regs, both FPR banks, FPSCR=0x340001 double mode) +
  ~4000-instr service (INTC/Holly sysregs) + rte to 0x8C07A5E0. Service body
  is transparent to prompt exits (12/12 without it); only the 8 stub bytes
  stick - modeled counter-gated (7A5DE#7, 07891A#10-if-5de<=10, B-path).
- [x] Port src/fight/g782ea.c (machine-generated via gen782c.py from the
  validated emulator: 1266 words / 40 ranges, 19/64 BRAF arms, 22 one-way
  gates, pools+BRAF baked, zero OOB over 10 windows) -> g782ea_replay 8/8
  PASS on goldens_782eo_rts. Bound + ledgered; portcheck + verify_all PASS.

## 782EA BRAF unblock (fork fix #4) + oracle emulator (2026-09-27)
- [x] Fixed vf3trace BSRF mask: (op&0xF00F)==0x0003 also matched BRAF 0x0n23
  -> every switch-table hop added phantom call depth; exits mis-attributed
  ~18 unwind levels deep (edge-log proof: 18 consecutive call 0x8C078396
  records). Now (op&0xF0FF)==0x0003. Flycast fork rebuilt.
- [x] Recaptured 0x8C0782EA post-fix: goldens_782eb (34 full-RAM samples) +
  goldens_782ec_rts (8 clean own-rts cases, tail-outs filtered). Exits now
  land on own rts exactly as modelled (r15=in+12/36, pr round-trip).
- [x] Wrote extract/analysis/sh4emu782.py (dev-only py SH-4 subset emulator)
  + drivers: byte-exact regs+RAM on 6/8 cases (caller 0x8C0781B2 path,
  10-18x loop arm 0x8C0786DC); d36 caller (0x8C0782D0) continuation exits
  at 0x8C07A8D0 with its own pop signature - transliteration pending
  (emu782_pcs.json + dump782extra.py carry the executed-block disasm).
- [x] BRAF table 0x8C078396 resolved: 64-entry halfword table @0x8C0783B0,
  targets 0x8C07839A+word = 0x8C07845E..0x8C0787C4 (braf_tables.csv).
  Remaining fork-blocker for all BRAF-site ports lifted.
- [ ] 0x8C0AC252 scenario found, value-capture pending: 73 prologue calls
  (op 0x4F22 @0x0C0AC252) late in trace_long.bin (65-100% span, bursts
  11/12/12/38); footprint 242 PCs spanning 0xAC252..0xAD19A across 8 fn
  boundaries (tail-chain head; tools/ac252_foot.py +
  extract/analysis/ac252_footprint.csv). 0 hits in 720f fight/1200f boot/
  25.8M-edge fight capture stand. Recipe: replicate the long soak with the
  ac252 watch (provenance of trace_long undocumented — empty report file).

## "Go" batch 6: 0x8C0C678E port + two honest parks (2026-09-27)
- [x] Port 0x8C0C678E (mid-prologue worker, true body 1772 B) with expanded
  8-window capture (warping table + 0x0C110000 read-only) -> 8/8 PASS, zero
  OOB: 28-iter scalemap-inline twin (sp=X-8) + branch tree (odds 693C exit) +
  deep FPU chain with c_9624 leaf (baked 0x0C0EAF60 ramp) + c_6911c
  mesh-walk (OOB-stub node + loud gates). Bound + ledger + coverage.
- [x] 0x8C0782EA BLOCKED (BRAF mistracked): `vf3TraceDepthOp` treats BRAF
  (0x0n23) as BSRF via `(op & 0xF00F)==0x0003`, so exits misattribute ~18
  unwind levels deep; fix = `(op & 0xF0FF)==0x0003`, rebuild fork,
  recapture.
- [x] 0x8C0AC252 BLOCKED (no scenario): 0 fn hits in 720-frame fight_keep +
  1200-frame boot capture; 488 backlog hits come from long nav/transition
  traces with no state/play.
- [x] 0x8C06F6F8 PARKED (degenerate oracle): all 64 lines share one
  byte-identical out-vector/exit-RAM blob while entries vary and PR changes
  across a leaf — exit attribution inconsistent; faithful 88 B port kept
  in-tree mirroring in-bounds stores, OOB=0, harness fails by design until
  re-pair.
- [x] Coverage after 678e: rigorous **289/2398 (12.1%) / 52,622 B (12.1%)**,
  verify_all PASS.

## "Go" batch 5: full fight-worker port 0x8C076C00 (2026-09-27)
- [x] Port full 4138 B unit `src/fight/f076c00.{c,h}` +
  `tests/f076c00_replay.c` (**8/8 PASS**, regs + exit RAM, 0 oob) with
  nested g78044 (0770D2 dyn + 077706 loop) and g77e4e (0774AE) calls.
  Bound in `CMakeLists.txt` + `golden_bindings.json`, ledger row.
- [x] Oracle-hunt fixed: absolute-X caller push/call modeling (dropped
  three bogus post-call `X +=` restores); five inverted `bt/s` sites
  (0x8D jumps iff T=1: 077144/077752/07787E + g77e4e 077E88/077F80);
  r15-relative push-slot reads (077498 = [X+0x84], 0774A4 = [X+0x78]);
  L_f08 truncated tail (now falls through 076F18+ instead of jumping
  to the loop); baked 0x0C0F3A88 pointer table (076EB4/076EFC);
  076C1A literal-vs-read confusion (`r2 = 0x0C29B864`, kills the
  0x10000004 device-read OOB); nested pr = return address
  (0x0C0774B2); missing `r4 = r12` delay at 0774AE; g77e4e missing
  `o->r7` export; test r7 contract (`got[7] = o.r7`, X+0x74 out).
- [x] Coverage: rigorous **288/2398 / 51,126 B (11.8%)**.

## "Go" batch 4: U2 cascade port 0x8C09553C; af734 PARKED (2026-09-26)
- [x] Port gap-unit U2 (FPU callback: frame + exts.w + TWO nested U1 port
  calls + fmul/fmac/fsub chain + spill stores) -> `src/fight/fpucb.{c,h}`
  + `tests/fpucb_replay.c` (**64/64 PASS**, 3 caller contexts incl
  af734-RUN, 0 skipped). First nested-port composition: U1's
  oracle-verified model composes exactly inside U2. Bound, off-baseline
  row (70 B).
- [x] af734 PARKED with mechanism (not callee): fully modeled
  (`src/fight/af734.c` committed as parked-unverified + failing test
  ungated, fvecmix precedent) but ALL 64 exits are downstream states
  (out.r15 = in.r15+8 uniformly, foreign r13, no in-body writer) —
  fallthrough/tail-called entry, exit fires at a later depth-D rts.
  Neither standalone nor combined-with-successor ([7DC,826] has no
  re-incrementing call) captures the exit. Entry mechanics are binary-
  fixed, so no scenario fixes it. The cascade's value (U1+U2) landed.
- [x] Coverage: rigorous **285/2398 + off-baseline / 45,126 B (10.4%)**.

## "Go" batch 3: U1 cascade port 0x8C03A6E0/0x8C03A140 (2026-09-26)
- [x] Port gap-unit U1 (FPU range-reduction kernel: 2pi/pi/2/0.5/65536
  ROM constants, fdiv/float/ftrc/fmac chain, countdown loop, T-select
  rts pair) -> `src/fight/fdivker.{c,h}` + `tests/fdivker_replay.c`
  (**64/64 + 64/64 PASS**, both entries, 0 skipped). Off-baseline rows
  (118 + 22 B) bound in `golden_bindings.json`.
- [x] Harness caught four transcription bugs: fdiv operand order (all six
  backwards — same class as fcmp), missing `fr2 = fr4` (73a), missing
  r5/r1 outputs, `mov #3,r5` overwritten-entry. Execution-alias result:
  the unit runs at the 0x0C P0 alias (oracle r0 = 0x0C03A92C).
- [x] `fpu_tz.h`: `fdiv_tz` + `fpu_dn_fix` (DN=1 subnormal flush; U1 runs
  under RM=1/DN=1 and RM=1/DN=0 — FPSCR-checked modes, no flag modeling
  needed since in==out always).
- [x] Coverage: rigorous **285/2398 + off-baseline (11.9%) / 45,056 B
  (10.4%)**. Next in orchestra: U2 0x8C09553C (nested U1 calls + FPU
  chain), then af734-RUN.

## "Go" batch 2: literal-resolver + cascade + giant triage (2026-09-26)
- [x] Built `tools/sh4_resolve.py` (intra-block backward sim, exact SH-4
  reg fields, join-abort soundness): **4226 STATIC / 3 FIXED / 8134
  UNKNOWN** of 12363 dyn sites. Fixed 3 field bugs found by hand-trace
  validation (add/or/mov dest nibble, mova-always-R0, store-vs-or) +
  `jsr @@` coverage in sh4_calls (+19 sites).
- [x] Alias result: 0x0C-high values in image range are STATIC edges (gap
  code), proven by RAM-dump/image identity at 0x0C09553C. Resolver beats
  Ghidra twice (01066E phantom, 010F3C prologue). `port_plan.py` consumes
  resolutions (`gap@`/`ram@` tokens; fixed the vacuous-closure hole for
  functionless targets). closure=- rows now all precisely attributed.
- [x] Cascade: af734 -> U2 0x8C09553C -> U1 0x8C03A140/0x8C03A6E0, all
  static rts-terminated; gap-PC watching proven (goldens_s8). 03xx gap
  cluster = FPU matrix kernels (deferred). Orchestra: U1 -> U2 -> af734.
- [x] B-giant verdicts: 0750BE dispatcher/5 tails (park), 0782EA 4.4kB
  frame-heavy worker, 1 dyn + 1 tail (TOP scope-cut candidate), 076C00
  piecewise-possible (5 statics), 0C5062/0BF50A dispatch-heavy (park
  pending resolver round 2). Ledger: `docs/re/sh4_resolve.md`.

## Campaign B batch: fvectail 0x8C0930D4 + fcmpsel 0x8C0C7050 (2026-09-26)
- [x] Hardened leaf data (todo-1): new `tools/sh4_calls.py` (recursive
  descent from the image; bra/jmp/rts/braf decode only their delay slot;
  literal-pool fixpoint kills pool-words-as-bsr phantoms) wired into
  `tools/port_plan.py` (`leaf_sh4`, `sh4_static/dyn/tail`, `g_phantom`,
  dyn kill-switch) and `tools/verify_all.py`. Findings in
  `docs/re/sh4_calls.md`: `calls.csv` is ~95% phantom call_sites AND misses
  real ones; backlog `leaf` shares the broken provenance (1416/1780 claimed
  leaves decode to real call sites — the "exonerated" claim was a
  case-sensitivity bug in the audit, corrected).
- [x] Port `0x8C0930D4` -> `src/fight/fvectail.{c,h}` (**64/64 PASS**, 64 RAM
  cases): fvecadd's fallthrough epilogue (fr0 spill, r15 += 20, fr15
  restore). Capture `vf3_s5_ram.txt` -> `goldens_s5b/` (`--ramn 64` so every
  case carries RAM).
- [x] Port `0x8C0C7050` -> `src/fight/fcmpsel.{c,h}` (**64/64 PASS**, 64 RAM
  cases, 4 windows): flag-gated FPU select-store with P1/P2/P3 paths incl
  P2-nostore; two transcription bugs caught by the harness (r7 is the
  literal itself, not a load; `fcmp/gt Rm,Rn` tests Rn > Rm).
- [x] Parked with reasons: `0x8C070832` (fallthrough into `0x8C070852` — the
  oracle exit fires on a downstream rts, so a 32 B standalone port is
  unverifiable; candidate for a combined 0832+0852 unit), `0x8C0A7750`
  (dual RAM-vector jsr + tail jmp), `0x8C0A71AC` (triple jsr fan-out + tail
  jmp), `0x8C08B5AE` (callees live in Ghidra-gap code + tail-bra dispatch
  into `0x8C08B430`), `0x8C040F1E` (single sample + DMA-magic control flow),
  `0x8C0747D8` (zero hits in the fight scenario).
- [x] Exit-semantics result (fork source `vf3trace.cpp`): exits fire on
  matching-depth `rts`, not at entry+size — fallthrough fragments are only
  portable when they end in `rts`.
- [x] Coverage: rigorous **285/2398 (11.9%) / 44,916 B**.

## Todos 3-5: af734 CASCADE, fvecmix verdict, 070x sweep PARK (2026-09-26)

## "Go" batch: cheap-leaf triage (2026-09-26)
- [x] Triaged all 7 cheap-leaf candidates with sh4full (scanner is advisory
  only after the 08649C miss): **zero quick ports** — the list collapsed on
  contact: `0x8C0935F4` fall-through FPU fragment (park, combined-unit
  candidate), `0x8C08649C` 5-way dispatch fan-out (park; exposed the
  scanner loop-bottom hole, fixed via follow-vs-record split),
  `0x8C0926CC` guard-stub with out-of-region exits (park), `0x8C09D480`
  dual literal-vector jsr + tail jmp despite 135k hits (park — heat is not
  portability), `0x8C068DE4` zero hits in fight-180f AND boot/m26-3000f
  (park; trigger documented: scalemap's bsrs need `[0x0C1B9610] != 0`).
- [x] QUEUED (verifiable-shaped, just big): `0x8C0AFB76` (762 B branch-tree
  classifier, integer) and `0x8C073FB4` (FPU min/max ladder + table walk
  with Ghidra-truncated tail — true body runs past size into 0x8C0740F4+)
  as dedicated piecewise sessions.
- [x] Lesson recorded: heat/order in port_plan do not imply portability;
  triage = sh4full body + exit-shape (rts?) + dispatch check, in that
  order. Next up per the 20% plan: literal-resolver tool, then B-giant
  triage.
- [x] `0x8C0AF734` verdict REVISED to CASCADE (`docs/re/af734_probe.md`):
  the "RAM routine" was 0x0C-alias confusion — the callee is static image
  code 0x8C09553C, itself calling static 0x8C03A140/0x8C03A6E0 (FPU
  fdiv/float/ftrc/fmac kernel, rts-terminated). Orchestra bottom-up
  U1 -> U2 -> af734-RUN; gap-PC watching PROVEN (goldens_s8, 64 samples
  each). SKIP 63/64 already understood.
- [x] `src/fight/fvecmix.{c,h}` (0x8C071668 draft) verdict: kept in-tree as
  parked (fvecmix2 precedent — compiles clean, wired into vf3core, no
  ledger row/binding/test). Unverifiable as written (tail-jmp path +
  zero goldens); taken-path (rts) queued for a future 071xxx sweep.
- [x] 070x/071x FPU sweep PARKED (`docs/re/fpu07x_sweep.md`): 90 true-leaf
  fragments triaged, ALL fall-through (no `rts`) — none standalone-
  verifiable under exit-on-rts semantics. Secondary finding: Campaign-C
  "never executed" is broken for this family (abreg captured 64-sample
  goldens in the same fight scenario) — execution-ID attribution needs
  sh4-descent hardening too.

## Campaign B: cntup port 0x8C08B7EE (2026-09-26)
- [x] Triaged the 3-diff candidates: both `0x8C08B7EE` (68 B) and `0x8C0AF734`
  (168 B) carry hidden calls the static `calls.csv` misses (bsr pair /
  RAM-vector jsr), so `port_plan`'s leaf/closure_ok overclaims them; true
  0-call leaves with goldens are the Campaign-A `0x8C070x` FPU family.
  `0x8C0AF734` (dynamic jsr + FPU fsub pair) deferred; `0x8C0B1560` (1090 B)
  audited as non-leaf (jsr @lit).
- [x] Port `0x8C08B7EE` -> `src/fight/cntup.{c,h}` + `tests/cntup_replay.c`
  (**8/8 RAM-shadow cases PASS**): own guard pair + final store with the
  callee-1 ladder (`0x8C08B89C..0x8C08BB06`: `[r14+36]/[r14+38]` +1,
  `[r14+22]` -1 with `0x0A` reload from `[r14+46]`, `[r14+28]/[r14+34]`
  zeroed) modelled with a private frame; callee-2 `0x8C08BB14` (+ nested
  calls) delegated with verified zero checked-window footprint (r0-r7, sr,
  fr3 forced from oracle).
- [x] Capture `tools/watch/vf3_b7_ram.txt` -> `extract/analysis/goldens_b7/`
  (70 pairs, 10 windows incl. structB/C + far pages found by simulating the
  ladder's reads); new `tools/cases_dropwin.py` derives the 9-window test
  cases (drops the callee-2-owned stack page); `VF3H_MAXWIN` 8 -> 16 in the
  shared harness. Bound in `golden_bindings.json`, row in
  `decomp_status.csv`, `verify_all` green.
- [x] Coverage: rigorous **283/2398 (11.8%) / 44,854 B (10.3%)**.

## Campaign A start: scalemap port + capture integrity (2026-09-25)
- [x] **Fork capture bugs fixed** (three): trace file reopened/truncated per
  `Run()`; `vf3_seh` calling `vf3TraceFlush` from `DBG_PRINTEXCEPTION_C`
  context (lost ring contents); non-atomic RAM groups. Flush now checks
  `fwrite` count. Early pre-`flycast_init` trace open removed.
- [x] **Game FPSCR = 0x240001 (RM=1 round-toward-zero, DN=1)** discovered via
  golden snapshots; all FPU ports need truncating helpers (`f32_tz` etc.),
  otherwise ~1 ULP mismatches. Documented in docs/re/port_oracle.md.
- [x] Port `0x8C068E16` (352 B, 873k hits) -> `src/fight/scalemap.c`
  (bilinear 128x128 table sampler; helpers 0x8C068D54/0x8C068DE4 internal;
  memory-accurate stack writes): **vf3scalemap 32/32 RAM-shadow cases PASS**,
  bound in golden_bindings + decomp_status row.
- [x] Batch captures: 85 A/B fns with register snapshots and 4-window RAM
  cases (`goldens_abreg`, `goldens_ab`); wide-window recapture for the
  scalemap family (`goldens_e16`); interior-point captures (`goldens_e16int`,
  `goldens_eb4`) used to pin the FMAC/idx behaviour.
- Next: re-capture the A/B set with the fixed fork, then continue A-list ports
  (all FPU ports must use the truncation helpers).

## Campaign 0: batch port infrastructure (2026-09-25)
- [x] Fork: `VF3_RAMPC` up to 32, `rampc <pc> [base len]` watch lines with up
  to 64 per-PC windows (small dumps instead of 16 MB), `VF3_RAMWIN` up to 8,
  `VF3_EDGES` call-edge log with resolved JSR/BSR targets.
- [x] `tools/golden_batch.py` (scenario runner + manifest),
  `tools/golden_extract.py` (multi-trace merge, per-sample scenarios, v2
  `.cases`), `tools/derive_windows.py` (pointer->window watch writer),
  `tools/port_plan.py` (campaign/closure roadmap), `tools/verify_all.py`.
- [x] `tests/port_harness.h` shared replay harness + CMake `add_port_test()`;
  `vf3poly` migrated, harness parses legacy and v2 `.cases`; all tests PASS.
- [x] `tools/callgraph.py` refreshed; roadmap `docs/re/coverage_roadmap.md`
  with milestone math (A 43 fns/12.8 KB, B top-25 35.0 KB -> 21.2% bytes).
- Gate: `verify_all` PASS (build, portcheck, coverage 275/2398, union 31/31).

## Tranche 2: vecpush port + oracle hardening (2026-09-25)
- [x] Fork fixes: JSR/JMP mask (`jmp @Rn` no longer counted as a call);
  `bf`/`bt` have no delay slot (`tools/sh4.py` `DELAYED` set fixed, which
  had mislabelled the orient2 helper); exit-RAM dumps (`0xFA60/0xFA61`,
  `VF3_RAMNEXIT`); multi-window `VF3_RAMWIN` with in-trace base/len.
- [x] `tools/pair_cases.py`: positional entry->interior pairing for
  piecewise validation of tail-jumping/looping functions.
- [x] Port: `0x8C071A76` head block (counter-gated vec3-sub, entry to
  interior `0x8C071ABE`) -> src/fight/vecpush.{c,h};
  tests/vecpush_replay.c compares out-registers, FPU regs and a
  **byte-exact whole-window shadow-vs-interior diff with OOB counting:
  7/7 PASS**. Bound in portcheck; `decomp_status.csv` row added.
- [x] `docs/re/fight_geometry.md`: vec3 idiom, register conventions,
  orient2/poly_classify/vecpush semantics, pipeline + loop structure.
- [x] Naming yield measured (`tools/elf_symtab.py`): **0/213** — all SDK
  sample ELFs are stripped (30/30 whole-file ELFs symtab-free; DCSDK
  1.00J blob has 0 `.symtab`). Decision recorded in
  docs/re/sdk_names_yield.md: no ELF-symbol naming pass.
- [x] Rigorous coverage **275/2398 (11.5%), 44,212 B (10.2%)**; incl-trace
  431 (18.0%) / 106,930 B (24.6%).

## Phase B + C: golden oracle + first oracle-verified port (2026-09-25)
- [x] Flycast `VF3_FULL=1` oracle mode: entry/exit snapshots
  (r0-r15, pr, sr, fpscr, macl, mach, fr0-fr15), call-depth tracking, exit
  after the rts delay slot. `tools/emu/` is gitignored; recipe in
  docs/re/port_oracle.md.
- [x] `tools/golden_extract.py` -> extract/analysis/goldens/*.{json,txt} +
  index (5 fns, 0 unpaired exits; 11k samples for 0x8C068F92).
- [x] `tools/portcheck.py` (goldens + all build tests + golden-bound ports)
  and `tools/golden_bindings.json`.
- [x] `tools/port_backlog.py`: 2,181 unclaimed fns ranked by summed trace heat
  -> extract/analysis/port_backlog.csv; real hot set 0x8C0738FC / 0x8C068FF6 /
  0x8C068E16 (labels in trace_fn_hits are internal points, now mapped).
- [x] Phase C port: `0x8C068F92` (54 B FPU orientation-bits helper, called 5x
  by the #2 hottest fn) -> src/fight/orient2.{c,h}; tests/orient2_replay.c
  replays all 64 unique golden vectors **64/64 PASS**; portcheck PASS.
- [x] Phase C port 2: `0x8C068FF6` (288 B quad classifier, #2 hottest,
  ~1.4M hits) -> src/fight/poly_classify.{c,h}. Oracle grew RAM windows
  (VF3_RAMPC/VF3_RAMN/VF3_RAMWIN) + `.cases` format;
  tests/poly_classify_replay.c **16/16 RAM cases PASS**. Rigorous coverage
  **274/2398 (11.4%), 44,146 B (10.2%)**.
- [x] Finding: no pure-integer function exists in the hot set; hot engine is
  FPU+memory, so the next oracle increment is memory-window capture.

## Phase A: SDK union-corpus sweep (2026-09-25)
- [x] `tools/iso_carve.py`: ISO9660 carver (layout auto-detect) -> SH-4 ELF
  / SYSROF region blob + manifest. SDK release 8 `TOC122A.img`: 1,594 SH-4
  ELFs + 97 libs/objs (21.2 MB) -> extract/analysis/sdk_corpus/sdk8eu.*.
- [x] `tools/sdk_sweep.py`: union matcher over sdk8eu + DCSDK 1.00J samples +
  0.40 libs + Katana 1.0B2 + Kamui2. 362 matched / 213 full-body.
- [x] `tools/verify_union.py`: 31/31 new full-body matches, **0 concrete
  mismatch** (sdk_union_verify.txt, side-by-side disasm).
- [x] New transparent bucket: union corpus 29 fns / 1,184 B + 2 fragments.
  **Rigorous 273/2398 (11.4%) 43,804 B (10.1%); incl-trace 431 (18.0%) /
  106,876 B (24.6%).** Ceiling documented: game GDFS 0.53 vs release-8
  1.02-1.07; exact 0.53 only in DCSDK samples; remainder is custom engine.
  docs/re/sdk_union.md.

## Exact-version SDK acquisition (2026-09-25)
- [x] Downloaded Katana 0.40 Pre.2/Release.4 + SDK release 8 + Sega Library
  1.00J (tools/katana_raw/, gitignored). Version anchors: GDFS 0.46/0.49/
  0.53/1.00/1.06 across drops; game = GDFS 0.53 (1998/08/28).
- [x] Sega Library 1.00J ISO carries 14 SH-4 sample ELFs linked with the
  EXACT game libraries (GDFS 0.53, gdFs Build Sep 07 1998). tools/iso_list.py
  + tools/sdk053_match.py (mask+pool-wildcard full-body matcher).
- [x] 142 full-body matches, 0 concrete mismatch (+66 new fns). Verified
  0x8C064DA0 == blob 0xe5208 instruction-identical. docs/re/sdk053_exact.md.
- [x] Coverage: rigorous 209/2398 (8.7%) 37186 B (8.6%); incl-trace
  367/2398 (15.3%) 100258 B (23.1%). New decomp_stats bucket
  "GDFS 0.53 sample-ELF, exact version" (66 fns). Commit 5248b8a + this.
- [x] Extended to all 18 sample ELFs (carve 78 MB): 182 full-body matches,
  90 exact + 9 fragment new fns. **Rigorous 242/2398 (10.1%) 42178 B (9.7%);
  incl-trace 400/2398 (16.7%) 105250 B (24.2%) — SDK 10% target reached.**

## Coverage fast path (2026-09-25, L1+L4)
- [x] L1 trace bucket: tools/trace_attrib.py + decomp_stats row
  (trace-executed = execution-ID, not ported/matched). 161 baseline fns
  carry trace evidence; 126 unmapped waypoints. docs/re/coverage_fast.md.
- [x] Coverage now: rigorous 122/2398 (5.1%) 27238 (6.3%); incl-trace
  281/2398 (11.7%) 90326 (20.8%) — 10% gate PASSED on incl-trace.
- [ ] L4 top-10 large ports (0782ea=23-dispatch engine; 076c00/0673a8 etc.)
  ship as structural transliteration + replay in follow-up milestones.

## M41–M72 all-tracks sweep (2026-09-25)
- [x] M41 gap: _index.csv 2398 rows (2395 ok + 3 fail: 8c070022/8c08fe62/8c0a6642 FPU+data-island decompiler chokes, sh4full clean) — docs/re/decomp_gap_m41.md
- [x] M42 tiny tail: 1257 <100B / 394 ≤32B inventoried; libmask 596 rows (165 with fns, 431 zero-fn mid-body) — bulk credit needs trace, not statics
- [x] M43 callgraph v3 true image: 2336 edges / 4947 unresolved = 2.8% jsr (ceiling holds); hotspots/calls/dispatch regenerated — docs/re/callgraph_m43.md
- [x] M44 ledger schema: docs/decomp_status.csv gains method,oracle; backfilled; walker/runner rows added
- [x] M45 walker f_8c0b1a54 → src/fight/walker.{c,h} (slot map {1:112,5:0x756C,9:0x7662,14:0x8570,17:0xC4F0} + helpers + @r12 vcall); tests/walker_replay.c PASS; frame.c ladder vindicated
- [x] M47 differential spec: watchcount_boot3 anchor (dispatcher 292033, walker 2048, runner 0 boot-expected) — docs/re/diff_harness_m47.md
- [x] M48 removal island 0x8c03492c documented as marker-discipline TODO — docs/re/ring_m65.md
- [x] M49 task-VM probe spec (r14 0x0CBEFBE0 fight-vs-attract bursts) — docs/re/taskvm_probe_m49.md; task_vm.h hot names stand
- [x] M50 aux state-6 wired: mainloop.c calls vf3_node_finalize (was unported comment); mainloop_replay still PASS
- [x] M52/M53 MT mount: src/fight/mt_mount.{c,h} (slot parse + per-record scatter + hdr abs fixup) + tests/mtmount_replay.c PASS
- [x] M56 sound walkback: tools/snd_walkback.py → 0 pool refs (mova confirmed); snd_walkback.csv header-only; docs/re/sound_walkback_m56.md
- [x] M60/M61 POL+DL: initial table/span interpretation and bbox reconnaissance (the `+0x14` span assumption was later disproved; current header/table layout is documented in `docs/formats/POL.md` and checked by `vf3polassets`)
- [x] M63/M65 fight handlers + ring matrix (341K/330K/243K edges) — docs/re/ring_m65.md
- [x] M66-M69 loader/CLI/splitter/RELOAD triage — docs/re/loader_m66.md
- [x] M71 top-50: extract/analysis/top50_m71.csv (largest unclaimed; head FUN_8c0750be 5432B, f_8c0782ea 4472B = top dispatcher 23)
- [x] Coverage: 122/2398 fns (5.1%), 27238/434656 bytes (6.3%) — walker +1 fn; build green (vf3dl/walker/mtmount/loop/taskvm/vm/frame/libutil all PASS)

## M30–M40 coverage arc (2026-09-24, docs/plan_m30.md)
- [x] M30 SDK attribution: exact+masked sweeps; 118/2398 fns lib-attributed
  (katana_matches_true.csv, libmask_matches.csv; tools/libmask_match.py).
- [x] M31 batch decompile 2395/2398 fns (Vf3DecompileAll) + coverage
  dashboard (tools/decomp_stats.py → docs/coverage.md).
- [x] M32 SHC runtime leaves ported (src/lib/sh4rt.c; vf3libutil PASS);
  f_8c03482a verified = 5-byte memcmp.
- [x] M33 GDFS/loader: name-ptr table bounded (no static refs → runtime
  linked); MT mount = per-record scatter, +0x27B0 falsified (mt_mount_m33.md).
- [x] M34 task-VM helpers ported (src/sys/taskvm.c; vf3taskvm PASS):
  finalize/unlink/getters/cursor-bump/thunk model.
- [x] M35 recon: walker/fight-runner structure decoded; frame.c ladder
  reinterpreted as offset words (walker_m35.md). Full body port remains.
- [x] M36 differential anchor: tools/trace_watchcount.py +
  watchcount_boot3.csv (dispatcher 292,033 hits in boot window).
- [x] M37 sound layer catalog: libsnd 0.82 mpdrv_* endpoints; framing model
  (src/sys/soundcmd.c); body borders are segmentation-dead-zone.
- [x] M38 DL assembly layer (src/render/dl.c + vf3dl PASS on GEN_DMY5).
- [x] M39 fight-logic catalog (docs/re/fight_tasks_m39.md).
- [x] M40 gate: coverage.md live — 5.0% fn / 6.2% byte attribution.
  Ceiling finding: the binary is ~90% custom engine (SDK ≈ 5%); the 50%
  shaping target in plan_m30 needs full engine port (multi-milestone).
  Gate tracked in coverage.md from now on.

## M29 — Scene walker + fight-runner re-verify (2026-09-24)
- f_8c0b1a54 decoded on true image; 0x8C0B1AA8/AC0 = inline bsrf dispatch
  table words (frame.c cites annotated stale). Walker switch keys {1,5,
  9,14,17} -> scene vcall. docs/re/scene_walker_m29.md.
- f_8c0796f4 = dynamic-entry fight runner (decodes clean; not in baseline
  funcs as expected).

## M28 — Task spawner + pointer-alias rule (2026-09-24)
- Literal dwords are physical (0x0C000000-mirror) addresses; alias rule.
- f_8c0349aa = task spawn/link (alloc f_8c035bf2, init f_8c0356cc,
  register f_8c0355a0 — dispatcher state-6 helper). docs/re/task_spawn_m28.md.

## M27 — Static maps regenerated on corrected image (2026-09-24)
- callgraph/hotspots/braf_tables re-run (11 braf sites, word? kind).
- frame.c ladder audit: pre-M23 addresses stale (table words inside
  f_8c0b1a54); header warning added.

## M26 — BGM kit boundary re-measured (2026-09-24)
- Second AICA ladder (resume vf3_6): kit write 0x17EA00..0x1D1100,
  low region <0x86E54 stable; streaming ring 0x00A000..0x00D000 only.
  docs/re/sound_bgm_m26.md; script tools/emu/vf3_play_m26.txt.

## M25 — Boot chain + frame dispatcher (2026-09-23)
- [x] True-image boot chain: entry 0x8C010000 copy loop -> 0x8C020000 CRT0
      -> 0x8C09574E startup (trace-anchored; first hit rec 97,856,826).
- [x] f_8c034852 = per-frame task-node dispatcher decoded & ported:
      src/sys/mainloop.{c,h} with guest-arena memory + host registry.
- [x] tests/mainloop_replay.c (vf3loop): all five result classes + empty
      chain asserted field-exact — PASS.
- [x] docs/re/mainloop_m25.md; quarantines pre-M23 main-loop notes.

## M24 — MT motion VM semantics SOLVED (2026-09-23)
- [x] Full channel-evaluator decode from the corrected image (f_8c09d690):
      63 channels/frame, op0=zero, op1=literal, op2=scalar keyframe lerp,
      op>=3 = vec3 Hermite spline (slopes ×1/256), phase in 1/256 units,
      unconditional z-plane negate post-pass (0x8C09D408).
- [x] src/fight/mt_play.c replaced with the true interpreter + mt_play.h.
- [x] tests/mt_vm_interp.c (vf3vm): value-level parity incl. exact-key and
      mid-span cases — PASS. (mt_oracle window test still PASS.)
- [x] Fixed sh4.py register-field bugs (jsr/lds/ldc families take n=[11:8]).
- [x] docs/re/mt_vm.md; open thread: pack mount-time relocation (+0x27B0
      linear record shift + slot-table rewrite in vf3_7).

## M23 — Image truth + corrected static foundation (DONE 2026-09-23)
- [x] Discovered retail VF3tb ships UNSCRAMBLED binaries; the M1 "descramble"
      was actively permuting the analysis image (32B slice shuffle).
- [x] `tools/image_truth.py`: 100.00% identity vs 106,995 executed op pairs.
- [x] Images repaired (raw gamedata -> extract/exe), Ghidra re-import +
      prologue sweep + baseline: 2,398 fns, 434,656 body bytes on true code.
- [x] MT motion evaluator now statically decodable (63-channel bytecode VM:
      op0->0.0, op1->stream float, op>=2->keyframe lerp; mirror-negate at
      0x8C09D408 for fighter 2). Port lands as M24.
- [x] New durable tools: sh4.py (full SH-4 decoder incl. FPU), sh4full.py,
      m14_seq.py (--vdis trace-code reconstructor), overlay_hunt.py.

## M1 — Ground truth & environment (COMPLETE)
- [x] git repo + ignore rules (no copyrighted data tracked)
- [x] `tools/extract_iso.py`: track-3 ISO9660 → **412 files** → `extract/gamedata/`, manifest `docs/files.md` (+ sha1 csv)
- [x] `tools/extract_ip.py`: IP.BIN parsed → `docs/ip.md` (MK-51001 V1.002 1999-08-20, area U)
- [x] `tools/dc_scramble.py`: descramble verified (**rescramble == original, byte-exact**);
      outputs: `extract/exe/{1ST_READ,VF3TBE3,RELOAD}.unsc.bin`
- [x] Executables identified: SH-4 main + E3 build + RELOAD module + ARM7 `SNDDRV.BIN` (`docs/executables.md`)
- [x] `DATELIST.ASC` (416 NUL-separated records) parsed → dev-tree taxonomy in `docs/build_manifest_notes.md`
- [x] Katana SDK 1.0B2 extracted via idecomp (IS3 `.Z`) → `tools/katana/`; Kamui → `tools/kamui/` (`docs/sdk_inventory.md`)
- [x] Ghidra 12.1.3 in-workspace; project `extract/ghidra_proj/VF3` with 1ST_READ + VF3TBE3 @ 0x8C010000;
      prologue-sweep script → **2,403 / 2,398 functions** created, CSVs in `extract/analysis/`
- [x] Kamui fingerprint tool built (639-function corpus; negligible matches → **VF3tb does not use Kamui2**)
- [x] Library stack identified in-binary: `NAOMI LIBRARY Ver 0.8`, `GDFS 0.53`, `syCache/syCbl`, `pd 1.07`, `bu 1.03`, `kd 1.20`
- [x] Asset inventory + first format signatures: `DTPK` container magic (u32 + u32 size),
      `CP_*` raw RGBA5551, raw PVR `*.TEX`, `POL` model packet streams, `.CLI` collision tables
      → `docs/formats/INVENTORY.md`
- [x] `src/` + cmake skeleton builds green (gcc, native stub)

## M2 — Naming & structure (IN PROGRESS)
- [x] Katana SDK 1.0B2 **extracted** (idecomp) — Shinobi + SHC Ver5.0R28 present
- [x] `tools/fingerprint.py` corpus widened (Kamui 25 maps + Katana `ip`/`mw_wav`): **1,171 functions**; 58 hits in 1ST_READ (SHC runtime helpers + Shinobi GD + NEC/Kamui driver tails)
- [x] `Vf3ApplyNames.java` applied 57/58 names into Ghidra project (`cand_`/`an_` prefixes mark pending verification)
- [x] RELOAD.BIN imported into Ghidra alongside 1ST_READ + VF3TBE3
- [x] Verify fingerprint matches — `_memset` (correct byte-fill loop) & `_gdFsDaPlaySct` (driver vtable dispatch) verified by disassembly
- [x] Syscall block mapped (0x8C0000Ax-FF block + labels; first ref: 0x8C0000BC at 0x8C011E02) — deeper xref analysis pending
- [x] Cross-build diff v1 (mnemonic streams): 604 identical lib/stable functions, 3,092 game-code candidates cataloged (extract/analysis/build_diff_map.csv)
- [ ] Shinobi rich symbol set: `shc.exe` runs but hits "Memory overflow" on modern-RAM machines — alternative: parse Hitachi `.lib` members or link anchor binaries with `lnk.exe`
- [ ] Hitachi LBR1-MW `.lib` format reverse (shinobi.lib directory seen at low offsets: name+timestamp+two u16 records)
- [x] Offline call-graph v1 (`tools/callgraph.py`): 1,352 resolved call edges; register-indirect handling incl. callee-saved lifetime; caller fn attribution via func CSV
- [x] Hotspots report regenerated per program (docs/re/hotspots_*.md)
- [x] DTPK probe: 69 packages, header fields laid out (`docs/formats/DTPK.md`)
- [ ] Indirect-call group discovery: jsr sites whose target reg is a *caller argument* - cluster by containing function (task-runner pattern at f_8c0198e4 etc.)
- [x] TEX format broken: RGB565 + PVR twiddle — first visually verified decoded asset (AKI face)
- [x] POL format v1: tagged structure + offset map (docs/formats/POL.md)
- [x] **M3-D: DTPK fully parsed + AICA ADPCM audio decoded** (69/69 packages split; all voice packs playable WAV + waveform-verified; BGM kits partial)
- [x] **M3-C: architecture mapped** — struct-dispatch VM model, 146 switch tables, loader chain named, boot region characterized (docs/re/architecture.md)
- [x] **M3-A/B: fuzzy matching done** (964 xbuild pairs) + fnptr/xref miners
- [ ] POL packet dissector (first bytes `00 02 00 00 21 10 98 19 ...`)
- [ ] Investigate `.CLI` = collision (COLI_S dev path), MOTHEAD/MT* motion tables
- [ ] docs/re/: write-up of entry/GDFS init/main-loop/task system once identified

## M3 — "Boot to Battle" core RE (DONE 2026-09-17)
- [x] A fuzzy matching pipeline: 964 cross-build function pairs
- [x] B switch/struct-dispatch topology: 146 tables, ~80 runners, loader fns named
- [x] C architecture doc (docs/re/architecture.md); boot region surveyed & documented
- [x] D DTPK container fully decoded + AICA ADPCM audio extraction (all voice packs)

## M5 — Port modules + scene identification (DONE)
- [x] src/media/{dtpk,aica_adpcm,mt,pol}.c — clean-room C, parity-tested vs Python refs
- [x] Fight-scene suspects identified (see docs/re/fight_scene.md)

## M6 — Runtime tracing rig (IN PROGRESS)
- [x] flycast cloned + stripped (norend, headless main, VF3_TRACE byte-stream)
- [x] interpreter-mode trace pipeline working (427M instrs boot+title captured)
- [x] fn hit-counts + first-seen analysis (594 fns in 1200 frames)
- [x] **JIT path FIXED (2026-09-18)**: headless branch returned before
      `os_InstallFaultHandler()`, so the missing flycast VEH meant fpcb pages were never
      committed on demand → `bm_GetCodeByVAddr+0x27` AV at the fpcb base. Fix: install
      the fault handler inside the headless block (winmain.cpp).
- [x] Block-level JIT tracing: `vf3TraceInstr(addr,0)` hook in `bm_GetCodeByVAddr`
      (blockmanager.cpp) → ~67 blocks/frame; 12K frames ≈ 3 min wall.
- [x] Executor toggle: `VF3_INTERPRETER=1` env → interpreter (override re-asserted
      right before `emu.start()` since per-game settings reload at loadGame resets it)
- [x] JIT trace validated against interpreter (scene_mgr_B first-seen/hit pattern matches)
- [x] SEH diagnostic: `vf3_seh` logs faults to `extract/analysis/vf3_fault.log`
      (unbuffered writes, survives process teardown)
- [x] **FIGHT CAPTURED (2026-09-19)**: scripted GUI play (vf3script: file-driven
      KEY/SHOT/SAVE/EXIT timeline) → savestate at fight → headless `VF3_STATE` load
      → 6K-frame JIT trace: 363 fns, **fight-only delta = 347**, `bjload_run`
      950 hits, `scene_mgr_B` 29.8K hits; all 347 named `fight_f_*` in Ghidra
      (docs/re/fight_scene.md)
- [x] GUI sibling build `tools/emu/flycast-build-gui` (SDL+OpenGL, playable,
      mapping `F1/F2/F3/F4` = state save/load/slot+-)
- [~] transition capture: in-fight state confirmed (AKIRA vs JACKY on Jacky stage,
      loader strings in RAM); demo-fight ladder (15 states) shows fight code grows
      after t≈60s while mt_loader/coli_run stay dead (char-select loaders ≠ demo);
      **root-caused runaway SAVE crash** = racy dc_savestate on live SH4 → now
      serialized internally (vf3script SAVE)
- [~] RAM/VRAM raw dumps via SHOT; fight RAM strings land M_JACKY, MTJACKAG.BIN
- [ ] named `fight_f_*` are dispatch waypoints, not fn heads; needs a
      CFG-splitter pass keyed on trace entry points before any decompile pass
- [x] Fight-loop anatomy doc (docs/re/fight_loop.md): top-40 frame budget,
      struct field hints roll-up, input-chain note, fight artifacts inventory
- [x] VF3TB Model Extractor (NaomiMod) cloned and smoke-tested
      (extracts POL/TEX correctly; a 2nd source for the POL format spec)
- NOTE1: short interpreter runs may sit in the reios vblank-poll loop in the norend
      build; gate on the `[vf3] ran N frames` log line, not wall clock
- NOTE2: GL screenshots via `GetLastFrame` return empty on this host (no usable
      frames in GUI either); rely on fn-level trace telemetry instead of pixels

## M4 — Fight engine RE & port scaffold (next)
- [ ] Per-voice BGM decode (note-reset slicing from sec1/sec3)
- [ ] Fight-mode dispatcher identification (scene table idx by string-class)
- [ ] MT*.BIN motion table parser + model/animation linkage
- [ ] src/: AICA ADPCM module + DTPK loader as first clean-room port units
- [ ] Ghidra: CFG-aware splitter for DSGLH regions (replaces prologue sweep)

## 2026-12-25: four readable ports corrected

Akira's arms spreading on hit reactions came from a misread literal in
`pose_orchestration`; `hitbox_overlap`, `terrain_probe` and `steer_flags` had errors
too.  Found
by running the engine with and without the readable table, now
`tools/readable_diff.py`.  See docs/re/port_engine.md.
