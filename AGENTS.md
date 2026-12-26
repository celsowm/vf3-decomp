# VF3tb decomp — repo guide for agents

Goal: clean-room C source port of Virtua Fighter 3tb (Dreamcast, MK-51001 V1.002).
Byte-matching is NOT the goal; readable C mirror of behavior is.

## Playable product and research hosts
- `vf3port` is the playable game. Use the `play` CMake preset and
  `build/play/vf3port.exe` for player-facing work.
- Features go into `vf3port`; do not add another player-facing executable.
  Normal Mode is the retail ladder (`src/native/arcade.c`), and every match of
  it is run by the translated retail fight tick inside `vf3port` (experimental,
  one local memory snapshot per pair of fighters): `docs/re/port_engine.md`.
- `vf3sdl` runs the guest boot for reverse engineering, and `vf3` runs
  the guest replay harness. Both support the playable port with evidence.
- Report game presentation FPS from `vf3port`, including the renderer and
  raster backend. Report `vf3sdl` throughput as guest fields/s.

## Fidelity in the playable port
- Derive gameplay and presentation behavior from the retail code, extracted
  data, or Dreamcast/Flycast captures. Do not tune scale, camera, placement,
  animation, or hit ranges by eye and present the result as a faithful port.
- For visual changes, compare the same stage, fighters and game state whenever
  possible. Record the source and the measurable result, such as world-space
  dimensions, transforms or projected points. A visually plausible frame alone
  is not a fidelity check.
- When the retail behavior is unresolved, identify the missing evidence and
  label any existing approximation as a preview. Keep preview parameters
  separate from recovered behavior.
- Save useful one-off commands for captures, binary inspection, or comparisons
  as reusable tools under `tools/`. Extend an existing tool where it fits and
  record how to reproduce the result.

## Layout
- `rom/` — untouched ROM tracks (never committed; gitignored)
- `extract/exe/` — descrambled binaries: 1ST_READ.unsc.bin (retail SH-4),
  VF3TBE3.unsc.bin (E3 build), RELOAD.unsc.bin (ARM7 AICA driver)
- `extract/gamedata/` — 412 ISO files as shipped
- `extract/dtpk/` — per-DTPK-package split sections + _dtpk.json
- `extract/ghidra_proj/VF3/` — Ghidra project (headless scripts below drive it)
- `extract/analysis/` — CSVs, decomp logs (gitignored)
- `tools/` — Python RE tools (py3.12, no deps)
- `tools/gscripts/*.java` — Ghidra headless scripts
- `src/` — the actual port (C99); cmake build at `build/`
- `docs/` — progress, format specs, RE notes
- `refs/` — third-party reference clones (gitignored); e.g. `refs/dream-recomp`
  (SH-4 static recompiler: oracle/differential harness, Ghidra headless scripts,
  dcdisc disc tooling), `refs/DreamcastRecompiled` (Duw0ng SH-4 recompiler:
  BRAF/jsr table discovery algorithms mined into tools/braf_tables.py —
  see docs/re/ref_dreamcastrecompiled.md)

## Native tools on hand
- Hitachi SHC toolchain (win32, working): `tools/katana/katana/shc/bin/lbr.exe`
  = interactive librarian (`LIBRARY x.lib` / `LIST` / `OUTPUT x.obj` /
  `EXTRACT modname` / `EXIT`). Extracts SYSROF .obj modules from .lib.
- SDK corpora: `tools/katana/` (Katana 1.0B2 SET5), `tools/kamui/` (Kamui2 +
  Darkness), `tools/katana_raw/` (Katana 0.40 Pre.2 + Release.4 SET4,
  downloaded 2026-09-25; gitignored). The 0.40 `shinobi.lib` carries the
  game's own libraries (GDFS 0.46/0.49, mpdrv_, mpapi_, pdmain_, kdapi_,
  syCache_, syMmu_) — game is GDFS 0.53/NAOMI 0.8. Sweeps land in
  `extract/analysis/sysrof/v040*/` + `v040_*_libmask.csv`; see
  docs/re/sdk_v040.md. `tools/decomp_stats.py` has buckets for masked,
  reloc-aware (libmask2), Katana-0.40-adjacent, and trace-executed.

## Pipeline (proven)
1. image: VF3tb retail ships UNSCRAMBLED — use `extract/gamedata/*.BIN`
   verbatim (identity load at 0x8C010000; proven 100% identical to executed
   traces by `tools/image_truth.py`, docs/re/image_identity.md).
   `tools/dc_scramble.py` is kept only for selfboot MIL-CD titles; do NOT
   re-run it on these binaries.
2. Ghidra (12.1.3 at `tools/ghidra_12.1.3_PUBLIC`, jdk 21 auto-found):
   `python tools/ghidra_run.py run <prog>.unsc.bin -p <X>.java [-D KEY=VAL]`
   (wrapper locates Ghidra+Java, caches in extract/analysis/ghidra_locator.json;
   `doctor`/`list` subcommands; raw analyzeHeadless still works)
3. analysis artifacts into extract/analysis; docs/re/ is the ledger.
4. `tools/callgraph.py`, `fnptr_tables.py`, `fuzzmatch.py`, `string_readers.py`,
   `fidhash.py` (masked-word digests) are the spiders feeding reports;
   `tools/braf_tables.py` resolves BRAF/@Rn switch tables (algorithm ported
   from refs/DreamcastRecompiled; fallback sentinel-walk rows marked
   `kind*?`; see extract/analysis/braf_tables.csv);
   `tools/sysrof.py` drives Hitachi lbr.exe module extraction + byte-exact
   corpus matching (extract/analysis/sysrof/, katana_matches*.csv);
   `tools/task_vm_map.py` produces the fight-engine r14 field map;
   `tools/bin_names.py` emits extract/analysis/bin_names.csv (222 .BIN rows).
5. `tools/sh4dump.py` (needs venv: `tools/.venv/Scripts/python`) - clean SH-4A
   disasm of any address range with literal-pool value annotation; authority
   over the Ghidra dump when bodies are seed-fragmented (2,258 tiny junk fns,
   size<=8). New fn names: re-run `Vf3Baseline.java` to refresh
   `extract/analysis/funcs_1ST_READ.unsc.bin.csv`.
6. replay bench: `tools/replay_scan.py` (batch strict-replay probe of unported
   entries against every corpus; `--deep` for >400-case corpora),
   `tools/sweep_top.py` (same probe restricted to the largest N unported
   entries that already own a shadowed corpus; emits a promote-ready CSV with
   a `corpus` column),
   `tools/check_new_bindings.py` (strict-replay gate over a chosen binding
   set, e.g. `--only-new-since HEAD~1`; honours each binding's own test
   binary),
   `tools/promote_replay.py` (re-run gated promotion into
   tools/golden_bindings.json + docs/decomp_status.csv),
   `tools/regen_ram_shadows.py` (restore missing case shadows from capsules),
   `tools/coverage70_audit.py` + `tools/final_status.py` (audit/gap reports).
   The 70% milestone sealed the first full sweep (b04fd0d); the 78% milestone
   was crossed by promoting 23 already-replaying-but-unledgered owners
   (5,764 B). Remaining corpus-blocked clusters are diagnosed in
   docs/re/reios_exec_server.md.
7. porting a body: `tools/oracle/translate_adapters.py` walks the CFG from a
   set of watch roots and emits readable C (0 unsupported instructions per
   batch). `tools/gen_translate.py` resolves each root's capture dirs from the
   recorded `f_<entry>.ops.json` maps and prints the invocation;
   `tools/body_complete.py` proves every PC of the entry's body ranges is
   emitted; `tools/binding_steal.py` lists the pre-existing golden bindings a
   new module would shadow; `tools/build_promote_csv.py` resolves each
   entry's complete corpora into a promote CSV. Wire the result into
   `src/fight/matrix_family.c` (router chain) + `matrix_family.h` +
   `CMakeLists.txt` (two source lists), then promote with
   `tools/promote_replay.py`. Used for the 80% and 81% milestones: 33 bodies,
   8,418 B — see docs/re/coverage_80_generated_adapters.md.
   On the *readable* track a port is proved offline, against the retained
   generated translation, and `tools/mutate.py` proves the proof has teeth:
   it applies one mutation at a time to the port's source, rebuilds and
   requires the port's test to fail.  The mutation list lives next to the test
   it guards, as `tests/<name>_mutations.json`.  A mutation the test cannot
   see is a path the test never reaches.  Pass `--target <exe target>` so only
   the port's own test is relinked: a full rebuild after every mutation turns
   a 46-mutation gate into an hour of linking.  The tool mutates **one** file
   per run, so a port that spans several files gets one list per file - the GD
   service's four lists are `tests/gd_service_mutations.json` (the stub),
   `tests/gd_service_native_mutations.json` (native_tick.c),
   `tests/gd_service_model_mutations.json` (bios_syscall.c) and
   `tests/gd_service_drive_mutations.json` (gdrom_hle.c).

## Solved formats
- DTPK container + AICA ADPCM audio (tools/dtpk_extract.py, adpcm_decode.py;
  C twins in src/media proven bit-exact)
- TEX: RGB565 + PVR twiddle (tools/tex_peek.py)
- MT motion: 8880-slot offset table (tools/mtmap.py → mt_tables/*.csv)
- POL: header + section table + float-vertex blocks (tools/pol_scan.py)

## Current frontier
- Playable port CPU/fight thread: `docs/re/cpu_ai_recon.md` starts with the
  current state (verified, stand-ins, missing). The CPU AI
  (`src/native/cpu_ai*.c`) and the choice of moves
  (`src/native/move_script.c`, `move_task.c`, `docs/re/moves.md`) are readable C
  and replace the translated code inside the engine (`vf3engineai` compares the
  two). The retail AI is the opponent in interactive play when `1ST_READ.BIN` is
  there; scripted `--frames` runs need `VF3_RETAIL_CPU`. Several features read
  `1ST_READ.BIN` at run time. Fighter byte actor+97: 10 is Lion (`TOU`), 12
  Taka-Arashi (`RIK`). In `build/play` always build with `--target`; a full
  build fills tens of GB.
- Coverage (re-measured 2026-11-25, `tools/decomp_stats.py`): every one of the
  2,398 baseline bodies carries a ledger row with a `ported*` status, so the
  union over baseline bodies is 434,656 B = 100.0%.  That is **translation
  coverage**: most of those rows are generated adapters, not readable C.  The
  readable count is the separate number: 224 entries in src/fight/readable.c,
  208 of the 698 call targets (`tools/readable_gap.py`).  Off-baseline rows add
  10,450 B on top (estimated for the 123 readable ports; tools/readable_reach.py, 98.7% exact on the baseline).  The earlier 436,928 B and 440,020 B
  figures are superseded; 440,020 double-counts overlaps.
  The last 6.4% (237 entries / 29,964 B) came from the ROM itself: the
  image was missing from the workspace, the disc has it, and the repo's own
  translator walked the CFG of every still-unported body from the identity
  image into src/fight/vf3_gap_b01_adapter.c ... vf3_gap_b06_adapter.c.
  Evidence: 0 of 106,139 emitted blocks disagree with the image
  (tools/gap_fidelity.py), 4,873 body PCs agree instruction-for-instruction
  with the oracle-replayed modules, and 29 of the bodies are exercised by an
  existing capture.  **208 of them have no per-entry oracle replay** (the
  game never calls them in the recorded states), so their evidence is the
  ROM translation, not a case-by-case comparison - the readable track is what
  turns them into reviewed ports.  Recipe and checks:
  docs/re/coverage_100_gap_translation.md.
- The 90% bar (391,190 B), the 92% bar (401,084 B), the 93% bar (404,230 B)
  and the 94% bar (408,576 B) were all reached on the *union* of body
  ranges, which is the number `tools/final_status.py` prints.  The 80%-91%
  stretch came from the device-tape capture work and from bodies ported
  through the repo's own adapter translator (tools/oracle/translate_adapters.py)
  into src/fight/vf3_c80_adapter.c ... vf3_c105_adapter.c.  Recipe, checks
  and the bodies left out: docs/re/coverage_80_generated_adapters.md,
  docs/re/coverage_92_translator_gaps.md, docs/re/coverage_93_c97_batch.md,
  docs/re/coverage_93_low_region.md, docs/re/coverage_93_alias_claim.md,
  docs/re/coverage_93_tail_transfer.md, docs/re/coverage_93_stc_vbr.md,
  docs/re/coverage_100_gap_translation.md and docs/re/oracle_device_reads.md.
- **A body is covered only if the router can be sent to every one of its
  PCs.**  The coverage metric is a body-range union over the *ledger*, and
  `tools/body_complete.py` proves every PC of every body carries a
  translated label - but that says nothing about dispatch.  A module serves
  a PC when the PC is in its `claim_pcs[]` (or, for the legacy modules with
  no claim array, its `owned_pcs[]`), and the router walks the chain in
  order.  `tools/gap_serve_audit.py` answers the dispatch question for the
  gap batch: 182 of the 237 entries are served by the gap module that
  translated them, 55 by an older (oracle-replayed) module that already
  carried the same body, and **0** body PCs are unreachable.
- **The chain's last module has no `_contains` symbol, and a scan that only
  looks for those will call its PCs a hole.**  `vf3_matrix_adapter`
  (`src/fight/matrix_adapters.c`) is the fallback the chain ends with; it
  serves *every* PC its translation carries - 27,964 of them.  Two modules
  in `src/fight` define a `_contains` the router never calls
  (`fight26_mod.c`, `seventh_final_adapters.c`): they are dead code, and
  their PCs are served by the fallback.  The first run of the audit called 93
  PCs unreachable because it missed the fallback.
- **"Already implemented" has to mean "servable by the router".**  The
  translator's `existing` set decides which PCs a new module may claim
  (`claim = (ops - existing) | (roots & ops)`), so a file the router never
  dispatches to must not contribute to it.  `router_calls()` /
  `file_serves()` in `tools/oracle/translate_adapters.py` now ask the chain.
  The change is output-neutral today (the fallback covers those PCs) and
  regenerates all six gap modules byte for byte.
- **A dump tool with its own mnemonic table produces wrong ports.**
  `tools/adapter_dump.py` is the bridge between the generated translation
  and a hand-written readable port, and it used to print the group-2
  sub-opcode from the top nibble - so `0x2e42` came out as `mov.b` when it
  is `mov.l r4,@r14`.  It now calls `tools/sh4.py`.  Check the decoder
  against the SH-4 prologue: `0x2fe6` is `mov.l r14,@-r15` only if the
  sub-opcode sits in bits 3-0.

- **The REIOS drive is not RAM: its state belongs in the corpus.**
  `GDROM_REQ_CMD` answers with the drive's *request counter* and only accepts
  the command while the drive is idle, so `r0` after the call is external
  state, not something the guest can compute.  The corpus now carries it:
  `tools/oracle/capsules.py` writes `f_<entry>.gd.bin` (16 words per case),
  `tests/matrix_family_replay.c` seeds `vf3_matrix_state.gd_state`, and
  `src/fight/vf3_aica_stub_adapter.c` runs the service model
  (`src/sys/gdrom_hle.c`) forward from that state.  The observer needs the
  state *at the entry* of a specimen, so a synthetic redirect has to record it
  too (docs/re/patches/oracle_drive_state.patch,
  tools/oracle/build_extended_observer_v3.py, `tools/golden_batch.py --gd-log`).
  See docs/re/gd_drive_state.md.
- **A tail transfer is not a failed call.**  A module that reaches a
  register-indirect jump whose target it was not generated with stops at that
  target with the jump already taken; the reference continues there as the tail
  transfer it is.  `vf3_family_tail_retry` (already used by the native tick)
  makes the dispatcher resume at the lost PC; the replay harness now sets it.
  `VF3_TAIL_RETRY=0` restores the strict single-module behaviour.  The gate
  compares the whole register file, XF, FPUL, GBR, the exit PC and the RAM
  windows, so the retry cannot make a wrong port pass.  See
  docs/re/coverage_93_tail_transfer.md.
- **A `jmp @rN` whose register was just loaded from the literal pool has a
  static destination.**  `mov.l @(disp,PC),Rn` + `jmp @Rn` reads a 32-bit
  constant out of the original image, so the target is a property of the code
  (357 such sites).  The translator resolves it, adds the body to the CFG and
  gives the emitted switch one more `case`; the switch keeps its `default`
  arm, so a runtime target that differs from the literal still reaches the
  router.
- **Do not regenerate `src/fight/vf3_c95_adapter.c` from the current
  translator.**  The regeneration with the alias handoff computes the code
  base from the *masked* entry (`vf3_matrix_family_core` masks it to 29
  bits), so a direct `0x8c` entry falls back to the `0x0c` mirror and the
  stored pointers differ (`mem win5 @+0x8bb: got 0c want 8c`).  The alias
  model has to keep the *unmasked* entry's alias first.
- **The address mirror travels with the call.**  The SH-4 mirrors 0x0c000000
  at 0x8c000000 and at 0xac000000, and the loader reaches the same code
  through all three, so a PC-relative `mova` computes a different address
  under each.  The alias is a property of the *run*, not of the instruction:
  the translator keeps a `code_base` that follows the execution (the entry
  sets it, an indirect jump sets it from the branch target, `mova` emits
  `code_base|...`).  The router masks the entry PC to 29 bits, so the mirror
  cannot travel in the entry PC: the caller sets `vf3_matrix_call_alias` /
  `vf3_matrix_call_alias_pc` before it hands control over, the callee reads
  them once on entry, and the harness resets them per case.  See
  docs/re/coverage_93_alias_claim.md.
- **A module serves the PCs no other module *claims*, not the ones no other
  module owns.**  Two modules can own the same PC while neither claims it -
  then nobody serves it and the router has nowhere to send the call
  (`unsupported helper/state at 8c063446 PC 0c0635ec`).  The translator now
  reads the other modules' claim arrays (their owned set for the legacy
  modules, which have none) and treats that as the already-implemented set.
- **A corpus without its RAM shadow is not evidence.**  Three entries had a
  recorded corpus whose `.in.bin`/`.out.bin` shadows were gone, so they were
  excluded (814 B).  The shadows are exactly regenerable from the capsule
  (tools/regen_ram_shadows.py) or from a re-capture with the 1024-page
  observer (tools/oracle/recapture_v2.py).  The re-capture has to raise
  `--max-samples` (the manifest does not record it; the recorded campaigns
  used 256) and the frame count (the bigger page budget makes every probe
  restore costlier, so the campaign needs more frames to reach the same
  seeds).

- **The oracle arms every watched entry it meets, so a callee needs only to be
  watched once.**  A watched entry's `f_<entry>.ops.json` holds the whole call
  tree it executed; the callee ran, but it earned no corpus because it was not
  in the watch list.  tools/oracle/reobserve.py re-runs a recorded batch (its
  manifest carries the state, play script, frame count, RAM patch, probe
  fixture and the exact emulator build) with the callees added to the watch
  file, and `--probe-children` keeps the nested entries armed while a probe
  is active.  The oracle matches a watched entry against the *raw* guest PC,
  so a callee reached through the 0xac mirror must be watched as `pc 0xac...`.
  This turned 90 corpus-less entries into recorded corpora.
- **A probe must not jump into RAM the loader never filled.**  The game runs
  1ST_READ from the RAM copy at 0x0C010000, but the region 0x0C010000-0x0C030000
  stays zero in every captured state, so a synthetic probe aimed there ran
  `MOV R0,@R0` straight through until the erased 0xffff padding raised an
  illegal instruction (flags=1).  tools/oracle/ram_image_seed.py writes the
  image's own bytes into that region as a VF3_RAM_PATCH fixture
  (isolated_probes.py --ram-patch); the low region had 77 unported functions
  because of it.
- **A register the static inference cannot classify is a counter, not a
  pointer.**  Seeding it with an arena pointer never terminates (`dt r5`
  counts down from 0x0c4xxxxx), so isolated_probes.py --counter-variants adds
  seed variants with small values alongside the pointer-style ones.
- **The replay step budget has to cover the reference's own step count.**
  The port spends one step per emulated instruction, exactly like the oracle,
  so a body with a counted loop (0x8c04ba30 copies 50,464 bytes, ~350k steps)
  cannot finish inside a 100k ceiling.  tests/matrix_family_replay.c now
  allows 4,000,000 steps per case.
- **A device store must narrow its value to the access size.**  The SH-4
  store path takes the value already narrowed (WriteMemU8 -> w8(u8)) and the
  oracle journals the narrowed value, so `vf3_matrix_write` masks the value
  before the device hook sees it.  Without it a byte store of a sign-extended
  register reaches the hook as 0xffffffb0 where the reference had 0x000000b0.
- **The chain refuses to run anything when the FPU is unsupported.**  The
  dispatcher gates on `vf3_fpu_supported(FPSCR)` - `FPSCR.RM` is 2 or 3, or the
  precision bit is set - *before* it looks at the entry, so a synthetic
  fixture with a made-up FPSCR makes every case look like a port failure
  (`lost_pc = entry`, `failed_pc = 0`).  The corpora carry 0x240001 and
  0x40001; a fixture has to carry one of those.
- **The oracle's merged RAM shadow holds several windows concatenated.**  A
  corpus' `.in.bin`/`.out.bin` is the merged windows one after the other, so
  the file offset of an address is the window's base offset plus its place in
  the window - the struct at 0x0C16B880 is at file offset 0x1886, not 0x886,
  because the second window starts at 0x1000.  Reading it at the naive offset
  gives a plausible but wrong value and makes a RAM diff look empty.
- **`VF3_READABLE_ONLY=<entry>`** (tests/matrix_family_replay.c) serves exactly
  one readable port inside a corpus whose call tree reaches it.  The whole
  table pre-empts too much for a specimen whose other legs are not ported yet.
- **A corpus whose specimen touches a device register needs its `.dev.bin`
  tape.**  Without it the device reads as zero and the specimen wanders off
  into dozens of out-of-window accesses; the tape, the banked registers and
  the rest of the sidecars are loaded by tests/oracle_sidecars.h.
- **A generated module must claim, not just own.**  The router picks an owner
  by entry PC, and the chain order decides who wins a contested PC.  The
  generator therefore emits two arrays: owned_pcs[] (every PC it implements,
  for the coverage audit) and claim_pcs[] (the PCs it may route: the ones no
  other module owns, plus its own roots).  Without the second array a module
  placed early in the chain takes over entries it only implements partially.
- **The REIOS BIOS vectors are the loader's door.**  0x8C001000 system,
  0x8C001002 font, 0x8C001004 flashrom, 0x8C001006 gdrom, 0x8C001008 misc.
  A missing vector is not a small gap: the legacy adapter used to escalate
  the whole 0x0c0010xx family to the router, which handed it straight back,
  and the call recursed until the C stack overflowed.  Escalate only the
  vectors the stub owns, and mask the target (a caller may hold it in the
  0x8c form).
- **The boot's black screen is missing data, not a broken rasteriser.**  The
  game renders a full-screen textured quad whose 512x512 ARGB1555 texture
  (the Tile Accelerator samples it at 0x54D880) is empty: the port's boot
  starts at the game's own entry (0x8C004000) with only the 1ST_READ image
  in RAM, so the REIOS - the component that loads the game's files - never
  runs.
  **The data is not there either**: the disc image in rom/ is entirely
  zero (all three track files, tools/gd_sectorscan.py) and the game's 412
  data files are not in extract/gamedata either, so the loader's reads return
  zeros and this workspace's boot cannot reach the game at all -
  docs/re/boot_data_blocked.md.
  The GD-ROM service is no longer the hole: the chain's REIOS stub used to
  answer the BIOS vector (0x8C001006) from an *idle* drive although a drive
  with the disc was attached, so the loader's file reads never completed; the
  service now lives in native_tick.c (vf3_native_gd_syscall) and both doors
  call it - docs/re/gd_service.md, tests/gd_service_replay.c (11 mutations
  caught).  The reference's log is **not a boot** - it loads a save state of
  the already running game - so it is not the oracle for the boot's behaviour.
  The attract fight, which has its textures, matches the reference at 95.48%.  Two false alarms hid this: the
  host printed "unowned call at <pc>" at the end of every boot (that was the
  event model's frame cap, not a missing port) and the claim audit reported
  158 holes (it did not model the chain's fallback, which carries 27,964
  PCs).  docs/re/boot_vram_traffic.md, docs/re/maple.md.
- **The disc was never missing - the images in `rom/` were placeholders.**
  The three track files were zero-filled files of the **wrong size** (track03
  was 1,305,360,000 B instead of 1,185,760,800 B), and the real image was in
  the emulator's ISO directory all along:
  `D:\emuladores\dreamcast\isos\[GDI] Virtua Fighter 3tb (US)\` (the `.gdi`
  there is byte-identical to `rom/vf3.gdi`, so the descriptor was never
  wrong - only the tracks it pointed at).  The real data track's 504,150
  sectors are exactly what a GD-ROM needs (LBA 45,000..549,149).  With the
  tracks and the 413 extracted files restored the boot reads the real
  ISO9660 volume (PVD at FAD 0xb06e, the root directory at 0xb072..0xb07b),
  loads /SNDDRV.BIN **byte for byte**, and the card check walks the whole
  chain 255..241 and ends with the card's LCD write.  The 69 DTPK packages
  are rebuilt from the restored data.  docs/re/boot_real_disc.md.
- **A boot oracle exists now: the reference can boot for real.**  With the
  disc in place, move the savestate aside
  (`tools/emu/flycast-build/data/vf3.state`; Flycast loads it automatically
  and `-config Dreamcast:AutoLoadState=0` does not stop it) and run
  `tools\emu\flycast-build\flycast_v3.exe rom\vf3.gdi`.  The log lands in the
  **current directory** and is 1.4 GB.  It shows the REIOS reading the real
  disc (`product MK-51001 ... boot 1ST_READ.BIN ... name VF3TB`), 382 DMA
  reads and **367 files loaded**.  In a real boot the reference **never asks
  A2** (`grep -c 'VMU A2'` = 0), so the port's "never asks recipient 0x02" is
  what the hardware does; the "fifteen blocks and two cards" of the old
  notes was the save-state run's poll.  docs/re/boot_real_disc.md.
- **The ARM7 was the wall - the port now boots the game.**  The guest uploads the
  ARM7 sound firmware into the AICA RAM (53,120 bytes, `0x00800000..0x0080CF7C`),
  releases the ARM7 through the AICA's `ARMRST` register (`0x00702C00`) and then
  polls the driver's status field at sound RAM `+0x5C` until the firmware
  answers **"INIT"** (`0x54494E49`).  The port had no ARM7 and no `ARMRST`, so
  the wait never ended: the park at `0x0C0C5C00` was the ARM7 handshake, not a
  GD-ROM stall.  The answer is in the reference's own sound RAM - the AICA RAM is
  part of a Flycast savestate and `tools/aica_state.py` reads it out (all six
  reference savestates carry "INIT" at `+0x5C`; the uploaded file carries 0).
  `src/fight/native_tick.c` now models the release and the firmware's start-up
  (the "INIT" signature and the free-size limit at `+0x88`).  The port's boot
  then reads the files in the reference's order - `tools/boot_reads.py` shows the
  port's 42 requests are the reference's requests 5..46, same FAD, same length,
  same destination - and the game renders (614,400 pixels at frame 150, where
  the stalled boot rendered nothing).  The reference's first five requests are
  the REIOS's own boot reads, which the port skips by construction (it starts
  with the image already in RAM).  docs/re/boot_arm7_wait.md.
- **The two boots line up request for request.**  `tools/boot_reads.py`
  compares them; it parses the reference's `SPI_CD_READ - Sector=N` line (the
  sector the guest asked for) and **not** the `GDROM-DMA ... fad X` line, whose
  "fad" is `read_params.start_sector` *after* the transfer advanced it, so it
  names the sector **after** the one that was read.  Reading tools:
  `tools/iso9660.py` (the volume), `tools/boot_reads.py` (the two boots),
  `tools/aica_state.py` (the AICA RAM out of a Flycast savestate),
  `tools/trace_bin_sum.py` (the reference's 8-byte-per-instruction trace as a
  PC histogram).
- **The reference's log is a run with a save state loaded, not a boot.**
  `flycast.log` opens with `SAVESTATE: Loaded state ver 854 from ...\data\vf3.state`,
  so everything after it belongs to the already running game: its 23,480
  "GDROM: HLE EXEC_SERVER" calls, its four DMA reads and its card check at
  00:14:542 (blocks 255..241 to A1 *and* A2, then the LCD write) are the
  running game's traffic.  The port's boot is a different scenario (it starts
  at the game's own entry with the empty disc), so "the reference walks fifteen
  blocks and talks to two cards, the port walks eight and talks to one" is not
  a port defect - the boot-time card service has to be measured against the
  guest's own code.  docs/re/boot_data_blocked.md, docs/re/card_check.md.
- **`0x00FF` is `0xFF`.**  Flycast's `maple_sega_vmu::dma` reads the card's own
  media-info area back when the first halfword at `root + 0x40` is `0xFF`, and
  answers with the fixed table of an unformatted card otherwise.  The card the
  reference starts from begins with `ff 00`, so that halfword is 255 and the
  reference answers with the *card's own* area.  The port's code was right
  (`src/sys/maple_hle.c`); the prose in docs/re/card_check.md and a comment in
  the same file were wrong - both are corrected.
- **The oracle's RAM page budget was 128 pages (512 KiB) and the arena
  fixture alone used all of it.**  The budget is a memory limit, not a
  semantic one; `docs/re/patches/oracle_device_reads.patch` now raises it to
  1024 pages, and the corpora recorded after that carry every page the
  target touched.  A corpus recorded before the raise can be *truncated* -
  the port then reads a dropped page as zero and the harness's
  out-of-window counter rejects a correct port.  Promotion may drop such a
  corpus only when another corpus of the same entry replays clean
  (extract/analysis/u99_filter_truncated.py).
- **Coverage is a body-range union, not a ledger sum.**  tools/decomp_stats.py
  merges the body ranges of every ported ledger entry, so promoting an entry
  whose body is nested inside another ported entry adds zero bytes.  Use
  extract/analysis/u90_newbytes.py to rank the unported entries by the
  bytes they would *add*; extract/analysis/u90_pools.py only ranks them by
  ledger membership and over-counts.
- **The capture blocker was the oracle's device policy, not the fixture.**
  A synthetic probe that touched a device address was rejected (flags 2|4),
  which is why 383 unported entries had no corpus at all.  The oracle now
  allows a device *read* of a register with no read side effect and
  *suppresses* a device write instead of aborting the specimen; the value is
  journalled in the capsule's device tape and the C replay feeds it back
  through ram->device_read.  The patch also clears SR.FD for the probe: with
  the FPU disabled, every FPU instruction in the target raises
  Sh4Ex_FpuDisabled and the oracle retires the specimen on the RTE.  See docs/re/oracle_device_reads.md and
  docs/re/patches/oracle_device_reads.patch (the oracle lives in the
  gitignored tools/emu tree, so the patch is kept in the repo).
- tools/oracle/isolated_probes.py gained --arena-seeds (seed every register
  the static inference could not classify with a RAM arena pointer) and now
  passes --probe-ops through to tools/golden_batch.py instead of leaving
  every probe on the 20,000-instruction default budget.
- Still unpromoted, by cause: the drive state behind the GD vector (the
  loader polls GET_CMD_STAT until the transfer completes, and the size it
  reports is the byte count the drive has moved - the oracle's VF3_GDLOG
  observer shows the state per invocation, and result[2] in that log is
  exactly the size the corpus expects, so the corpus only has to carry the
  state of each of its cases; two corpora of the same entry can disagree
  about it, so a faithful REIOS service model is needed - see
  docs/re/reios_exec_server.md).  That model now exists and the corpus format
  carries the drive state (docs/re/gd_drive_state.md), but four of the five
  GD-family corpora predate the observer's device-read policy: their capsules
  are gone and the current observer no longer reproduces their specimens (the
  original capsule manifest records started=2/completed=2 and started=8/
  completed=8 where a re-capture gives 1 and 1), so their drive state cannot
  be recovered; the corner-block descriptor loop at
  0x0c0510b6 (its trip count comes from driver state the corpora do not
  carry); STC VBR in the helper 0x0c060eba (now ported, see
  docs/re/coverage_93_stc_vbr.md); an uncaptured write (0x8c0a2a84);
  one byte of a RAM window (0x8c04340c); and the literal-pool family
  (0x8c058780/84/88/8c, whose bodies run into a literal pool and execute data
  in the reference).  The "a device write the reference did not make"
  (0x8c09aa14) cause is **retired**: it was the un-narrowed store value.
- **The 500,000-instruction probe budget is unlocked** (4b09d98).  The v1
  proof pinned a tool-test log that lived in the gitignored extract/ tree, so
  tools/oracle/build_extended_observer_v2.py now builds a *v2* recorder from
  the patched oracle source (device reads + 1024 pages) and
  tools/oracle/extended_observer_controls_audit_v2.py re-validates it against
  the 8 original control windows; tools/oracle/extended_observer_controls_v2.json
  is the new seal.  The v2 sweep of the corpus-less pool captured 8 of the 249
  entries (1,162 B) - the other 241 spin in the REIOS BIOS polling a device
  register, which is a service-model problem, not a budget one.
- Fight dispatcher: switch-table hypothesis FALSIFIED 2026-09-19
  (docs/re/dispatcher_falsify.md); the true chain is the scene-0x0A predicate
  + walker (docs/re/fight_dispatch_chain.md). Probe-mode infrastructure
  (VF3_WATCH / AICA_DUMP) added M10; front-to-fight capture M13 landed the
  BGM voice-kit boundary (docs/re/sound_bgm.md).
- Native fight tick (2026-10-15): `build/vf3 <golden_tickx_vf3_N.bin> --expect ...`
  (src/main.c, src/fight/native_tick.c) runs one scheduler tick (0x8C09616A) on C only
  for 13 captured fight states; 0 unowned calls, RAM equals the reference oracle.
  ~99.9% of state-7 executed steps (159 readable entries) are readable ports (docs/readable_status.csv), the rest
  generated adapters. Plan/limits: docs/re/plan_native_slice.md; verify with
  tools/recomp/run_state.sh and run_native.sh.
- **The readable track now reaches into the gap batch.**  0x8C011984 (the
  uncached-mirror call) is the first of the 237 ROM-derived bodies to be
  rewritten as source-level C: `src/fight/uncached_call.c`, proved against the
  translation it replaces by `tests/uncached_call_replay.c` (8 differential
  cases) and by the mutation gate (13/13 caught).  The pattern: the port
  registers in `src/fight/readable.c`, the generated module stays in the tree
  and still serves the entry, the ledger row names the readable port, and
  `docs/re/uncached_call.md` records the reading.  The mirror the run came
  through travels in `vf3_matrix_call_alias` / `vf3_matrix_call_alias_pc` -
  the readable hook only ever sees the *masked* entry, so it cannot recover
  the mirror any other way.
- **The artifacts came back as a bundle** (2026-10-24): `extract/vf3tb-evidencias.7z`
  (393 MiB) holds `extract/analysis` in full - 984,385 files, 31 GB unpacked -
  with 2,219 `.cases` corpora and 1,885 RAM blobs, the baseline inventory
  (`funcs_1ST_READ.unsc.bin.csv`), the census and the coverage snapshots.
  Unpacked, the offline suite goes from **37 pass / 62 fail** to **74 pass /
  26 fail**, and the coverage tools run again
  (`tools/decomp_stats.py`, 2026-11-25 rerun: see the Coverage bullet above
  for the figures; the 405,744 B / 93.35% figure this line used to quote is
  superseded).  What the bundle does **not** carry: `extract/exe` (the ROM
  images), `extract/gamedata` (the ISO files), `extract/ghidra_proj`,
  `tools/emu` (the patched oracle), `refs/dream-recomp`, the disc tracks
  (`rom/vf3.gdi` is still only the 175-byte descriptor), the Ghidra and SDK
  installs, and the RAM blobs of the older `goldens_*` corpora (their
  metadata is there, the `.cases` are not) - so the disc, the FPU oracle
  table and the XF sidecars are still out of reach.  The readable track is
  unaffected: the generated adapters under `src/fight/*adapter*.c` are a
  faithful disassembly, so a readable port can be written against them and
  proved offline by differential execution against the translation it
  replaces (`tests/state_helpers_replay.c`, `tests/record_state_walk_replay.c`)
  - and, where the corpus is in the bundle, against the oracle as well
  (`tests/record_kind_oracle.c`).
  Reading tools: `tools/adapter_dump.py` (a generated function as guest
  disassembly), `tools/adapter_body.py` (the raw source of a PC range,
  module by module - several modules carry the same PC and the router
  serves the first one that owns it), `tools/readable_gap.py` (the
  call-target entries no readable port covers). Full list of what is
  missing and how to rebuild it: docs/re/artifact_gap.md.
- **The gate cannot go green in this workspace, and that is not a port
  failure.**  `tools/portcheck.py` fails on *file availability* first and on
  the known-failing entries second, not on a regression:
  - eleven test binaries exit 2 on a missing fixture (`vf3tailcall`,
    `vf3meshnode`, `vf3d0fa`, `vf3c788`: "cannot open <corpus>";
    `vf3matrix`: "missing XF sidecars"; the five `vf3fvecnorm*`: "no RAM
    cases in ..."; `vf3fpu`: `extract/analysis/fsca_modes.bin` is not here);
  - 64 of the 2,321 golden bindings have no `.cases` file
    (`MISSING-GOLDEN`), and the rest that fail are the entries the docs
    already list as failing (`docs/re/advance_progress.md`: the GD-ROM
    firmware trap family, e.g. 0x8c03523c / 0x8c045f62; and the
    "device access mismatch" cluster, `docs/re/reios_exec_server.md`).

  The bindings phase alone runs 2,257 corpora and takes over an hour: run it
  with `--jobs 4` in the background and read the log, or use
  `tools/check_new_bindings.py --only-new-since <rev>` for the bindings a
  commit added.  To see the *logic* part of the gate alone, point it at an
  empty bindings file: `python tools/portcheck.py --bindings build/empty_bindings.json`.
- **A device-tape mismatch at 0x1F8000BC is a lead, not a verdict.**  The
  entries that fail with "device access mismatch at 0/0: got R 1f8000bc/4"
  read 0x8C0000BC - the address the game uses for a *BIOS* pointer (the font
  vector sits at 0x8C0000B4) - and the port answers it from the PVR2's
  register view (the port maps 0x8C000000..0x8C000FFF to 0x1F800000, the
  uncached PVR2 registers), while the reference records no device access
  there.  So either the port's 0x8C0000xx mapping swallows a BIOS read, or
  the reference reads the pointer from somewhere else.  Settle it against
  the reference's own address decode (`tools/emu/flycast/core/hw/sh4/sh4_mem.cpp`)
  before touching the mapping: the port's PVR2 view has to stay where the
  game expects it.
- **A generated dump walks the fall-through, so a branch-only arm is
  invisible.**  `tools/adapter_dump.py` follows the *last* `goto` of a
  block, so the arm a conditional branch skips over never appears in the
  listing - and a port written from that listing misses it.  The range
  flag (0x8C0CAA9C) has two arms: the comparisons branch *away* when a
  value is out of range, so the arm that is left is the "everything is
  inside" one, and it clears the flag with a mask rather than by writing
  a zero.  The first version of the port missed it and the differential
  caught it.  Read the *whole* function out of the module source
  (`tools/adapter_body.py`) before porting it, not the dump alone.
- **The repo's decoder had a hole in the SH-4's group 4 row 0001, and a
  listing built from it silently lost the instruction.**  `tools/sh4.py`
  returned `None` for `0100 Rn 0001 0000` (`dec Rn`), `0100 Rn 0001 0001`
  (`cmp/ge #0,Rn`) and `0100 Rn 0001 0101` (`cmp/gt #0,Rn`) - 1,500-odd
  executed instructions in the generated modules - so `build/listing.py`
  printed `???` for them and a port written from that listing would have
  dropped them.  The row keeps the *register* in bits 8-11 (the same place
  the `jsr`/`jmp`/`ldc` rows of the same group keep it) and the op in bits
  3-0; the two comparisons are against the **immediate zero**, not against
  `r0`'s value - the game keeps values in `r0` (at 0x8C0C14C0 it holds 8
  when the `cmp/ge` at 0x8C0C14D2 runs).  `tools/sh4.py` now decodes the row,
  and also `fsca`/`fsrra` (the FP row keeps the FR in bits 11-8).  The
  `fipr` words are still undecoded: the branch in the decoder compares
  against a value its own mask clears, so it is dead code, and the operand
  layout has not been pinned down.  Check the decoder against the modules
  before trusting a listing: `python -c "import sys;sys.path.insert(0,
  'tools');import sh4;print(sh4.decode(0x4e10,0))"`.
- **The generated translation's `shar` takes the T bit from the wrong end.**
  It emits `T = (Rn & 1)` where the SH-4 takes the **sign** bit (`T = (Rn <
  0)`); the shifted value (an arithmetic shift right) is right.  There are
  203 `shar` sites in the modules and at **none** of them does the next
  instruction read the T bit (no `bt`/`bf` and no `movt` follows), so the
  divergence never changes the guest's control flow in this image - but a
  port that reproduces the translation's T bit reproduces its mistake.
- **A plain `bt`/`bf` has no delay slot; only the `/s` forms have one.**
  `tools/sh4.py` says so (*"Only the /s conditional forms plus the
  unconditional control transfers have a delay slot.  Plain bf/bt are direct
  jumps (no delay slot)."*), and the translator emits it that way: for a
  plain `bt`/`bf` the instruction at PC+4 is a block of its own and the
  branch jumps straight to the target *without* it, while a `/s` form has its
  delay slot merged into the branch block and runs it on both paths.  A
  readable port that treats the instruction after a plain `bt` as a delay
  slot runs it on the path the branch takes and gets the stack, the
  registers or the T bit wrong.  The band probe (0x8C0B0F28) has both
  shapes: four plain `bt`/`bf` and, in the same function, the `bra` whose
  delay slot is the store.  docs/re/band_probe.md.
- **A plain `bf` branches when the T bit is *clear*.**  So `tst rX,rX`
  followed by a plain `bf` sends the tree away when `rX` is **not** zero -
  the opposite of what the `tst` reads like.  The pair verdict
  (0x8C074E7C) has seven of them, and the field it tests has to be
  *empty* for the tree to go on.  The first version of the port read the
  test the other way round and the differential caught it: the port read
  the last mask where the reference stopped at the field.  When a branch
  and the test before it are read together, write down which way round the
  test is before the port is written.  docs/re/pair_verdict.md.
- Task-VM field schema: docs/re/task_vm.md (M19).
- Fight-frame composite: src/fight/frame.c + tests/frame_replay.c (M20).
- Record state walk (0x8C03550C) ported readable, with its state getter
  (0x8C035A20): src/fight/record_state_walk.c and
  src/fight/record_state_field.c, proved against the retained generated
  translation by tests/record_state_walk_replay.c (16 differential cases).
  The oracle replay could not be re-run (the corpora are gone, see
  docs/re/artifact_gap.md), so the chain readable == generated == oracle is
  carried by the earlier promotion of the generated translation.
  docs/re/record_state_walk.md.
- Matrix-op dispatcher (0x8C035CE8) ported readable, with its sibling
  (0x8C035C60): src/fight/matrix_op_dispatch.c, proved against the retained
  generated translation by tests/matrix_op_dispatch_replay.c (10 differential
  cases).  The node behind the global at 0x8C035D60 names the operation in
  its word at +0x50 (or +0x38); all eighteen operations it can name are
  already ported readably.  The third member of the family (0x8C035CBA,
  slot +0x44) is already ported as `vtable_trampoline`, and that port does
  not match the retained translation - it does not restore r14 and it reads
  the global 0x8C0EA314 where the translation reads the literal pool slot
  (which holds that address in the image).  It is marked `unexercised` in
  the ledger, so no differential test covers it; worth checking against the
  oracle when the corpora are back.  The readable port hands every pointer to
  the chain, where the translation switches on the eighteen operations it
  knows and stops for anything else - the difference needs the test-only
  `missing` hook to show.  docs/re/matrix_op_dispatch.md.
- Record predicate (0x8C03772A) ported readable: src/fight/record_match.c,
  proved against the retained generated translation by
  tests/record_match_replay.c (8 differential cases).  It asks two helpers
  (the function pointers in the literal pool at 0x8C03779C and 0x8C0377A0)
  and then checks a record and a twelve-byte header: the record's first
  word 14, the header's words 1, the global halfword at 0x8C03778E, 1, and
  its last two bytes 0.  The header sits below the two saved registers, so
  it is twenty bytes under the entry's sp - the port has to keep that.
  docs/re/record_match.md.
- Record lookup (0x8C037788) ported readable: src/fight/record_lookup.c, proved
  against the retained generated translation by tests/record_lookup_replay.c (3
  differential cases).  It picks the record (the index 1 and the table behind the
  global at 0x8C0377A4), asks the record predicate (0x8C03772A) and, when the
  record fits, the table's getter (the function pointer in the literal pool at
  0x8C037798).  The answer is 0 with the record in r4, -1 when the predicate says
  no, or the getter's negative answer.  The frame (the index and the table) and
  the getter's three argument words have to stay where the guest puts them, or
  the RAM the test compares differs.  docs/re/record_lookup.md.
- Table getters (0x8C044068) and its two siblings (0x8C04409C, 0x8C0440C8)
  ported readable: src/fight/table_getter.c, proved against the retained
  generated translation by tests/table_getter_replay.c (8 differential cases).
  A getter hands the caller's frame words to the table's handler (the
  pointer in the literal pool next to it), reads the table's slot (the pool
  at 0x8C044140 and the halfword offset at 0x8C04413A) and, when the slot is
  *taken*, asks the fallback 0x8C043D04 - whose answer is dropped.  The
  handler's answer waits in the frame while the slot is checked, so the
  fallback cannot change it.  The three differ only in their handler and in
  how many frame words they forward (3, 1 and 0).
  **The two younger ones write their continuations with a code base that is
  NOT the `vf3_matrix_call_alias` model**: `vf3_c91_adapter` derives it from
  the caller's return address (`(pr&0xff000000)==0x0c000000 ? 0x0c : 0x8c`),
  so the continuation carries the mirror the run came through.  A readable
  port has to use the rule of the module it replaces, and it cannot use the
  shared `vf3_guest_call` helper for it - that one forces the `0x0c` form.
  tools/adapter_owner.py (new) resolves which module the router really serves
  for a PC - several modules carry the same guest code and model it
  differently.  Its `--body` reports the *file* the copy lives in: the
  router's name and the file's name do not line up (the router calls
  `vf3_fifth_leaf_adapter_contains` while the code lives in
  `fifth_leaf_adapters_0.c` and `fifth_leaf_adapters_1.c`).  docs/re/table_getter.md.
- Node query (0x8C053CA4) ported readable: src/fight/node_query.c, proved
  against the retained generated translation by tests/node_query_replay.c (5
  differential cases).  It looks the node up as table[index*4] and asks two
  handlers about it - the pointers in the literal pool at 0x8C053D48 and
  0x8C053D4C - and answers 1 when the status byte they point at is not zero
  and the flags word they point at carries the bit 1.  **A stub callee that
  only answers hides the continuation**: the epilogue restores pr from the
  stack and the continuation is never pushed, so a port that ignored the
  code base still passed until the stub was made to *record* the return
  address it was called with.  The test does that, and the recorded address
  is what makes the mirror visible.  docs/re/node_query.md.
- Node handler (0x8C0AB870) ported readable: src/fight/node_handler.c, proved
  against the retained generated translation by tests/node_handler_replay.c (3
  differential cases).  It takes an object (r4) and a node (r6) and calls
  the handler the node names - the table's entry at the node's second word,
  the table behind the pool at 0x8C0AB9A0 - with a five-word frame: the
  handler, the object's first word, the node's two words and the float that
  belongs to the object (the pool's offset at 0x8C0AB990).  r5 points at the
  frame's second word.  The float travels through FR3, so the FP registers
  are part of the contract and the port calls the same
  vf3_matrix_load/vf3_matrix_store helpers the translation uses.
  docs/re/node_handler.md.
- Halfword frame (0x8C09D4B0) ported readable: src/fight/halfword_frame.c,
  proved against the retained generated translation by
  tests/halfword_frame_replay.c (3 differential cases).  It puts the argument
  (r5) and the object's three halfwords in a frame (at S-20, S-16, S-12, S-8
  under the entry's sp) and calls three things with values derived from it:
  the first handler (the pool at 0x8C09D580) gets the object's first halfword,
  the second (0x8C09D584) gets the argument plus the object's second halfword,
  and the third (0x8C09D588) gets the object's third halfword as a **tail
  transfer** - the guest pops pr and jumps, so it runs in the caller's frame.
  Two details the port has to keep: the `jsr` **delay slot runs before the
  callee** (the translator merges it into the call block, so the `extu.w` mask
  and the add are visible to the callee), and `mov.w` sign-extends where
  `extu.w` does not.  The third call is a `jmp @r3`, so it needs
  `vf3_guest_tail_call` - the shared `vf3_guest_call` would force the `0x0c`
  form of pr and lose the caller's own return address.  **A stub callee that
  only answers hides the continuation**: it returns to pr, so a port with the
  wrong continuation still comes back "right"; the test's stubs now record the
  return address they were called with, which is what pins it.
  docs/re/halfword_frame.md.
- Status flags (0x8C0961F4) ported readable: src/fight/status_flags.c, proved
  against the retained generated translation by
  tests/status_flags_replay.c (5 differential cases).  It turns a record into a
  bitmask: it reads eight fields of the record (at +8, +12, +0, +4, +24, +20,
  +28 and +32 - the gaps and the order are the guest's) and puts one bit in
  the answer for every field that has a bit in common with the mask (r4).  The
  last bit comes out of the literal pool at 0x8C09630A.  Three details the
  port has to keep: the **delay slot runs before the branch**, so the next
  field is loaded before the current test is resolved; `tst` sets the **T
  bit**, which the caller can read, so the port sets it after every test; and
  the first bit is *assigned* into an answer the guest zeroes first, while the
  rest are or-ed in.  The pool slot is read only when the last bit goes in.
  docs/re/status_flags.md.
- Table grower (0x8C044C7C) ported readable: src/fight/table_grow.c, proved
  against the retained generated translation by tests/table_grow_replay.c (5
  differential cases).  It adds N entries (r4) to two arrays behind one
  header: the first array's pointer moves on by its stride and the new
  entries get the fill value, the second array's count becomes N and its
  pointer moves on by N words.  The header sits behind the global at
  0x8C044D44 and the slots are offsets in the literal pool (0x8C044D16,
  0x8C044D18, 0x8C044D1A).  Two details the port has to keep: **the two
  indirections are not the same** - the global holds the header's address and
  the word at that address holds the base - so reading the base out of the
  base is the same value but a different access, which the out-of-window
  counter sees; and the loop's guard is **signed**, so a negative count skips
  the loop but still moves the second array's pointer backwards.
  docs/re/table_grow.md.
- Out-of-range flag (0x8C0CAA9C) ported readable: src/fight/range_flag.c,
  proved against the retained generated translation by
  tests/range_flag_replay.c (7 differential cases).  It sets the 0x10 bit of a
  flag byte when one of four floats is outside the range the two bounds
  describe, and clears it again when they are all inside.  The byte's own
  0x40 bit gates everything - when it is clear the function does not even
  write the byte back.  Two details the port has to keep: the end of the
  comparison chain has **two arms and they are not symmetric** - the arm that
  is left is the "everything is inside" one, and it clears the flag with a
  *mask* (`& 0xFFFFFFEF`, which takes the neighbouring bit with it) rather
  than by writing a zero; and the comparisons **short-circuit**, so the T bit
  the guest leaves behind is the one of the last comparison it actually
  reached.  The float loads go through the shared helpers, so the test has to
  set the FPSCR the way the reference sees it.  docs/re/range_flag.md.
- Frame counters (0x8C08B338) ported readable: src/fight/counter_advance.c,
  proved against the retained generated translation by
  tests/counter_advance_replay.c (8 differential cases).  It advances three
  counters in a record (seven bits at +12, two bits at +14, four bits at +16)
  and one in a block (at +0x54, wrapping at 127), but only when the value a
  global points at has **no** bit in common with the mask.  Three details the
  port has to keep: the gate is the *absence* of a common bit (the `tst` sets T
  when the two share nothing and the `bf` skips the body when T is clear); the
  carried bit is the low bit of the **incremented** wide counter (`r6 = 1 &
  (wide + 1)`), so the wide counter's own wrap carries *nothing* and the
  narrow counters move on every other step; and the block's wrap test is a
  **signed** comparison on the sign-extended halfword, so a counter of 32767
  that takes the carry becomes -32768 and does not wrap.  The block is reached
  through **two** indirections (the global, then a header whose first word is
  the block).  docs/re/counter_advance.md.
- Word decoder (0x8C04538A) ported readable: src/fight/byte_decode.c, proved
  against the retained generated translation by
  tests/byte_decode_replay.c (10 differential cases).  It pops a word off the
  caller's stack, pushes it on its own stack, copies its four bytes into the
  object at +8..+11 - in the natural order or turned around, as a table's entry
  says - and writes the answer at the object's +20: -1 when the object's first
  byte equals the mark, the caller's *next* word when the byte is at or above
  the limit, and zero otherwise.  Three details the port has to keep: the
  bytes are read back **out of the stack** (the push is part of the contract);
  the table's base is a **signed halfword added to a 32-bit word**, so a port
  that treats it as a stride reads a different address and shows up as an
  out-of-window read rather than a wrong value; and the answer's three arms
  each end in a branch whose **delay slot is the store**.  The byte-order
  test's T bit is *unobservable* - the mark's `cmp/eq` overwrites it - so that
  one is free.  docs/re/byte_decode.md.
- Node rotation (0x8C09F83C) ported readable: src/fight/node_rotate.c, proved
  against the retained generated translation by
  tests/node_rotate_replay.c (6 differential cases).  It turns seven
  twelve-byte records around - each holding two floats eight bytes apart - by
  the angle the caller leaves in FR4 and FR5, and then moves the root's three
  coordinates by FR6.  Two details the port has to keep: the second
  coordinate is a **fused** multiply-add (`vf3_fpu_mac` rounds once, a
  multiply and an add round twice, so the port cannot write `a * b + c` in C);
  and the loop's counter is decremented **at the top** while the branch that
  ends the loop is at the bottom, so the T bit the caller sees is the last
  iteration's.  docs/re/node_rotate.md.
- Motion VM step (0x8C0CB8AC) ported readable: src/fight/scale_step.c, proved
  against the retained generated translation by
  tests/scale_step_replay.c (7 differential cases).  When the mode byte's low
  four bits say 1, it reduces the VM's step count by sixty, makes it positive,
  parks it in **FPUL** and writes `constant_two * count + constant_one` into
  the caller's structure and into the structure the VM names.  Three details
  the port has to keep: the mode byte is **masked to four bits** before it is
  compared (so 17 is a step and 9 is not); the count is made positive and *that*
  value goes into FPUL; and the scale is a **fused** multiply-add.
  docs/re/scale_step.md.
- Record repack (0x8C043A7C) ported readable: src/fight/record_copy.c, proved
  against the retained generated translation by tests/record_copy_replay.c
  (4 differential cases).  It copies twenty-four records out of a table and
  into a destination array, and the two records do not have the same shape:
  the source's bytes 0..3 and 8..11 and its words 16 and 20 become the
  destination's bytes 0..3 and 4..7 and its words 8 and 12.  Four details the
  port has to keep: the table is read through **two indirections** (the pool
  gives the table, the table's cell gives the source's base) and the first
  record is **+0x28** into that base; the source's records are 0x2C apart and
  the destination's 0x18; the loop's exit test is the **T bit** of a compare
  the body has already bumped, so the T bit the caller sees is the last
  iteration's; and the bytes are **sign-extended** into the register they
  travel through.  docs/re/record_copy.md.
- Float blend (0x8C03E810) ported readable: src/fight/float_blend.c, proved
  against the retained generated translation by tests/float_blend_replay.c
  (4 differential cases).  It copies four floats out of an array and into a
  structure of four slots, and then writes a weighted sum over three of the
  slots back into the first one:
  `slot0 = weight_a * slot2 + weight_b * slot1 + weight_c * slot3`.  The first
  source float is therefore dropped.  Three details the port has to keep: the
  two slot addresses the blend reads back are **pushed on the stack** and
  popped again by the `rts`, so the frame is part of the contract; the blend
  is a multiply and two **fused** multiply-adds, so it cannot be written as an
  expression of C floats; and the array's step is **eight bytes when the
  FPSCR is double** and four otherwise.  docs/re/float_blend.md.
- Table unpack (0x8C06D792) ported readable: src/fight/float_table.c, proved
  against the retained generated translation by tests/float_table_replay.c
  (6 differential cases).  It looks a table entry up by the low **four** bits
  of an index byte - the entries are **sixty-four bytes** apart - and unpacks
  it into two structures: the entry's two halfwords go into the first
  structure at its +32 and +34, and they are **swapped** on the way, and the
  entry's three floats go into the second structure at the pool's offset, at
  eight bytes below it and at four below that.  Two details the port has to
  keep: the second structure is reached through **two** indirections (the pool
  gives a cell, the cell gives the structure), and the offset is a **signed**
  halfword, so it can point below the structure.  docs/re/float_table.md.
- Mode index (0x8C038990) ported readable: src/fight/mode_index.c, proved
  against the retained generated translation by tests/mode_index_replay.c
  (9 differential cases).  It turns a mode flag into an index into a table:
  four flags are constants (8, 16, 32 and 64) and four live in the literal
  pool, and a flag that is none of them is **left alone**.  Two details the
  port has to keep: the guest compares the four constants against a **copy** of
  the flag it made in `r0`, while the four pool flags are compared against the
  flag itself; and the **T bit** the caller sees is the one of the comparison
  that answered, so it is set on a hit and cleared when no flag matched.
  docs/re/mode_index.md.
- Structure init (0x8C036A58) ported readable: src/fight/range_init.c, proved
  against the retained generated translation by tests/range_init_replay.c
  (4 differential cases).  It sets up a forty-four byte structure: mostly
  zeros, but four words in the middle carry a range whose shape depends on a
  **word behind a pointer** the pool gives - `0, -1, 0, 0` when that word is
  zero and `-1, 0, -1, -1` when it is not.  Three details the port has to
  keep: the branch's **delay slot** sets the marker on both paths; the two
  paths do **not** share their writes (one of them stores the structure's
  `+20` in the delay slot of the branch that leaves it); and the word that
  lands in the structure's `+36` is stored in the **`rts`'s delay slot**.
  docs/re/range_init.md.
- Entry copy (0x8C06D7D6) ported readable: src/fight/entry_copy.c, proved
  against the retained generated translation by tests/entry_copy_replay.c
  (6 differential cases).  It looks a table entry up and copies some of its
  fields into a structure **twice**, once at each of the two signed halfword
  offsets the pool holds.  Four details the port has to keep: the index is the
  **whole** byte (the table has 256 entries of sixty-four bytes - the sibling
  function at 0x8C06D792 masks the same byte to four bits, so the two read the
  same table at two different depths); the two groups **can overlap** and the
  second one is written later, so it wins; the entry's three bytes are
  **sign-extended** into the registers they travel through; and the last float
  is stored in the **`rts`'s delay slot**.  docs/re/entry_copy.md.
- Clamp pair (0x8C08DCB0) ported readable: src/fight/clamp_pair.c, proved against
  the retained generated translation by tests/clamp_pair_replay.c (14 differential
  cases).  It takes two numbers (r4 and r5) and writes four limited values: the
  first number clamped into one range (twice, to r6 and to the caller's frame)
  and the second number clamped into two *different* ranges.  The bounds are
  signed halfwords in the pool; two of the four destinations are addresses the
  caller leaves in its own frame, eight bytes above the callee's stack pointer.
  Three details the port has to keep: the **low** bound is tested before the
  high one, so a value below the low bound is never compared against the high
  one (a range whose bounds are the wrong way round tells the two apart); the T
  bit the caller sees is the one of the **last** comparison, which is the
  fourth limit's; and the limited values travel in r13, r14, r1 and r4, which
  the guest puts back from the stack - the last pop is the **`rts`'s delay
  slot**.  The third limit is dead: it repeats the first and the fourth
  overwrites the T bit it leaves.  docs/re/clamp_pair.md.
- Capped move (0x8C08DD5C) ported readable: src/fight/move_cap.c, proved against
  the retained generated translation by tests/move_cap_replay.c (9 differential
  cases).  It knows two positions - the one the object had at the start of the
  frame (r4, r5) and the one it has now (*r6, *r7) - and moves the current one
  by the difference, but never by more than the longest movement the literal
  pool holds.  It is the 2D sibling of the already-ported `aim_step`
  (0x8C093768) and shares its epsilon (1e-7).  Four details the port has to
  keep: the length comes from **fsra**, the SH-4's *approximate* reciprocal of
  the square root, so it is not `1/sqrt` in C; the squared length is a
  **fused** multiply-add; the factor is compared as an absolute value, which
  the guest does by **masking the sign bit off the float's bits**; and the
  difference is only truncated when it is scaled - a short movement keeps the
  *integer* difference.  docs/re/move_cap.md.
- State advance (0x8C06BEA4) ported readable: src/fight/state_advance.c, proved
  against the retained generated translation by tests/state_advance_replay.c (23
  differential cases).  It is handed two words - an **entry counter** (r4, of
  which only the low four bits are used) and a **count** (r5) - and a kind in
  r6.  The counter steps forward and wraps at sixteen (1, 2, ... 15, 0, 1, ...);
  when it is at zero the guest counts down instead, restarting the counter at one
  and taking one off the count, or - with the count at zero - leaving both at
  zero.  It also maintains a byte of **kind flags** (the pointer to it is a word
  in the pool at 0x8C06BFBC): the sixth register picks the kind, a table in the
  pool (0x8C06BFC0) says what kind the current entry is, and the guest masks the
  flags with the kind's mask (0x8C06BFAC / 0x8C06BFAE) and sets that kind's bit
  only when the table has a non-zero byte there.  The counter is only looked up
  when it is not zero, so the counting path leaves the flags alone.  Four details
  the port has to keep: the **`bf/s` branches when the T bit is clear**, so the
  table lookup is the *not zero* path; the **`/s` delay slot runs on both
  paths**, so the counter the guest writes back is always one more than the
  masked counter; the value written back is **masked again**, so the word's high
  bits are dropped and the counter wraps at sixteen; and the counting path
  writes **one**, not zero (the `bra`'s delay slot).  One thing here cannot be
  observed: the flags byte is read signed and the mask is a signed halfword, but
  only the low byte of the and-ed value reaches the RAM, and `&`/`|` are
  bitwise - so no sign extension can change the byte that is written.
  **0x8C06BEA4 has no row in `docs/decomp_status.csv`**, so unlike the band
  probe the chain here is only *readable port == generated translation*: no
  corpus was ever captured for this entry, so the third link (== oracle) is
  missing and cannot be closed offline.  docs/re/state_advance.md.
- Record kind (0x8C078044) ported readable: src/fight/record_kind.c, proved
  against the retained generated translation by tests/record_kind_replay.c (30
  differential cases, 49/49 mutations caught).  It is handed a record (r5 is
  the base, r7 an index into it) and the flag word the caller left in its
  frame.  The record keeps a **kind** byte (the pool's offset at 0x8C07815A
  plus the index), a **state** byte (0x8C07815C) and a source byte (0x8C07815E)
  that gets copied to two places: the destination offset (0x8C078160) plus the
  index, and the source offset plus 51.  With no kind yet, the flag word's low
  four bits decide - zero or fifteen mean the record is complete, anything
  else gives it a kind of one and takes the four bits into the state byte.
  With a kind, a **gate** mask (0x40000000, from the pool at 0x8C07816C) is
  tested against the caller's word; when the gate is shut, three tests have to
  hold - the state byte is four, the caller's mode word has bit two CLEAR, and
  the flag word's low four bits are one - and then the byte is copied and the
  kind cleared.  Otherwise the state byte joins the flag word, and if the
  merged value is fifteen (or the kind byte was one) the kind is cleared, else
  the kind byte counts down.  Details the port has to keep: the plain `bf`
  branches when the T bit is CLEAR, so the mode word's bit two must be clear
  for the three tests to fall through; the two copies leave the write address
  in `r7` and in `r3`; `dec r14` takes down the *kind* byte; and the caller's
  three frame words sit at the **entry** stack pointer + 0/4/8.  Three things
  cannot be observed: the sign extension of the bytes it reads (every one is
  masked back to eight bits before use), and the T bit of the kind, gate and
  mode tests (the guest writes the T bit again before it returns).
  **The chain here is closed on all three legs**: tests/record_kind_oracle.c
  replays the captured fight states (the corpus in
  extract/analysis/goldens_78044/f_0c078044.cases, eight RAM cases over five
  windows) through the readable port and matches the oracle's whole register
  file and every exit byte - *readable port == generated translation == gap
  unit == oracle*.  The corpus does not hold the literal pool (it is the
  ROM's, not runtime state), so the test supplies the six words the guest
  reads - constants of the image, not part of the captured state.
  docs/re/record_kind.md.
- Fight-state ladder (0x8C08B89C) ported readable: src/fight/state_ladder.c,
  proved against the retained generated translation by
  tests/state_ladder_replay.c (34 differential cases).  It is the second half
  of the counter updater (0x8C08B7EE, whose src/fight/cntup.c calls it
  "callee-1"), it is **call-free**, and it is **off-baseline** - the inventory
  jumps from f_8c08b836 to f_8c08bb26 - so it was a gap leaf in the ledger's
  gap.  It is hot: the oracle's own census of the state-7 tick has it at two
  calls and 378 self-steps, the biggest single count in its neighbourhood.
  It folds six flag bits into the frame's word at F+0 (the state struct's
  flags, the fighter's flags, the ladder's own counter at the pool's offset
  0x1bce, the fighter's byte at +0x3b and word at the pool's offset 0x1b98,
  and a threshold the task's burst byte picks) and steps the task's counters
  (A+22, A+24, A+28, A+30, A+32, A+34, A+36, A+38, A+0x85, A+0x86).  Details
  the port has to keep: the guest's frame offsets are **decimal** (F+12, F+16,
  F+20, F+24, F+28, F+32, F+36, F+44, F+48) and the two struct pointers sit
  at F+72 and F+76; the `shld` at 0x8C08B8EE shifts the pool's top bit
  *right* and gives **zero** when the count's low five bits are zero; a `/s`
  branch's delay slot spills into the scratch word below the saved registers
  on **both** paths; the counter decrements saturate (A+30 stays zero, A+24
  and A+20 are left alone); and the `rts` pops r14 in its delay slot.  Three
  things cannot be observed: the sign extension of the byte reads, the T bits
  the guest overwrites before it returns, and the delay-slot spills that a
  later spill overwrites.  **The oracle leg is closed through the caller**:
  `src/fight/cntup.c` used to model the ladder a second time and now
  *calls* the readable port (the private frame is handed over as a RAM
  window), so `cntup_replay` is a replay of the readable ladder - 8/8 PASS on
  the goldens_b7 ten-window capture, whose task-struct window witnesses the
  ladder's writes (with the per-call counter broken the same replay fails on
  every case).  The ladder's *frame* is in no checked window, so that part
  rests on the differential alone.  The ledger row adds 620 B
  (405,744 -> 406,364).  docs/re/state_ladder.md.
- Fight-state resolver (0x8C08E68C) ported readable: src/fight/state_resolve.c,
  proved against the retained generated translation by
  tests/state_resolve_replay.c (20 differential cases) and against the **oracle**
  by tests/state_resolve_oracle.c (192/192 on the fight_all_cases corpus and
  256/256 on the fight_release_cases one).  It resolves the two fighters'
  records into one output struct: 237 instructions, body 0x0C08E68C..0x0C08E8FE
  (626 B), **off-baseline** (the inventory's `f_8c08e6a8` starts 28 bytes later,
  so the entry is a gap leaf), and hot - the state-7 census has it at one call
  and 171 self-steps.  It picks the row from the output struct's flag word (0x40
  -> the second table's row at 452, 0x80 and 0x100 -> the row at 456), copies
  the words the two records share with the output struct, and resolves one
  3-float vector per record out of three sources in the record (its own words at
  0x10, the pool's offset 1072, the pool's offset 496), negating the third
  component.  A helper (0x8C09553C, called through a pointer in the pool) may
  add a correction; it is called only when the record's count carries the bit
  8192 and the "both" word says so.  Details the port has to keep: the pool is
  read at run time (a replay has to supply it as a window; the oracle's capture
  carries the pool as its first window), the `0.4` is negated **only** when the
  count carries the high mask, the helper's "both" word is read into r3 on the
  first call and into r2 on the second (the guest leaves the registers behind),
  and the return pops r14 in the delay slot of the `rts`.  One thing cannot be
  observed: the width of the *first* halfword store, because the next store
  overwrites the bytes a word store would spill - the mutation list breaks the
  last halfword store instead, whose spill nothing overwrites.  66/66 mutations
  caught.
  **The oracle leg needs a hook that serves only this entry**: the readable
  table shadows the helper's leaves (the tree's `sin_u16`/`cos_u16` sit at
  0x0C03A6E0/0x0C03A140 and leave a different r4 than the code the oracle ran),
  so the plain `vf3matrixfamily` route with VF3_READABLE=1 gives 175/192 and is
  not this port's oracle leg.  The ledger row adds 82 B (406,364 -> 406,446):
  the union is a body-range union, and `f_8c08e6a8`'s ported body already
  covers 544 of the 626 bytes.  docs/re/state_resolve.md.
- Fighter-vector rotator (0x8C06DEC6) ported readable: src/fight/state_rotate.c,
  proved against the retained generated translation by
  tests/state_rotate_replay.c (10 differential cases) and against the **oracle** by
  tests/state_rotate_oracle.c (192/192 on the fight_all_cases corpus and 256/256 on
  the fight_release_cases one).  It takes the fighter's struct through a global,
  turns the struct's vector at the pool's offset 256 by the angle the struct carries
  in its halfword at +30, and writes two results back: the turned vector at the
  pool's offset 984 and a normalised pair at 968.  99 instructions, body
  0x0C06DEC6..0x0C06DF8C (198 B), **off-baseline** (the inventory has `f_8c06ddbc`
  and `f_8c06dece`; the entry sits in the gap between them), and hot - the state-7
  census has it at one call and 89 self-steps, with the rotation helper 0x8C09553C
  at three calls and 99 self-steps.  The turn is done by the helper on a two-float
  frame the guest fills with `(-1.0, 0.0)`, so the frame comes back as
  `(-cos, -sin)`; the normalised pair is the midpoints of the struct's vectors at
  0x70/0xb8 and 0x78/0xc0, combined with the turned vector by two fused macs, and
  **the sign of the result (the T bit) picks the order** the four floats are stored
  in.  Details the port has to keep: the pool is read at run time (the offsets 256,
  984 and 968, the global and the helper's address), the two constants the guest
  reaches through a PC-relative address (-1.0 and 0.5) are read from the image too,
  the source vector's second float is **eight** bytes after the first (+0x108, not
  +0x104), the turned vector is stored **before** fr15 is reused (so the port keeps
  it in its own variable), the guest's own `0.0` into the frame is observable (the
  stack is not clean), and the return pops r14 in the delay slot of the `rts`.
  41/41 mutations caught.  **The oracle leg needs the same hook the resolver
  needs** - one that serves only this entry, because the readable table shadows the
  helper's leaves (0x0C03A6E0/0x0C03A140).  The ledger row adds 8 B
  (406,446 -> 406,454): the union is a body-range union, and the neighbouring
  ported entry `0x8C06DECE` already covers 190 of the 198 bytes.
  docs/re/state_rotate.md.
- Fight queue family (0x8C038570 reset / 0x8C038590 push / 0x8C0385C0 pop) ported
  readable: src/fight/queue_ops.c, proved against the retained generated
  translation by tests/queue_ops_replay.c (13 differential cases) and against the
  **oracle** by tests/queue_ops_oracle.c (1,024 reset cases, 880 push cases and 81
  pop cases).  The three share one struct and two global arrays, whose addresses
  the literal pool holds (0x0C0385F0 -> the struct 0x0C16B880, 0x0C0385F4 -> the
  first array 0x0C1A5720, 0x0C0385F8 -> the second 0x0C1A57E0).  The struct's
  halfword at +6 is the counter, the words at 44/48 and 56/60 carry the pair the
  arrays hold, and the capacity is 48.  The reset empties the queue and seeds the
  struct from the arrays' first slots; the push appends the struct's two words at
  the counter's **new** value and refuses with -1 once the counter has reached
  the limit; the pop takes them back at the counter's **old** value and refuses
  with -1 when the counter is not above zero.  All three are **off-baseline**
  leaves and hot (the state-7 census has the reset at 10 calls/110 self-steps,
  the push at 4/76 and the pop at 4/72).  Details the port has to keep:
  **`cmp/ge r3,r5` sets T = (r5 >= r3)**, so the queue is full once the counter has
  *reached* the limit (the corpus' own SR goes 0x60000001 -> 0x60000000 on a push
  out of an empty queue - the first port had the comparison the other way round
  and the corpus caught it); the **two arrays are 48 words apart**, so the first
  array's slot 48 *is* the second array's slot 0 and the fixture models them as
  the one contiguous space they are; the counter is a **halfword, sign extended**
  (the captured fight only ever shows it at 0 - the push takes it to 1 - so the
  sign extension is proved by the differential's negative-counter cases); a `/s` branch runs its
  delay slot on both paths, so the refusal's -1 is written by the delay slot of
  the `rts` (into r6 for the push, into r5 for the pop); the reset computes **no**
  comparison and must not touch the T bit; and the pop writes the struct's words
  at 44 and 56 **only** - the copies at 48 and 60 keep their old values, so the
  fixture gives the four words distinct values.  51/51 mutations caught.  **The
  pop has no corpus of its own** - nothing in the captured fight reaches it as a
  watched entry - so its oracle leg is indirect: the readable pop was substituted
  into the two corpora whose call tree contains it (65/65 and 16/16 cases), and
  the test counts the calls so a corpus that never reaches the pop cannot pass
  vacuously.  Those corpora touch a device register, so the sidecar loader (the
  XF registers, the FPUL, the GBR, the banked registers and the **device tape**)
  moved into tests/oracle_sidecars.h, shared with the chain's own harness.  The
  ledger rows add 106 B (406,454 -> 406,560): all three are off-baseline, so
  their rows are worth their own body span.  docs/re/queue_ops.md.
- Packed-attribute expansion (0x8C09D5AE) ported readable: src/fight/pack_expand.c,
  proved against the retained generated translation by tests/pack_expand_replay.c
  (6 differential cases) and against the **oracle** by tests/pack_expand_oracle.c
  (the 8-case corpus extract/analysis/coverage_65_natural_contracts_v1_cases/
  f_8c09d5ae.cases: 8/8, the readable port served the entry 8 times).  45/45
  mutations caught.  The function is a self-contained leaf (no calls, no FP): it
  expands the **sixteen packed bytes** a record's table entry points at into
  sixteen groups of four two-bit fields.  The literal pool holds the table
  (0x0C09D6DC -> the address of a pointer -> the table's base), the record's
  offset of its packed byte (0x0C09D6CE -> 8127) and its offset of the
  destination (0x0C09D6D0 -> 7424); the record's halfword at +60 names the
  entry, counted from one, and each entry carries three offsets from the
  table's base.  The ledger row adds 182 B (406,560 -> 406,742): the entry is
  off-baseline, so its row is worth its own body span.  186 further corpora
  reach it.  docs/re/pack_expand.md.
- Fight state flag (0x8C0B0FD2) ported readable: src/fight/state_flag.c, proved
  against the retained generated translation by tests/state_flag_replay.c
  (14 differential cases) and against the **oracle** by tests/state_flag_oracle.c
  (fight_all_cases 277/277 and fight_release_cases 341/341; the readable port
  served the entry 277 and 341 times).  39/39 mutations caught.  The function is
  a self-contained leaf (no calls, no FP): it sets **one of two bits** in a
  state word, or nothing.  The pool holds the offset of the value's halfword
  (0x0C0B1070 -> 0x1494), the two bands' four bounds (0x0C0B1072 -> -5460,
  0x0C0B1074 -> -27300, 0x0C0B1078 -> 5460, 0x0C0B107A -> 27300), the two
  bits (0x0C0B1076 -> 0x0800, 0x0C0B107C -> 0x1000), the gate's mask
  (0x0C0B1094 -> 0x00A02000) and the xor constant (0x0C0B1098 -> 0x00008000).
  The two bands are mirror images and **answer the opposite way round**: in the
  middle band a clear parity bit sets the low bit, in the high band it sets the
  high one.  The ledger row adds 96 B (406,742 -> 406,838): the entry is
  off-baseline, so its row is worth its own body span.  24 further corpora
  reach it, and the state-7 tick calls it twice.  docs/re/state_flag.md.
- Fight bit allocator (0x8C038860) ported readable: src/fight/bit_alloc.c, proved
  against the retained generated translation by tests/bit_alloc_replay.c
  (8 differential scenarios) and against the **oracle** by
  tests/bit_alloc_oracle.c (next_dev_cases 194/194; the readable port served
  the entry 194 times).  40/40 mutations caught.  The function is a
  self-contained leaf (no calls, no FP): it takes the **first free bit** of a
  table of 32-bit words and answers with the bit's number in the whole table
  (the word's index times 32, plus the bit's number inside the word); a table
  with no free bit answers -1 and writes nothing.  The pool holds the address
  of the count (0x0C0389C8 -> 0x0C0EA38C, and the count itself is 33) and the
  table (0x0C0389CC -> 0x0C19CC2C, whose first entry points at the words at
  0x0C2E185C); a word of 0xFFFFFFFF is an **exhausted slot**, not a free bit,
  and the guest skips it and moves the answer's base up by a whole word.  The
  ledger row adds 126 B (406,838 -> 406,964): the entry is off-baseline, so its
  row is worth its own body span (the body ends at the `rts`'s delay slot,
  0x0C0388DE).  2 further corpora reach the entry.  docs/re/bit_alloc.md.
- Save-operation name selector (0x8C0374B0) ported readable in its own
  subfolder: **src/fight/readable/vmu_cmd_name.c** (the first entry-port landed
  under the `readable/` directory), proved against the retained generated
  translation by tests/vmu_cmd_name_replay.c (10 differential cases over all
  seven known command ids and three unknowns).  8/8 mutations caught.  The
  function is a self-contained leaf (no calls, no FP, no stack): it maps a
  save-operation command id in r4 to the **address** of its ASCII name in the
  pool ("NOP", "CONNECTED", "DISCONNECTED", "FORMAT DISK", "DELETE FILE",
  "LOAD FILE", "SAVE FILE", else "UNKNOWN OPERATION" - the pool at
  0x0C03754C..0x0C037564 and the fallback at 0x0C037568 point at 0x0C0CCD14..
  in the image).  Two details the port has to keep: the **T bit** the guest
  leaves is set on a match and clear on the fallback (the matching/`0xc`
  compare), and **r0 is overwritten twice** (the entry `mov r4,r0`, then the
  pool word), so the answer is the string address, never the id.  The body is
  a leaf inside `f_8c03746a`'s already-ported body, so the row (size 80) adds
  **0** address-union bytes; there is no corpus for the entry itself, so the
  chain is only readable == generated (no oracle leg).  docs/re/vmu_cmd_name.md.
- Float division / reciprocal helper (0x8C0533A4) ported readable:
  `src/fight/readable/fdiv.c`, proved against the retained generated
  translation by `tests/fdiv_replay.c` (9 differential cases over every branch
  - infinity, NaN, zero, two denormals and three normals, one of them the
  corpus' own `0xc0000000`) and by the mutation gate (15/15 caught).  The
  input's bits arrive in fr0 and travel through a transient stack slot into r0;
  the body reads the exponent byte of `2*r0`, decides between infinity
  (`0xff`, zero mantissa), NaN (`0xff`, non-zero mantissa), zero/denormal
  (`0x00`) and the ordinary path, and folds the answer through one shared
  carry-rotate pack into a two-word cell the caller leaves at sp+16 (**r3** in
  `cell[0]`, **r0** in `cell[1]`), restoring `r3 r2 r1 r0` from the stack and
  ending at sp+20.  Two details the port has to keep: the denormal normaliser's
  loop back-edge returns to the *decrement*, not to the leading shift (the
  first version looped back to the shift and the differential caught it on the
  smallest denormal); and `r1 & 0xff` is an identity - `r1` is already the top
  byte, so removing the mask is unobservable and is not in the mutation list.
  The body is off-baseline (the inventory jumps `f_8c0532ca` to `f_8c0535a2`),
  so the row (size 116) adds **116** address-union bytes.  The generated
  translation still serves the entry and replays all four of its corpora (269
  cases), the readable port is byte-for-byte that translation, and the oracle
  leg now closes **directly**: `tests/fdiv_oracle.c` (`vf3fdivoracle`) routes
  the readable port itself over the per-entry `.cases` corpus and passes
  **40/40 cases** (the whole register file - all 37 registers including
  r4-r14, macl and mach -, SR, T bit, the exit PC, the OOB counter and every
  RAM byte) - the corpus carries the literal pool in its own window and
  touches no device register, so no sidecars are needed.
  docs/re/fdiv.md.
- Tenpp leaf structure filler (0x8C0C103C) ported readable:
  `src/fight/readable/tenpp_fill.c`, registered as `tenpp_fill`, proved
  against the retained generated translation by `tests/tenpp_fill_replay.c`
  (5 differential cases over five node/cell pointer layouts) and by the
  mutation gate (11/11 caught, tests/tenpp_fill_mutations.json).  A 72 B
  call-free leaf that fills a node at r4 - five 0xff bytes at +16..+20,
  cleared halfwords +22..+30 and +32..+40, cleared words +44..+60 - and
  clears the auxiliary cell word at r5+20, leaving r0 = 0x28 (the last
  offset), r3 = r4+16, r5 = the widened 0xff (-1) and r6 = 0, then
  tail-returns through r16; nothing else moves (r4, the stack pointer and SR
  are untouched).  The oracle leg closes directly: `tests/tenpp_fill_oracle.c`
  (`vf3tenppfilloracle`) routes the readable port itself over the per-entry
  `.cases` corpus tenpp_arch_third_cases/f_8c0c103c.cases and passes
  **128/128 cases** (whole 37-register file and every byte of the single
  0x2000 window at 0x0c404000, which carries both the node and the cell) -
  the leaf touches no device register and no stack, so no sidecars or supplied
  pool are needed, exactly like fdiv.  docs/re/tenpp_fill.md.
- Indexed table probe (0x8C040378) ported readable:
  `src/fight/readable/table_probe.c`, registered as `table_probe`, proved
  against the retained generated translation by `tests/table_probe_replay.c`
  (9 differential cases over nine index layouts) and by the mutation gate
  (14/14 caught, tests/table_probe_mutations.json).  A 62 B call-free
  integer-only leaf that stores r4 into a transient stack slot at sp-4 (sp
  restored at the return, so r15 is net unchanged), reads it back into r2 and
  returns -1 with T clear when r4<0 (r1/r3 preserved), -1 with T set and
  r1=8 when r4>=8, else tbl[12*r4] (stride twelve, base pointer read from
  the pool 0x0c0403bc) with r1=the base and r3=r4: a 0xffffffff entry gives
  -2 with T set, any other entry 0 with T clear.  The oracle leg closes
  directly: `tests/table_probe_oracle.c` (`vf3tableprobeoracle`) routes the
  readable port itself over the per-entry `.cases` corpus
  seventh_c5_cases/f_8c040378.cases and passes **8/8 cases** (whole
  37-register file, SR's T bit, every byte of the three windows that carry
  the pool, the table and the transient stack slot) - the leaf touches no
  device register, so no sidecars or supplied pool are needed.  docs/re/table_probe.md.
- Four-threshold counter selection (0x8C0C10A2) ported readable:
  `src/fight/readable/counter_select.c`, registered as `counter_select`,
  proved against the retained generated translation by
  `tests/counter_select_replay.c` (6 differential cases over six mask/hw_ce
  layouts) and by the mutation gate (15/15 caught,
  tests/counter_select_mutations.json).  A 124 B call-free integer-only leaf
  that keeps two running selection counters (r6 even from 0, r5 odd from 4),
  for each of the four pool masks (the i16 constants at 0x0c0c11ce/d0/d2/d4/d6)
  hands out one counter and advances it (tests 1..3 advance, test 4 does not),
  and writes the four handed-out values as halfwords at +0x26 into base,
  base+0x2c, base+0x58 and base+hw_ce (base read from the pool 0x0c0c11e0;
  r13/r14 restored, r15 net flat, r0 = 0x26, r2 = (uint32_t)m3, r3 =
  base+hw_ce, SR T from (m4 & r4) == 0).  The oracle leg closes directly:
  `tests/counter_select_oracle.c` (`vf3counterselectoracle`) routes the
  readable port itself over the per-entry `.cases` corpus
  next_combined_cases/f_8c0c10a2.cases and passes **70/70 cases** - the
  three windows carry the pool, the target structure and the stack, and the
  leaf touches no device register, so no sidecars or supplied pool are
  needed.  docs/re/counter_select.md.
- Two-byte color scale (0x8C0563AC) ported readable:
  `src/fight/readable/byte_color.c`, registered as `byte_color`, proved
  against the retained generated translation by `tests/byte_color_replay.c`
  (3 differential cases over three single-precision channel layouts) and by
  the mutation gate (15/15 caught, tests/byte_color_mutations.json).  An 80 B
  call-free branch-free FP leaf that reads three source floats through a pool
  pointer (ptrA at 0x0c056504), scales them by the constant at 0x0c056508,
  unpacks two packed bytes at [r4+4]/[r4+6] into three byte channels,
  converts them to floats and scales those by the first three, and writes the
  three results down a run of the output base read from 0x0c056510 (fr0@out,
  fr1@out-w, fr2@out-2w, w = FPSCR.PR?8:4; the FP results ride in the FR
  register bank, not locals, because the final stores emit the bank); r0 =
  0x0c056508, r1 = out-2w, r2 = lo's low byte, r4 += 8, r5 = lo's high byte,
  r6 = hi's low byte, SR untouched (no compares), FPUL = hi's low byte.  The
  oracle leg closes directly: `tests/byte_color_oracle.c`
  (`vf3bytecolororacle`) routes the readable port itself over the per-entry
  `.cases` corpus tenpp_arch_third_cases/f_8c0563ac.cases and passes
  **128/128 cases** - the windows carry the pool, the source floats, the
  output/bytes/scratch and the rest of the captured state, and the leaf
  touches no device register, so no sidecars or supplied pool are needed.
  The corpus exercises only single precision (fpscr 0x00040001, PR clear),
  so the tests and the proof are single-precision; the double-PR width
  ternary is carried for fidelity but is not evidenced by any captured
  state.  docs/re/byte_color.md.
- Four-list gated max walk (0x8C061910) ported readable:
  `src/fight/readable/max_walk.c`, registered as `max_walk`, proved against
  the retained generated translation by `tests/max_walk_replay.c` (6
  differential cases over six list layouts incl. all-empty and gated) and by
  the mutation gate (16/16 caught, tests/max_walk_mutations.json).  A 136 B
  call-free integer-only leaf that reads the fight structure's address from
  the pool at 0x0c061a0c and searches four linked lists over [node+16]
  (value), stepping a node by its [+8] next: r7 from list A (struct+8,
  ungated) then list B (struct, gated by (node.gate & 4) == 0), r14 from
  list C (struct+0x1c, ungated) then list D (list at struct+0x14, gated),
  writing [r4] = r7 and [r5] = r14.  The two maxima start at 0 (r14 zeroed
  on entry, r7 starts from that r14), r12/r13/r14 are restored, r15 net flat,
  and the body leaves r0 = 0, r1 = the last gated value read, r2 = the last
  gate/next read, r6 = 0, and SR.T = 1; the 4-byte scratch slot at SP0-16
  (holding struct+0x14 on the way to list D) is part of the captured RAM and
  the differential checks it.  The oracle leg closes directly:
  `tests/max_walk_oracle.c` (`vf3maxwalkoracle`) routes the readable port
  itself over the per-entry `.cases` corpus
  advance_resume_061910_dev/advance_resume_061910_dev_8c061910/f_8c061910.cases
  and passes **512/512 cases** - the five windows carry the pool, the
  structure, the stack, the outputs and the node region, and the leaf
  touches no device register, so no sidecars or supplied pool are needed.
  docs/re/max_walk.md.
- Scene list walk (0x8C06233E) ported readable:
  `src/fight/readable/scene_walk.c`, registered as `scene_walk`, proved against
  the retained generated translation by `tests/scene_walk_replay.c` (9
  differential cases over nine node-list layouts incl. found, not-found,
  empty-table, enable-0 and the r4==thr boundary) and by the mutation gate
  (14/14 caught, tests/scene_walk_mutations.json).  A 62 B call-free
  integer-only leaf: it reads a threshold pointer from the pool at 0x0c06238c
  and a table base at 0x0c062384, writes a 16-bit enable flag to [r5] (1 when
  r4 >= *p1, signed, else 0), reads the flag back as a byte, looks the table
  up at base + 20*byte (stride twenty; byte is 0 or 1, so the two table slots
  are distinct), and walks the linked list (value at node+12, next at node+8)
  recording in r6 the first node whose value equals r4, then tail-returns
  r0 = r6 (a jmp @r16, so pr and r15 are untouched).  The body leaves r1 = 1
  on an enabled empty table (the enable=1 path sets r1 before the walk) or
  the last value read otherwise, r2 = byte, r3 = 20*byte, r5 = 0 (the walk's
  terminator), and SR.T = 1.  The oracle leg closes directly:
  `tests/scene_walk_oracle.c` (`vf3scenewalkoracle`) routes the readable port
  itself over the per-entry `.cases` corpus
  target_retained_scene_final_dev/f_8c06233e.cases and passes **272/272
  cases** - all of them "found" ones split between enable 0 and 1, so the
  empty/not-found arms are the differential's; the four windows carry the
  pool, the table/threshold region, the nodes and the stack, and the leaf
  touches no device register, so no sidecars or supplied pool are needed.
  docs/re/scene_walk.md.
- Slot-claim scan (0x8C062490) ported readable:
  `src/fight/readable/slot_claim.c`, registered as `slot_claim`, proved against
  the retained generated translation by `tests/slot_claim_replay.c` (9
  differential cases) and against the **oracle** by
  `tests/slot_claim_oracle.c` (506/506 on the
  continuation_allocator_pool_long_dev/f_8c062490.cases corpus).  A 42 B
  call-free integer-only leaf (no FP, no stack): it reads a base pointer from
  the pool at 0x0c062590 and a signed count from 0x0c06258a, scans `count`
  0x18-byte slots whose 16-bit tag at the slot start is read and masked to 16
  bits, marks the first slot whose low bit is clear by writing 1 (u16) to it
  and answers with its address in r0, tail-returning through r16; with no free
  slot inside `count` it answers r0 = 0.  The loop is a **do-while** (no
  pre-loop guard), so the first slot is always tested even when count <= 0; the
  mark and the read both go through the slot pointer (r4 == r6 throughout).
  Leaves r0 (found address or 0), r3 (last tag), r4/r6 (the found slot or one
  past the run), r5 = 1, r7 = the scan index, SR.T = 1 on both arms; r1, r2,
  r8..r14, r15 and r16 are untouched.  13/13 mutations caught
  (tests/slot_claim_mutations.json); the corpus is all *found* cases, so the
  exit arm and the count arithmetic are the differential's.  The oracle leg
  closes directly (no device registers, no supplied pool).  docs/re/slot_claim.md.
- **A `.cases` row names the entry blob *before* the window descriptors.**  The
  row is `in*37 out*37 <entry blob> <nwin> <base len>* <exit blob> <nexit>
  <base len>*`, so the *entry* blob is the token right after the 74 register
  values and the *exit* blob is the one after the window pairs.  Reading the
  wrong token does not fail - it reads the **exit** shadow and calls it the
  entry state, and the words then look already-taken
  (docs/re/bit_alloc.md).
- **A window offset has to stay inside its window.**  The corpus' table sits
  at `0x0C19CC2C`, which is offset `0x0C2C` from its window's base
  `0x0C19C000` - **not** `0x0CC2C`.  The larger offset puts the address
  `0x1000` past the window's end, the guest's read of the table's first entry
  falls out of the window, and the differential then fails with an
  out-of-window count instead of a register mismatch
  (docs/re/bit_alloc.md).
- **A mutation that turns the port into a non-terminating loop hangs the
  gate.**  `tools/mutate.py` runs the port's test with **no timeout**, so a
  mutation that makes the port spin forever does not fail the test - it stops
  the run, and it leaves the port's source **mutated** (the restore only
  happens when the run ends normally).  Inverting 0x8C038860's bit test is the
  obvious mutation to write and the one that cannot be used: with the branch
  inverted, a word with all its bits free walks the mask down to zero and the
  scan never ends.  The branch's sense is covered instead by a mutation that
  makes the **highest** set bit the free one (docs/re/bit_alloc.md).
- **The generated translation's `shad` is a signed variable shift, and the
  corpus pins it.**  The translator models `shad Rm,Rn` as "a negative count
  shifts right by the count's two's complement masked to five bits", which is
  not the SH-4 manual's "shift by half the count".  The oracle's own exit
  register settles it for this image: the second parity word 0xA6000000 comes
  out as 0xFFE98000, an arithmetic shift right by **ten** - the translation's
  model, not the manual's.  A port that follows the manual would replay
  neither the translation nor the oracle.  (0x8C0B0FD2, docs/re/state_flag.md.)
- **A filtered dump of a generated module can invert a branch.**  `build/fn.py`
  and `tools/adapter_body.py` print a module's blocks, and 0x8C0B0FD2's two
  `bf`s point at *opposite* arms - one at the high-bit write, one at the
  low-bit write - so a listing that loses a block turns one of them into its
  mirror image.  The **raw module source** is the authority
  (`src/fight/fight_adapters_2.c`, blocks `P_0c0b0fd2`..`P_0c0b1030`).
- **A comparison's transient T bit is unobservable when the next test
  overwrites it.**  0x8C0B0FD2's port writes the comparison and the branch as
  separate expressions; four of the comparisons' T bits are overwritten before
  the function returns, and the values *at* a band boundary take the other
  path, so flipping those T bits changes nothing the corpus or the
  differential can see.  The mutations that flip the **branch** are the
  observable ones, and they are in the list (docs/re/state_flag.md).
- **A boundary the corpus never reaches is a hole in the proof.**  0x8C0B0FD2's
  corpus values never land on a band boundary, so the comparisons' `<` and
  `<=` are interchangeable *in the corpus*; the differential's fixture has to
  carry the four boundaries itself.  The same goes for the corpus' own
  `ops.json`: it lists the **executed path**, not the body's instructions (38
  of the 48 here), so the arms it never ran are the differential's business.
- **A guest's dead stack push can leave no trace at all.**  0x8C09D5AE pushes
  the record on its stack and pops it again without using it - and the second
  push, of the two words it remembers, writes over the very same address, so the
  word the dead push leaves behind is overwritten.  The corpus' own exit RAM
  shows it in all eight specimens: the word at `sp - 4` ends as the second
  push's value, never as the record.  A mutation that changed the dead push's
  *value* was therefore **missed** by the differential and had to be left out of
  the mutation list, with the reason documented (docs/re/pack_expand.md).  The
  stack pointer's round trip around the dead push *is* observable - a port that
  skipped the pop would end four bytes lower - and that one is in the list.
- **A pool offset that can be negative breaks a fixture that does its
  arithmetic in unsigned.**  The SH-4 reads a pool offset with `mov.w`, so it
  is sign extended: an offset of `0x8000` is negative and the record's fields
  then sit *below* it.  The fixture has to apply the offset in signed
  arithmetic and its window has to reach below the record, or the fixture
  writes outside its own shadow (an access violation, not a wrong value).
- **The gap unit `src/fight/g78044.c` had three faults, all found by running
  it against the readable port of the same function (0x8C078044).**  (1) Its
  six stack reads were **eight bytes too high**: it added the guest's
  displacement to the *entry* stack pointer instead of to the live one, so it
  read the caller's words at entry+8/+12/+16 where the guest reads them at
  entry+0/+4/+8.  (2) The two pops were wrong by the same eight bytes.
  (3) At 0x8C0780BE and 0x8C0780EA it had `add r7,r3` the wrong way round
  (`r7 += r3` instead of `r3 += r7`), which moved the write address and the
  answer's r7.  The fix is oracle preserving: the old port matched the
  oracle's recorded exit state, so the words it read and the words the guest
  reads agreed in every bit the function looks at.  **Confirmed once the
  corpora came back** (extract/vf3tb-evidencias.7z): the *old* gap unit and
  the corrected one both replay `f_0c078044.cases` with an 8/8 match - the
  three faults were latent in those cases, which is exactly what the
  argument predicted.  **The caller's frame words sit at the entry stack
  pointer + 0/4/8** - `src/fight/af734.c`, whose 64 oracle cases confirmed
  it, reads them the same way.
- **The gap tool only counts the generated adapters.**  A call target that one
  of the *hand-written* modules already serves still shows up as unported:
  `0x8C040F1E` (the queue push) is implemented by hand in
  `src/fight/command_encoders.c` (`enqueue`, served as `vf3_audio_queue_c`),
  and the generated copies of it in the phase2, seventh-c and fight modules
  are shadowed.  The hand-written port even *bakes in* the literal pool's
  values (`0x0C19E218`, `0xA0800500`, `0xA0800400`) where the generated copy
  reads them from the pool at `0x0C040F68`.  Check a candidate with
  `tools/handwritten_entries.py <entry>` before porting it.
- **A scan for "not ported yet" has to know the readable registry's shape.**  The
  registry in `src/fight/readable.c` writes its rows as `{ 0x0c..., "name", fn,
  mask }`, so a scan that only looks for `case 0x...` and `entry == 0x...`
  misses every readable port.  The four compiler-runtime division helpers
  (0x8C042C20, 0x8C042CD4, 0x8C042D7C, 0x8C042E44) are ported in
  `src/fight/math_readable.c` and still look unported that way.  The same goes
  for the *call-free* filter: the generated modules follow a branch's **not
  taken** arm when they walk a body, so a walk that follows the last `goto` of
  a block misses the body of every conditional and the calls inside it.
  `tools/adapter_owner.py <entry> --body` shows the whole body, and
  `tools/handwritten_entries.py <entry>` answers the other half.
- **A differential passes even when the fixture is wrong.**  The first version
  of the counter test pointed the block's global straight at the block instead
  of at a header whose first word is the block; the reference then read the
  counter from an address outside every window, and the test still passed -
  both sides read the same uncaptured address and the out-of-window counter
  matched.  The counter was simply never exercised.  The word decoder's test
  walked into the same trap (the table's base laid out as a stride instead of
  a signed halfword), so **both new tests now fail on a non-zero
  out-of-window counter**, and `VF3_REPLAY_OOB=1` names the uncaptured read.
  A fixture that leaves a path reading outside the windows passes silently;
  the way to see it is to read the *translated* body's address chain and lay
  the fixture out for it.  **A read that falls inside a window but on the
  wrong part of it is not caught by any counter.**  The record repack's first
  fixture laid the records one stride too low, so both sides read the zero gap
  between the records and agreed on nothing while the out-of-window counter
  stayed at zero - the address was still inside a captured window.  The guard
  that does catch it is to check the result **against the fixture itself**,
  without consulting the generated translation: the destination's bytes have
  to be the source's bytes where the guest puts them.  A mutation the test
  cannot see is a path the test never reaches.
- **The ROM can be missing from the workspace while the disc is on the disk.**
  The evidence bundle does not carry `extract/exe`, and every porting tool
  reads `extract/exe/1ST_READ.unsc.bin`.  The retail binaries ship
  *unscrambled* (`docs/re/image_identity.md`), so `extract/exe/*.unsc.bin` is
  the raw `*.BIN` of the disc - `D:\emuladores\dreamcast\isos\[GDI] Virtua
  Fighter 3tb (US)\rip` in this workspace.  Copy them back and check the image
  against the capture maps before trusting it: `tools/image_check.py` compares
  every recorded (pc, opcode) pair with the image and only the REIOS BIOS
  vectors (`0x0c001000`-`0x0c001006`, which live in the firmware) may differ.
- **The SH-4 group-0 system family has the control select in bits 7-4, the
  operation in bits 3-0 and the register in bits 11-8.**  `0x0002` is
  `STC SR,Rn` (the game's own `stc sr,r0` at 0x8c060ea6), `0x0222` is
  `STC VBR,Rn` (the helper at 0x8c060eba) and `0x023A` is **`LDS SR,R2`** -
  the two families name different registers, so a decoder that reads the
  `0x?A` forms as `STS` mislabels every one of them.  `tools/sh4.py` had
  that mix-up and no `LDS` entry at all; both are fixed.
- **A TRAPA is modelled by failing closed, and the oracle agrees.**  Three
  ported, oracle-replayed entries contain a `TRAPA` (`0x8c046182`,
  `0x8c046220`, `0x8c04a1c0`) and all three emit
  `s->failed_pc=<pc>; return 0;` - the reference never returns from a trap,
  so the trap is not observable in a capture.  A body whose only
  unexpressible instruction is a `TRAPA` can therefore be promoted on the
  same model.
- **The registry has two entry addresses that are registered twice.**  `vf3_readable_find` returns the first match, so the second row of each pair
  can never be served: `0x0C042D7C` is registered as both `div_signed` and
  `mod_s32` (two ports of the same signed division), and `0x0C068FE4` as both
  `quad_node` and `terrain_quad_test`.  The dispatcher behaviour is right -
  the first row of each pair is the one the translation matches - but the
  second port of each pair is dead code, and `tools/recomp/readable_ledger.py`
  collapses the two rows into one when it derives the ledger.
- **The `out_regs` mask names registers with `FR(n)`, not `B(21+n)`.**  The
  ledger tool reads `FR(4)` as "FR4" but `B(25)` as "fr4" as well (it maps
  every `B(n)` with n >= 21 through the FR numbering), so a mask written with
  the raw bit numbers is mislabelled in `docs/readable_status.csv`.  The
  range-flag row had it wrong in both directions (it named FR0..FR4 while the
  port writes FR4..FR9); it is fixed now.  Write the FP registers as `FR(n)`.
- **A readable port is only as complete as the corpus it was written
  against.**  The six readable FPU ports (`0x8c070120/030c/06c4/08b0/0a84/0cf0`)
  were proved against a *boundary* corpus whose RAM shadows are gone, so they
  can no longer be re-verified.  A fresh capture with the restored oracle
  shows that they implement only the paths that corpus exercised: on the
  tail-transfer path the reference ends with `r0 = 0x20`/`0x24` (the
  continuation ran) while the ports end with `r0 = 0x18`, and one RAM byte
  differs (`0x7f` against `0xff`).  A corpus is evidence for the paths it
  covers, not for the body.  See `docs/re/oracle_recovery.md`.
- **The oracle is back; the gap bodies' wall is the seed plan, not the
  emulator.**  `tools/oracle/recover_oracle.py` stages the restored observer,
  seals it against the original control windows and re-verifies it (a fresh
  capture reproduces a recorded one byte for byte).  With it, the eight lost
  `u98` corpora were re-captured and 69 cases replay clean.  But the 151 gap
  entries in the high region still yield **no** usable case: the arena-seeded
  registers send the target into empty memory (`flags=1`, 342 specimens) and
  the REIOS BIOS spin burns the instruction budget (`flags=4`, 229).  Making
  that family replayable needs a per-entry seed plan, not a working emulator.
  See `docs/re/oracle_recovery.md`.
- **A lost tool is usually in the local evidence cache, not gone.**  The
  instrumented oracle (`tools/emu`, gitignored) was "missing" while its
  binaries sat in `C:\Users\celso\AppData\Local\vf3-decomp\audio-evidence`
  (`flycast_capsule_extended_v{1,2,3}.exe` plus their build directories) and
  on the capture drive.  Search the app-data cache and `D:\vf3-captures`
  before rebuilding anything: the *sources* of the observer are recoverable
  too (`tools/oracle/vf3oracle_v3.cpp` is the exact source of the v3 observer,
  `docs/re/patches/oracle_v3_from_pristine.patch` its delta against the
  pristine one).  `tools/oracle/recover_oracle.py stage|seal|verify` is the
  recipe, and it proves the observer by reproducing a recorded control window
  byte for byte.  See `docs/re/oracle_recovery.md`.
- **The start-up RAM fixture is applied while the savestate loads, so the
  state overwrites it.**  `VF3_RAM_PATCH` is read by the observer's `init()`,
  which runs *inside* the state load ("[vf3oracle] loaded N RAM fixture words"
  appears between "loading state" and "state loaded"), and the state then
  writes the region back to zero.  A fixture that has to survive the load
  belongs to the *seed variant* instead: the entry patch's `ram` lines are
  applied when the probe is armed, and the observer writes back and invalidates
  the cache lines it touches, so the guest executes the seeded code.
  `tools/oracle/isolated_probes.py --ram-image-seed` puts the image's own
  bytes there.
- **A capsule's raw bytes carry the recorder's format tag.**  The pristine
  oracle wrote `VF3CAP6`, the extended ones write `VF3CAP7`, so a fresh
  capture can never be byte-identical to an older recorder's file.  Compare a
  fresh capture with the *same* recorder's recorded output (and compare the
  older one semantically, with `tools/oracle/compare_original_samples.py`).
- **The native aim-frame port is concluded**: `src/native/motion_aim.c` builds
  both 0x8C09E060 (aim_frame) and 0x8C09E6B2 (aim_frame_b) natively, and
  `tests/native_motion_aimframe_replay.c` runs three cases (the first builder,
  the second, and the second with a clearance sum the guest's length exceeds)
  against the readable guest ports - all three match at ~2e-6, and 15/15
  mutations of the port are caught by `tests/native_motion_aimframe_mutations.json`
  (`python tools/mutate.py --port src/native/motion_aim.c --exe
  build/vf3nativemotionaimframe.exe --mutations
  tests/native_motion_aimframe_mutations.json --target vf3nativemotionaimframe`).
  docs/re/motion_aim.md records the reading.
- **The native pose quantiser (0x8C09F500) is ported as `src/native/pose_turns.c`**,
  closing the motion channel right after the orchestration.  A call-free leaf
  (truncates to ints, canonicalises the Euler x, writes the destination halfwords
  only on the two band edges, applies the kind-3 `z''` negation), proved by
  `tests/pose_turns_native_replay.c` (13 differential cases against the readable
  chain) and by the mutation gate (8/8 caught,
  `tests/pose_turns_native_mutations.json`, `python tools/mutate.py --port
  src/native/pose_turns.c --exe build/vf3nativeposeturns.exe --mutations
  tests/pose_turns_native_mutations.json --target vf3nativeposeturns`).
  docs/re/native_pose_turns.md.
- **The native pose point-wrap (0x8C09F5F8) is ported as `src/native/point_wrap.c`**,
  the leaf that folds one point back into the [-32768,32768] period and clips it
  to the clamp band.  Plain C float ops on the `vf3_native_aim` FR bank, in the
  same spirit as pose_turns (no sh4_fpu): after a gate check the point's two
  folded coordinates are clamped into [-fr7, fr7], then folded by ±65536 into
  the period and reflected through the diagonal when |x| and |z| both exceed
  the 24576 bound.  It leaves r0 = the point (r4) plus 12 and returns through
  r16.  Proved by `tests/point_wrap_native_replay.c` (8 differential cases:
  in-range, clamp-upper, clamp-lower, fold x/z, reflect y, fold negative, gated,
  gated-partial) and by the mutation gate (8/8 caught,
  `tests/point_wrap_native_mutations.json`).  Two notes from the gate: a
  fold-back of the reflected x is unobservable (the immediate re-fold by 65536
  normalises it away) so it is covered by the return-pointer mutation instead;
  and the reflect only fires when **both** |x| and |z| clear the 24576 bound
  after folding, so the test's "reflect y" case uses (30000, 5, 30000).
  docs/re/native_point_wrap.md.
- **The native pose post-processor (0x8C09F432) is ported as `src/native/pose_post.c`**,
  the wrapper that runs the five point clamps around the two quantiser calls
  and returns actor+0x1E00 in r0/r5.  It tracks each continuation itself (it
  cannot read them from the native leaves: point_wrap leaves r0 = point+12 or
  the point when gated, and pose_turns never writes r0/r2/r3/r5), and it rides
  the two native leaves proved earlier.  Proved by
  `tests/pose_post_native_replay.c` (4 differential cases against
  `vf3_pose_post_entry`: edge write, band skip, kind-3 negate, and a gated run
  where the wraps freeze but the quantisers still run) and by the mutation
  gate (8/8 caught, `tests/pose_post_native_mutations.json`).  Two notes from
  the gate: the final r0 comes from the epilogue, so a mutation of a
  per-quantiser r0 store is unobservable and the list targets the epilogue
  return instead; and the differential's stack range has to be re-seeded
  between the two sides or the native side lives on the guest's leftover
  frame word and "matches" vacuously.  docs/re/native_pose_post.md.
- **The native aim/pose family now composes end-to-end**:
  `tests/pose_chain_native_replay.c` runs the orchestration driver
  (0x8C09EAF2) *followed by* the post-processor (0x8C09F432) natively against
  the readable chain from the same seed, and matches the posed+quantised
  actor region, XMTRX and the post contract registers (r0/r5 = actor+0x1E00,
  r15, pr, r14) across five cases.  Three lessons: **the post-processor
  preserves its entry r15**, so the native chain must hand it the *live* r15
  the orchestration leaves (`a->r[15]` = SP+0x1C), not the fixed SP (the
  first version reset to SP and the final r15 diverged by 0x1C); **the
  internal stack scratch and callee-clobbered r8..r13 are not comparable**
  between the two sides (the readable post reaches its quantiser through the
  matrix router with a full register-save stack, the native post calls the
  leaves directly), so the composition compares the actor region + XMTRX +
  contract registers and paints the SP region with a deterministic pattern
  so the r8..r13 restore compare is meaningful (the standalone tests' zeroed
  stack made theirs vacuous); and **the quantiser destination offsets are
  unreachable through the composition** - the orchestration clobbers the band
  fields that gate the write, so the two destination-offset mutations that
  `pose_post_native_mutations.json` catches are left out of the chain gate
  (5/5 caught).  docs/re/native_pose_chain.md.
- **The native pose blend (0x8C091DE6) was an unproved orphan; the proof found
  one real fault.**  `src/native/pose_blend.c` compiled into the native library
  (`vf3_native_pose_blend_step`) but had no test, no differential and no
  mutation gate, while its readable authority `vf3_pose_blend_entry` was
  registered.  `tests/pose_blend_native_replay.c` now runs the leaf against the
  readable entry on the same RAM object and compares the whole object region
  byte-exact (weight at +0x9C, step at +0xA0, A 26 halfwords at +0, B at +52,
  out at +104); the gate `tests/pose_blend_native_mutations.json` catches
  **13/13**.  The one divergence the differential exposed: the readable folds
  the weight add through `vf3_fpu_binary`, which with the captured FPSCR
  `0x00040001` (RM bit 0) rounds **toward zero**, while the native's plain C
  `volatile float` add rounded to **nearest** - so `0.9f + 0.05f` stored the
  upper ulp (`0x3F733333` vs the reference `0x3F733332`).  The native now wraps
  the weight add and the `16384.0f` scale in `fesetround(FE_TOWARDZERO)`
  (restored before the integer blend loop), and the gate's
  `rounding_nearest_not_toward_zero` mutation pins it (the first version wrote
  the non-existent `FE_NEAREST`, which failed to build rather than
  discriminating; `FE_TONEAREST` is the valid constant and it catches the wrong
  value cleanly).  docs/re/native_pose_blend.md.
- **The native capsule node-chain keeper (0x8C070008) is ported as
  `src/native/capsule_chain.c`** (`vf3_native_capsule_chain`), the fight
  engine's capsule collision body: it keeps a 24-byte node chain out of a
  capsule record and re-applies the link lengths, walking the array from
  both ends (even counts) or as one chain (odd), testing each node's
  position against the two end caps / segment and pulling it back to its
  neighbour's link length.  Based directly on the readable
  `src/fight/capsule_chain.c`; node positions use plain-C `sqrtf` and are
  proved against the readable at the 2e-3 native tolerance (worst ~1.9e-6),
  with the frame/saved-register stack and the contract registers
  (r8..r14, r15, pr, fr12..fr15, SR's T bit cleared) matching bit for bit.
  `tests/capsule_chain_native_replay.c` covers the even two-walker layout,
  the odd single chain, both `skip_first` owner-door conditions and a
  single-node degenerate (5 cases); the gate
  `tests/capsule_chain_native_mutations.json` catches **9/9**.  Two proof
  care points: the SR T bit is **bit 0** (seeding `0x60000100` seeded bit 8
  and made the clear-on-exit check vacuous), and the `skip_first` owner
  bytes must be written as the raw little-endian u8 at `+96`/`+97` (a boxed
  word seed landed them at `+98`/`+99` and the skip cases passed without
  ever skipping).  docs/re/native_capsule_chain.md.
- **The native capsule-fitting driver (0x8C06F450) is ported as
  `src/native/body_capsule.c`** (`vf3_native_body_capsule`), the driver that
  fits a fighter's capsule to the current pose and runs the node-chain
  collision once per chain.  It inlines every guest callee as plain C: the
  matrix load/invert/push/pop/concat (`aim_math`/`matrix`), the two
  end-point `xform`s, the reach-capped node relocation loop,
  `vf3_native_capsule_chain`, the `chain_frames` strip walk (the eight-phase
  `fixup_a`) and the `negate_copy` (`fixup_b`), then FINISH-copies the matrix
  at `m32(rec+12)` to `rec+16`.  The `owner+72` `0x21000` gate, `owner+96
  == 21` and `owner+97` 8/12 select the push-out vector and the first chain;
  the tail path (`owner+62 < 2`) skips the loop.  Proved against the readable
  `src/fight/body_capsule.c` by `tests/body_capsule_native_replay.c` (9
  cases: the owner-state arms, both `capsule_chain` skip doors, the
  first-chain, the tail and a single chain - record/nodes/dst at 2e-3, the
  saved block and `[sp0-48, sp0+32)` exact, and the contract registers with
  SR's T bit compared as an equality since both paths leave it set); the gate
  `tests/body_capsule_native_mutations.json` catches **11/11**.  Care
  points: a near-collinear node seed cancels `chain_frames`' crosses and the
  two sides normalise a zero vector differently (the fixture's nodes are
  irregular now); and the driver must re-set SR's T bit on the non-tail path
  because the native `capsule_chain` clears it.  The `part` forwarded to
  `capsule_chain` is unobservable in these fixtures (it only gates
  `capsule_chain`'s separately-proved `skip_first`), so that mutation is
  documented rather than gated.  docs/re/native_body_capsule.md.
- **A native port's guest-address arithmetic has to be byte-exact, and so does
  its fixture's.**  The euler angle triples sit at r4, r4+6 and r4+12, so the
  second euler of each aim builder reads halfwords at an address that is not
  4-aligned: `aim_p(a, addr)` resolved with `>> 2` aliased 0x0C200506 onto
  0x0C200504 and rotated by the wrong angles.  The *fixture* had the same bug in
  its own `at()`, so its ten angle halfwords landed one word low and the
  differential was comparing two different inputs - the "0.169 residual" in the
  first version of `src/native/motion_aim.c` was a fixture artefact, not a port
  defect.  `w16`-style helpers that index a flat RAM through integer division
  are the trap; both the port and the test now do byte arithmetic
  (docs/re/motion_aim.md).
- **0x8C09DA1E keeps the caller's translation through a park-and-rebuild cycle**:
  0x8C03B820 parks XMTRX's translation in the wrapper's own frame, the four
  rotations (Ry(base + 30), Rz(record + 0), Ry(record + 2),
  Rx(*(int16 *)(base + 0x22E6) + record + 4)) rebuild the rotation from the
  identity, and 0x8C03CBD0 puts the parked words back.  A port that reads the
  parked words without writing them restores whatever the seed left behind.
- MT record field semantics (motion VM)
- BGM song-kit voice reset boundaries
- Main loop body (struct-C model: static jsr ceiling ~3%)
- **The observer's own patches can stall the guest, and only the synthetic
  captures ever noticed.**  The v3 observer loads the surviving savestates and
  runs them, but the guest sits in the GD exec-server wrapper (14,724 hits on
  `0x8C0434D0` in 240 frames, zero on the frame loop) and a disc boot never
  reaches the game at all.  The same savestate in a *pristine* Flycast plays
  the game - the attract screen, then the demo fight.  So a "the emulator does
  not run this" conclusion has to be checked against a build that is not the
  observer: the probe machinery redirects a call and captures a specimen, and
  that needs the guest to reach the probe, not to run on its own.
- **Flycast's ini options live in the `[config]` section, keyed by the option's
  full name.**  `Dynarec.Enabled=0` under `[config]` turns the recompiler off;
  the same key under `[Dynarec]` parses and is *silently ignored*, so the
  emulator keeps using the recompiler and never auto-loads the savestate.
  Values read with `config::loadStr("record", "rawvid")` do use the section
  they name - the two kinds coexist in the same file.  The ini is read from
  the exe directory when the user config directory has none
  (`$XDG_CONFIG_HOME` / `$HOME`, falling back to `.`).
- **`TEST_AUTOMATION` is the reference frame source.**  Upstream Flycast built
  with `-DTEST_AUTOMATION=ON` writes every swapped frame raw to
  `record:rawvid` and replays a recorded input script from
  `scripts/<rom>input` (`record:replay_input=1`).  Its input-replay code does
  not compile on Windows (`std::max(int64_t, 0L)`); upstream's fix is in
  `docs/re/patches/reference_frame_dump.patch`.


## Conventions
- Byte offsets hex, addresses include 0x8C010000 base
- Verification-first: every decode ships with a visual/CRC check artifact
- Git: commit per milestone; do not commit rom/, extract/, build/, *.zip
