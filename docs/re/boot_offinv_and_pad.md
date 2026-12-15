# The port reaches further: the off-inventory holes and the host's pad

Date: 2026-11-01. Follows `docs/re/boot_attract.md` (the boot reaches the
attract fight) and `docs/re/plan_sdl3_port.md` (the phases).

## 1. The hole that stopped the boot was not closed - it was never wired

`docs/re/boot_attract.md` reported the boot's first unowned call:

```
vf3sdl: unowned call at 0c0ae97e (5 unowned, first 0c0ae97e)
```

and named the fix: a new module, `src/fight/vf3_offinv_adapter.c`, carrying the
off-inventory entry `0x8C0AE97E` (the Ghidra inventory never named it and no
`bsr` in the image points at it, so the guest reaches it through a function
pointer).

**The module existed but was never wired.**  It was in the working tree, with
its `claim_pcs[]` and its `_contains`, but:

* it was not in `CMakeLists.txt`'s source list, so it was not compiled at all;
* the router chain in `src/fight/matrix_family.c` had no line for it, so even
  a compiled module would never be dispatched to.

Two lessons, both worth writing down:

* **a module that is not in the chain serves nothing.**  The repo's own note
  (`docs/re/gap_dispatch_audit.md`) says the chain's *last* module has no
  `_contains` symbol and a scan that only looks for those calls its PCs a
  hole - the same trap in the other direction: a module the chain never
  reaches is dead code, and the PCs it claims are holes.
* **`tools/gap_holes.py` already said so.**  Its report listed
  `vf3_offinv_adapter.c` under "(not called by the router: ...)".  The report
  was right; the boot's hole was the confirmation.

With the module in the build and in the chain, the boot passed the hole - and
found the next one, `0x0C07AC6A`, at frame 999.

## 2. The second hole, the same way

`0x8C07AC6A` is another off-inventory entry: no module owns it, and eight
modules call it (`fight_adapters_2.c`, `target_retained_scene_adapters.c` and
six `away_batch` modules all carry `vf3_matrix_family(0x0c07ac6au, ...)`).

The repo's own translator translated it in one step:

```
python tools/oracle/translate_adapters.py extract/analysis/_empty_caps \
    --watch tools/watch/vf3_offinv_b02.txt \
    --out src/fight/vf3_offinv_b02_adapter.c \
    --function vf3_offinv_b02_adapter --reuse-adapter "src/fight/*.c"
```

```
21 guest statements; 0 unsupported instructions
```

The module claims exactly the one PC it may route (`claim_pcs[]` =
`{0x0c07ac6a}`) and owns its 21 instructions.

### The third hole

With the second module wired, the boot ran past `0x0C07AC6A` and stopped at
`0x0C0AAEBA` - the same shape of problem: five modules call it
(`fifth_adapters_2.c` and four `away_batch` modules) and *no* module owns it.
The translator again did the whole body in one step:

```
python tools/oracle/translate_adapters.py extract/analysis/_empty_caps \
    --watch tools/watch/vf3_offinv_b03.txt \
    --out src/fight/vf3_offinv_b03_adapter.c \
    --function vf3_offinv_b03_adapter --reuse-adapter "src/fight/*.c"
```

```
129 guest statements; 0 unsupported instructions
```

`claim_pcs[]` = `{0x0c0aaeba}` (one PC), `owned_pcs[]` = 129 PCs.

### The fourth hole, and the scenario that finds it

The third module's hole was found by a run **with the pad's button held down**
(`VF3_PRESS=8,0,900,1000`): the boot leaves the "press start" screen and
walks into code the plain boot never reaches.  That run stopped at
`0x0C0597BA`, at frame 417 - an entry no module owns and no module calls.

The body is tiny - a trampoline:

```
129 guest statements ... (the third)
2 guest statements; 0 unsupported instructions   (the fourth)
```

```
P_0c0597ba: target=r[16]; s->pc=target; return ram->oob==0;
P_0c0597bc: ... vf3_matrix_family(0x0c0597beu, ...) ...
```

It claims the two PCs it serves (`0x0c0597ba` and `0x0c0597bc`) and owns
them.

### The fidelity gate

`tools/gap_fidelity.py` checks the *gap* modules; the off-inventory modules
needed the same check, so `tools/check_offinv_modules.py` does it:

```
$ python tools/check_offinv_modules.py
vf3_offinv_adapter.c: 73 blocks checked
vf3_offinv_b02_adapter.c: 21 blocks checked
vf3_offinv_b03_adapter.c: 129 blocks checked
vf3_offinv_b04_adapter.c: 2 blocks checked
blocks whose opcode does not match the image: 0
```

Every emitted block's recorded opcode is the identity image's word at that
PC.  (The offset base is `0x0C010000` - the image's load address in the
guest's RAM - the same base `tools/gap_fidelity.py` uses; the first version
of the tool used `0x8C010000` and reported every block as outside the image.)

## 3. Where the boot stands now

| run | stops at | frame |
|---|---|---|
| before the wiring | `0x0C0AE97E` | 343 |
| with `vf3_offinv_adapter` wired | `0x0C07AC6A` | 1,145 |
| with `vf3_offinv_b02_adapter` wired | `0x0C0AAEBA` | (the pad held down) |
| with `vf3_offinv_b03_adapter` wired | `0x0C0597BA` | 1,197 (the plain boot), 417 (the pad held down) |
| with `vf3_offinv_b04_adapter` wired | (the next hole) | past 1,206 (the plain boot), past 448 (the pad held down) |

The port now runs the boot for **more than 1,206 frames** (20 s of game
time) before it meets code no module serves, against the 343 it reached
before.  Each hole costs one translation and one wiring, and the translator
does the body in one step every time.

The two scenarios are worth running together: the plain boot walks the
"press start" screen and the demo, and the boot with the pad's button held
down walks past it into the game's menus - and the holes are not the same
ones.

### Finding the next hole faster

The boot is slow: the host's rasteriser draws 650,000 pixels a frame in
software, and a frame carries 200,000 TA words to decode.  The guest's
dispatch does not depend on the picture, so `VF3_NORENDER=1` skips the TA
decode and the rasterisation:

```
$ VF3_NORENDER=1 build/vf3sdl.exe --state build/boot_new.state --entry 0x8c004000 \
      --gdi rom/vf3.gdi --frames 300 --headless
```

300 frames take 52 s that way, against roughly 10 minutes with the picture -
and the run finds the same hole.

The switch reads an empty value as "off" (`VF3_NORENDER=0` and
`VF3_NORENDER=` both draw the picture).  The first version asked only whether
the variable was set, and a run that asked for the picture with
`VF3_NORENDER=` got a black frame - which is a confusing way to learn that.

## 4. The host's pad: phase P6

The plan's P6 says "SDL3 gamepad -> the Maple/ADX packet the game reads (the
Maple model exists)".  The Maple model was already there; what was missing was
the host's end - the gamepad and the keyboard.

### The wire format

The guest never sees the host's device.  It asks the Maple model for the
pad's state (a GET_CONDITION request) and the model answers with the bytes
the hardware would put on the bus.  The format (docs/re/maple.md):

* the buttons are **active low**: a *zero* bit means the button is pressed and
  `0xFFFF` means nothing is pressed;
* the bit positions are the KOS numbering the reference emulator uses
  (`core/input/gamepad.h`: `DC_BTN_C` is bit 0, `DC_BTN_X` is bit 10);
* the axes are a byte each with `0x80` at the centre, the triggers are 0 at
  rest, and the second D-pad's axes read `0x80` (the reference's standard pad
  has none).

The reference's own pad forces the bits a standard pad has no button for (the
C and D buttons, the Z button and the second D-pad) to "released":
`maple_sega_controller::getButtonState` returns `kcode | 0xF901`.  The port
applies the same mask, so the guest sees what the reference showed.

### The code

* `src/host/dc_wire.h` - the wire's format and the mask, in one place, with
  `vf3_dc_wire_buttons()` (the host's pressed mask -> the wire's word).  It
  has no SDL dependency, so the test can use it.
* `src/host/sdl3_input.c` - the SDL3 layer: the gamepad (buttons and axes) and
  the keyboard (the arrows, `Z`/`X`/`C`/`A` and Enter).  It publishes a
  `vf3_maple_pad`.
* `src/fight/native_tick.c` - `vf3_native_set_maple_pad()`: the whole pad
  (the buttons **and** the analog axes) reaches the Maple model.  Before this
  the axes were hard-coded to the centre, because only the buttons had a
  setter.
* `src/sys/frame_events.c` - `vf3_frame_events_set_pad()`: the same state, one
  layer up.
* `src/host/sdl3_host.c` - the host polls the devices once a frame and
  publishes the pad **before** the guest's slice runs (the Maple model answers
  the guest's request during the run).

The script `VF3_PRESS=<mask>,<from>,<hold>,<period>` still works and wins
over the device, so a run stays reproducible without a human at the pad.

For the same multi-button route as the instrumented Flycast, `vf3sdl` also
accepts `--pad-script tools/vf3_arcade_menu_polls.txt`. Each line contains
`START END HEX_MASK`: one-based port-A controller condition polls, with an
inclusive start and exclusive end. Unlisted polls release every button; the
script overrides the physical controller's buttons and `VF3_PRESS` (analog
axes remain live). It is applied while the
Maple reply is built, not once per SDL field. `VF3_PAD_TRACE=path.csv` records
the poll, retail game-frame and scene fields, and delivered buttons before
the reply, using the same field meanings as the Flycast arcade trace. Matching
poll numbers alone does not establish matching game state: compare the scene
and game-frame columns before treating a transition as equivalent. Polls are
counted from the beginning of each process, including when starting from a
snapshot; the supplied script is for a cold boot.

```powershell
$env:VF3_NORENDER = '1'
$env:VF3_PAD_TRACE = 'extract/analysis/menu_sdl_polls.csv'
.\build\vf3sdl.exe --assets build/vf3_assets --headless --frames 1800 `
    --pad-script tools/vf3_arcade_menu_polls.txt
Remove-Item Env:VF3_NORENDER, Env:VF3_PAD_TRACE
.\build\vf3mapleinput.exe tools/vf3_arcade_menu_polls.txt
python tools/menu_poll_compare.py extract/analysis/physics_arcade_frame_neutral/arcade_polls.csv `
    extract/analysis/menu_sdl_polls.csv
```

The `vf3mapleinput` command verifies the first 190 polls of the checked-in reference
script and exercises the Maple response at range boundaries. This mechanism
does not itself prove that the menu or selection renders or behaves like the
reference; the corresponding end-to-end comparison remains to be run.

A cold 80-field SDL run with this script produced 60 controller polls. All
five common columns match polls 1–60 of the retained Flycast capture
`extract/analysis/physics_arcade_frame_neutral/arcade_polls.csv`; both are
still in scene 0 with neutral input. This checks the beginning of the route,
not its first Start press at poll 100 or the menu transitions.
An additional 130-field cold run produced 110 polls. Polls 64–76 differ in
scene/frame timing (the first mismatch is frame 0 versus 1 at poll 64); polls
77–110 match again, including the scripted Start press at polls 100–110.
The inputs reached the guest, but the 13-poll timing difference is unresolved.
In that Flycast run the scene changes from 3 to 22 at poll 603 after the
Start interval at 600–614; it reaches scene 4 at poll 690, scene 5 at poll
723, scene 6 at poll 1243 and the active fight at poll 1822. These are
reference observations, not measured SDL milestones.

The current router also sends character-selection entry `0x0c0c3210` to
`vf3_selection_unlock_c`. The earlier independent acceptance for that C
candidate recorded 1,386/1,388 matching cases and an unresolved observation
ambiguity in the remaining two (see `coverage_65_one_session_plan.md` and
`selection_unlock_observable_quarantine_v1.json`). Its presence in the
router is not proof of a fully verified selection screen; the menu/selection
route still needs an end-to-end capture and that acceptance gap resolved.

The two selection counterexamples were re-examined. The historical repeat
recipe took the canonical `0x8c` address from the capsule header even when
the actual recorded entry was `0x0c`; that comparison also normalized the
instruction PCs. `capsule_repeat_recipe.py` now uses the first raw recorded
PC, and `compare_original_samples.py` reports entry and full-trace alias
equality separately. The previous repeat is therefore not an equal-input
proof. This correction does **not** remove the underlying disagreement: new
one-shot repeats for state 45 invocation 142 and state 46 invocation 199 use
the same raw PCs, all 63 registers, captured input pages and instruction
sequences as their historical specimens, yet their final page `0x0c650000`
still differs. Two independent one-shot runs of each reproduce each other's
full captured outputs, and the routed C implementation passes strict replay
against each new one-shot case (1/1 for each, zero skipped). The historical
campaign's different output and two incomplete invocations still prevent a
1,388/1,388 acceptance claim. In particular, this observation does not prove
which unrecorded machine state or observation effect causes the difference.

The local new capsules, comparisons and converted cases are under
`extract/analysis/selection_alias_{142,199}*`. Recreate a case with
`tools/oracle/capsule_repeat_recipe.py` using the corresponding original
capsule and `--transfer 0x0c0c38c2`; run it with `audio_one_shot.py` against
the original observer identified in the quarantine manifest, then use
`capsules.py` and `vf3matrixfamily.exe 0x8c0c3210` to check the C replay.
`tools/oracle/capsule_ram_diff.py` locates differing bytes, while
`capsule_special_ops.py` shows that neither execution contains a PREF or
operand-cache maintenance instruction; this alone does not exclude hidden
cache or device state.
For both cases, a new isolated rollback probe seeded from the same captured
inputs also agrees byte for byte with the one-shot result, including all
registers and the raw instruction trace. This rules out rollback versus
one-shot mode alone as the explanation; the state accumulated before the
historical campaign invocation has not yet been isolated.
The complete v3 campaign was then recreated separately for both original
states with the same observer and a regenerated fixture whose SHA-256 is
`6ec9b20f363f3f16e0e22a9354cf92a5e4bf694c8e6191c01f084cd982ce3a66`.
`python tools/oracle/selection_accept_fixture.py <new-file>` regenerates and
checks this fixture.
Invocation 142 in state 45 and invocation 199 in state 46 each reproduce
their historical captured inputs, outputs and raw instruction trace exactly.
The conflicting result is therefore repeatable in the historical campaign
context as well as in isolation; the differing unrecorded state remains to
be identified. The two 2,000-frame campaigns and comparisons are in
`extract/analysis/selection_v3_recreated*` and
`extract/analysis/capsule_selection_v3_recreated*.bin`.

For invocation 142, bytes `0x0c650020..0x0c6507ff` in the historical output
match 2,016 consecutive bytes at `0x0c65df00` in the isolated run's initial
full-RAM checkpoint. The preceding 32 bytes also match the preceding source
bytes except for the four bytes overwritten by the selection routine.
Neither source page `0x0c65d000` nor `0x0c65e000` occurs in that historical
capsule. These data also occur in multiple retail MT files. This is a lead
for a transfer or uncaptured access, not proof of its origin: the full RAM
checkpoint is from a separate invocation. Reproduce the scan with
`tools/oracle/capsule_untracked_source.py` on the recreated capsule and the
isolated `.audio.gz` checkpoint; `capsule_page_provenance.py` searches the
recorded pages of the campaign.

A scan of all 504,150 raw data-track sectors then found exact matches for
the historical output bytes `0x0c650008..0x0c6507ff`: state 45 invocation
142 matches FAD `0x78767` (`/MTLAUSAR.BIN`) and `0x7ba05`
(`/MTRIKSAR.BIN`); state 46 invocation 199 matches FAD `0x6d4a1`
(`/MTAIKKAG.BIN`). The first words also agree except where the guest's
selection command writes its own bytes. Reproduce with
`capsule_sector_search.py ... --offset 8 --length 2040` and resolve a FAD
with `tools/iso9660.py rom/track03.bin --fad <fad>`. The match is strong
evidence of an unobserved disc transfer, but does not by itself prove which
of the identical sectors was requested or exactly when the transfer ran.

The observer's `WriteMemBlock_nommu_*` guards do not cover Flycast REIOS
`readSectors`: its fast path calls `libGDR_ReadSector` directly on a RAM
pointer, and `multi_xfer` can use unobserved nommu stores. The oracle
used for the historical campaign is unstripped; its `readSectors` function
at `0x140234160..0x14023428f` has no call to `vf3OracleInvalidate`, as
`tools/oracle/check_gd_guard.py` confirms. The adjacent scheduler callback
calls that same function. This establishes the gap in the actual executable,
though the matching bytes alone still do not establish its invocation time.
The oracle
installer now adds `vf3OracleInvalidate(8)` at those two transfer entries,
so future builds can reject captures that cross them. The patch is tested
for both insertion and idempotence, but the existing observer executable was
not rebuilt with it; a fresh instrumented campaign is still needed to confirm
the event and redo acceptance. The historical capsules remain quarantined.

Independent GDB runs of the original observer now confirm both events. For
state 45, while invocation 142 was active (`sequence=142`, `completed=141`),
the GD scheduler called `readSectors` with destination `0x0c64e000`, FAD
493411 and five sectors. Its fifth sector, FAD 493415 (`0x78767`), lands at
`0x0c650000` and matches the disputed output. For state 46, invocation 199
was active (`sequence=199`, `completed=198`) when another five-sector read
starting at the same destination and FAD 447645 wrote its fifth sector,
FAD 447649 (`0x6d4a1`), to that page. In each case the debugger-run capsule
matches the historical run in captured inputs, outputs and raw instruction
trace. The diagnostic runner is
`tools/oracle/selection_gd_watch.py`; its log and comparison are in
`extract/analysis/selection_gd_watch_count_{45,46}/` and the corresponding
`selection_gd_watch_count_{45,46}_compare.json` files. This identifies
an unrecorded asynchronous write, not a mismatch proved in the C routine.

As a control, `selection_gd_watch.py --mark-transfers` calls the existing
`vf3OracleInvalidate(8)` at each `readSectors` breakpoint in the unmodified
observer. In the full state-45 v3 run, all 256 specimens retain identical
registers, RAM, instruction traces and device tapes against the unmarked
recreation; nine previously flag-zero specimens, including 142, change to
flag 8. In state 46 the same control marks 14 previously flag-zero specimens,
including 199; again all other recorded data match across 256 specimens.
Other already-invalid specimens also gain bit 8. This validates the
intended guard behavior without claiming that a rebuilt observer was tested.
`capsule_invalidation_compare.py` checks the entire captured data set, not
just the disputed specimen. The original acceptance contains other inputs
and incomplete invocations, so these controls do not establish a complete
1,388-case acceptance.
The marker does not restore GD-ROM or scheduler state after a synthetic
probe, so it does not prove later specimens independent of earlier transfers.

The two debugger-marked v3 campaigns were also converted with
`tools/oracle/capsules.py --clean-only` and replayed through the current
`vf3matrixfamily 0x8c0c3210`: state 45 passes 195/195 and state 46 passes
190/190, both with zero skipped. The converter rejected all flagged specimens
(including the two interrupted originals), and no nondeterministic entries
were retained. These are diagnostic replays of the marked campaigns, not a
replacement for the full independent acceptance. Their converted corpora are
`extract/analysis/selection_gd_mark_45_cases` and
`extract/analysis/selection_gd_mark_46_cases`.

The original observer's `--rollback-aica-ram` mode offers a stronger
diagnostic control: it aborts a synthetic invocation before the scheduler
can advance, so pending GD transfers cannot run inside it. Repeating the v3
fixture for 2,000 frames in each state completed the campaigns with no
unaccounted invocations, but the time-slice guard aborted 240/256 probes in
state 45 and 244/256 in state 46. The remaining 16 and 12 cases replay in C
with 16/16 and 12/12 matches and no skipped cases. They execute only 43 and
41 distinct PCs, respectively, and therefore do not cover the full selection
routine or resolve its acceptance. The manifests and converted cases are in
`extract/analysis/selection_v3_tick_guard` and
`extract/analysis/selection_v3_tick_guard_s{45,46}_cases`; the capture used
`tools/golden_batch.py --rollback-aica-ram --probe-only --capsule` with the
verified v3 fixture and the original observer. A complete long-path proof
still needs a model or recording of the device and scheduler state across
the invocation, or independent captures without overlapping transfers.

### The test

`tests/maple_input_replay.c` (`build/vf3mapleinput`) drives the Maple model
the way the guest does - a GET_CONDITION request in a transfer list - and
requires:

1. nothing pressed -> the word is `0xFFFF`;
2. every button the standard pad has -> its bit is the only zero one;
3. the C, D and Z buttons and the second D-pad -> always "released";
4. two buttons at once -> both zero;
5. the axes and the triggers -> in the answer's own bytes.

```
$ build/vf3mapleinput
maple_input_replay: the pad reaches the guest in the wire's format
```

**The test earned its keep twice.**  Its first version sent the GET_CONDITION
request with the wrong command (1 = the device request, not 9) and to the
wrong recipient (0x01 = the first card's slot, not the main unit's 0x20), and
it expected the C button to reach the guest - which the reference's mask
forbids.  All three were the test's mistakes, and the model was right.

### The host's own layer, and the chain end to end

The test above drives the Maple model, so the layer *above* it - the SDL3
event, the key map, the publication into the pad - was untested.  It is now
`tests/sdl3_input_replay.c` (`build/vf3sdlinput`): it feeds the input layer
synthetic SDL events and reads the pad back.

```
$ build/vf3sdlinput
sdl3_input_replay: the keyboard reaches the guest in the wire's format
```

It checks the arrows (the D-pad), `Z`/`X`/`C`/`A` (the A, B, X and Y
buttons), Enter (Start), two keys at once, a key the map does not know, and
the axes (centred, the triggers at 0).

The whole chain - the host's publication point to the guest's buffer - is
proved by the boot itself.  With `VF3_PRESS=8,0,900,1000` (Start held down
from the first frame) the port dumps its RAM, and the Maple answer the guest
read carries the pressed button:

```
recv=0c2b7800 hdr=03230008 buttons/trig=0000fff7 axes=80808080
recv=0c2b8400 hdr=03230008 buttons/trig=0000fff7 axes=80808080
```

`0xFFF7` is `~0x0008` with the reference's mask applied: the Start button is
the only zero bit, and the axes read `0x80` (the centre), the way an
untouched standard pad reads.

### The pad used to read as "everything pressed"

Publishing the pad every frame changed the boot's timeline, and the reason is
worth writing down: **the old host published the pad only when a script was
set** (`press_script()` returned early otherwise), so the Maple model kept the
value its own default had - `machine.maple_buttons` is a static field, and a
static field starts at **zero**.  The wire is active low, so a zero word
means *every button pressed*.

The boot therefore told the game that the player was holding every button,
and the game skipped the screens that wait for a press: the attract fight
appeared at **frame 343**.  With the pad published every frame (nothing
pressed, `0xFFFF`) the game plays the whole intro - the "SEGA Presents"
logo and the attract screen - and the attract fight arrives at frame ~1,145.

The 900 frame lines of the run before and after the change are **identical**
(`vf3sdl: frame N: ... TA words ... pixels ... guest instructions`), so the
host's timing did not change; what changed is what the guest is told about
the pad.  The old timeline was the bug.

## 5. What is next

* the holes the boot finds, one at a time, the way this one was found;
* **P5, the audio**: the AICA's PCM output.  The port has the AICA's register
  file and the sound RAM, but no PCM generator and no SDL3 audio stream - and
  the ARM7 (the sound CPU) is a model, not an interpreter, so the driver that
  would program the AICA's channels never runs.  The scope is measured in
  [`aica_audio_model.md`](aica_audio_model.md).

### Live path toward character selection (measured 2026-12-13)

A cold `vf3sdl` run with the script and `VF3_NORENDER=1` reaches scene 3 at
controller poll 77 and scene 22 at poll 603; the Flycast arcade trace
(`extract/analysis/menu_ref_arcade_select`) changes at polls 74 and 606. The
run then stops at poll 682 (field 701) on code the chain does not serve, so
it never reaches scene 5, the selection screen.

The first such addresses were three tail-jump thunks (`0x8C08047A`,
`0x8C080484`, `0x8C08048C`), now in `src/fight/boot_thunks.c`. They have no
differential test: there is no translation of them to compare with. With them
the run stops at the next gap, the function at `0x8C082056`, which is not
ported.
