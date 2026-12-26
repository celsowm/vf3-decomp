# CPU fighter AI

## Current state (2026-12-25)

**The whole CPU AI is readable C** (`src/native/cpu_ai*.c`): task setup, odds,
the frame step with its rules and counters, every behaviour handler of both
tables and the difficulty that rises during a fight.  `vf3port` uses that C in
both kinds of match: inside the original engine it replaces the translated CPU
task (`src/host/native_port_engine_ai.c`), and in the port's own fight it runs
from `src/native/retail_cpu.c` (interactive play with `1ST_READ.BIN`, or
`VF3_RETAIL_CPU`; otherwise `src/native/fight_cpu.c`, a preview, plays).

| Part | State | Evidence |
|---|---|---|
| CPU AI (`cpu_ai.c`, `cpu_ai_decide.c`, `cpu_ai_level.c`) | ported | `vf3cpuai`: 85,000 random cases over 26 routines equal to the translation; 342/342 frames of one fight equal the original (behaviours 0, 2, 3, 4, 12, 14) |
| The same C inside the engine | wired | `vf3engineai 7200`: RAM equal to the translated AI on every frame over 7 rounds (behaviours 0, 2, 3, 4, 5, 6, 8, 10, 12, 14) |
| Frames left to recover, +0x1BCE (`recovery_frames.c`) | ported, not wired into the port's fight | `vf3recoveryframes`: 200,000 states equal to the translation |
| Motion flag words, range bits | ported | tests against the translation and captures |
| Dash, catch (Akira, Wolf), strike travel, body push | in `vf3port` | recorded retail fights, headless runs |
| Pai's P,P,P,back+K and its reactions | in `vf3port` | recorded retail fights, headless runs |

Every Normal Mode match runs in the original engine (with the local snapshot of
that pair), where the AI reads the game's own memory, all moves exist and the
CPU level follows the ladder's fight number (`docs/re/port_engine.md`).  The port's own fight, used without
a snapshot, is not 1:1, because the combat around the AI is still preview:

- CPU Pai moves `6a4`, `1b0`, `675`, `9fa`, `1ac` and others in the survey
  below; no other character's CPU moves were surveyed.
- Get-up after a knockdown, blocked pushback, reactions to other attacks.
- Jump and crouch; the escape is a step in depth.
- AI inputs that are stand-ins: +0x1BCE (main path only), ring-edge distances
  (port ring), and +30, +0x6A, +0x1394, +0x3B, +100, +0x1A76, +0x1A78, +0x23A5
  (zero).
- Nothing was checked by eye in a window.

The sections below are in the order the work was done.  Where an early section
says something is not ported or not connected, this list wins.

## Located

Captures (cold Normal Mode, Akira idle apart from one early kick):

- `extract/analysis/cpuai-idle-akira-v1`: the CPU attacks; player 1's health
  falls from 201 to 56 and lower.
- `extract/analysis/cpuai-both-actors-v1`: every write to both actor records
  (0x0C1FEFE4 and 0x0C20138C, stride 0x23A8) up to TA 1150.
  `python tools/actor_write_diff.py <run.log> --field 0x30` lists the writers
  that touch only the CPU.

Findings:

- Actor +0x1B80 is the per-fighter pad byte. For player 1 it is written by
  0x0C076BC4 (from the controller); for the CPU by 0x0C08BCBA. **The AI is the
  producer of that byte.** Everything downstream is shared with a human player.
- `0x8c076c00` (`f076c00.c`) and its callees keep the input history ring
  (actor +0x1C00, 64 entries of 4 bytes) and recognise commands for both
  fighters. An earlier version of this note called it the AI; that was wrong
  (player 1's record was offset by 0x58 in the comparison script).
- AI root: around `0x8c08bb26` (`motion_adapters.c`, 392 B). It calls a
  behaviour handler through one of two tables at 0x0C0F7548 / 0x0C0F7588
  (handlers 0x0C08C80E..0x0C08D512), chosen by a byte at +0x311 of the block
  at 0x0C29B864, then stores the pad byte.
- `0x8c08bcf0` is a chain of predicates (0x8c08c722, c48c, c4ea, c6ca, c3a4)
  that can pre-empt the behaviour.
- Handlers take r4 = the AI state record and r5 = a context struct. Read so
  far: 0x8c08c80e clears the state (+20, +40, +44, +45) and context bit 0;
  0x8c08c82a does nothing; 0x8c08c82e picks an input, with an RNG call through
  0x0C0C9CE6 followed by the division helper 0x8C042E44.
- The ledger marks the handlers checked so far as ported (generated or
  adapter C, not readable).

## Original plan (done)

Decided with the user (2026-12-22): rewrite as readable C on named structs,
test each part against the translation, then connect it to the port with no
bridge of translated code.  Done; the preview `fight_cpu.c` is kept as the
default until the port's combat is closer to retail.

## Readable port so far (`src/native/cpu_ai.c`)

Ported: the generator (0x8C0C9CE6, `seed * 0x5D588B65 + 1`, seed at
0x0C29BD74), the step reader (0x8C08D158, tables 0x0C0F829C / 0x0C0F9214), the
sequence advance (0x8C08D0EE) and every handler of the two behaviour tables
(0x8C08C80E..0x8C08D512). Brain +44 is the position in a move's sequence and
+72 the behaviour's phase. Besides the two fighters the handlers read
0x0C29BCEF, 0x0C29BB7A and 0x0C29BB7C (named rank/stage/course by guess).

`vf3cpuai` compares each with the retained translation on the real image (the
current count is under *Current state*); faults planted by
`tests/cpu_ai_mutations.json` are caught. This does not re-prove the
translation against the original.

## The frame step and the decision layer (`src/native/cpu_ai_decide.c`)

- 0x8C08B7EA is the per-fighter frame step (r4 = AI state record).  It returns
  at once when `[[0x0C29BBAC]] & 2` or `[0x0C29BCC0] & 0x00080001`; otherwise
  0x8C08B89C builds the context and steps the counters, 0x8C08BB14 decides,
  and record +16 takes the context's flags.
- The decision is an ordered list of rules (0x8C08BCF0; 0x8C08BE66 in mode 1),
  first match wins, then the chosen behaviour runs and writes the pad byte.
- Behaviour odds: 16 bytes at `[0x0C0F78E4 + setting*4] + rank*16`, setting
  0..4, rank from 0x0C29BCEF (0x8C08B6A0 / 0x8C08B730).

`vf3cpuai` also runs the whole step on randomised frames against the retained
translation and compares the object window byte for byte.  Excluded: the two
statistics at 0x0C29BB68..0x0C29BB73 (health totals of the mode paths), which
the port does not write.  Odds are drawn from 1..4: a zero divides by zero in
the guest and the retail tables hold none.  `tests/cpu_ai_decide_mutations.json`
plants faults in the decision layer.

## Checked against the original machine

The second fighter (the CPU in Normal Mode) is stepped by 0x8C08B832.  342
paired RAM snapshots, at its entry and its epilogue (0x8C08B882), from one
cold Normal Mode fight:

    python tools/flycast_capture.py --emulator <arcade-trace build> --hle-bios \
      --arcade-trace --arcade-pad extract/analysis/normal-fight-akira-early-kick.pad \
      --reference-frame 2600 \
      --reference-state-pc-series 0x8c08b832:23:0 \
      --reference-state-pc-series 0x8c08b882:23:0 --out extract/analysis/cpuai-pairs-v1
    build/vf3cpuai --snapshots extract/analysis/cpuai-pairs-v1

`vf3_cpu_step` on each entry snapshot gives the exit snapshot's AI record, both
fighter records and RNG seed byte for byte (342/342).  Coverage limits: rank 1,
difficulty setting 1, Akira, the first stage, behaviours 0, 2, 3, 4, 12 and 14.
The fight ran with phase flags 0x01000000/0x00400000, where the rules are asked
only when the countdown is zero.

Checked again on 2026-12-25, after the rest of the AI went in: a sparser capture
of the same fight (`:46:0` in both series) gave 90 pairs, all equal, but they
only reach behaviours 0 and 14.  Both captures were deleted to free the disk;
the command above recreates them.

Not in the list: the character set that `character_can` uses when self flags80
bit 31 is set.  Every path to it runs the one-of-twelve rule first, which that
same bit makes fire, so changing the set cannot change a result.

## Feeding the AI: the motion record (`src/native/motion_header.c`)

0x8C0AD390 copies a motion's `MOTHEAD.BIN` record into the fighter: +0x1A04 is
the record's first word, +72 and +76 start from it and its third word, and the
event script that follows changes them while the motion runs.  In 342 paired
snapshots the record gives +0x1A04 in 684 of 684 fighter states (checked by
`vf3cpuai --snapshots`); +72 matched in 54 of a sample of 114 and +76 in 106.

Next: give the port's fighters a retail motion id and frame, fill these words
from the record, then port the script opcodes and per-frame code (0x0C0AD000..
0x0C0B1700) that change the other words the AI reads.

## Keeping the flag words up to date (2026-12-23)

- `src/native/motion_phase.c`: the per-frame phase update (0x8C0AE18A) and the
  end of the script pass (0x8C0AF728).
- `src/native/motion_script.c`: the timed script commands (table 0x0C10F2E8)
  that change the words the AI reads, plus those that only need stepping over.
  A run stops at any other command and reports it.  2371 of the 2631 motions
  whose scripts parse hold only handled commands; the next ones missing are
  0x0B, 0x08, 0x17, 0x0F, 0x19, 0x18, 0x14 and 0x27.
- `vf3motionphase`: 200,000 differential cases against the translation, and
  `--snapshots` on the original machine: 205 passes, 0 differ.  Only 3 of them
  changed +72 and 5 ran a command, so that run covers little.  0x1A and 0x1D to
  0x1F have no translation and are checked against their disassembly only.
  Capture: the same recipe as above with
  `--reference-state-pc-series 0x8c0ae18a:47:0` and `0x8c0af7d8:47:0`.

Since done: the install commands, the frame advance and the connection to
`vf3port` (following sections).

## Installing a motion (2026-12-23)

`src/native/motion_install.c` ports what 0x8C0AD390 leaves in the fields the AI
reads: the record's flag words, the phase boundaries, the next motion and the
attack class.  It takes the fighter in r4, the opponent in r5 and the motion in
r6.  `vf3motioninstall` runs the translation and the port over the memory of a
captured fight for every motion (2199 borrow another motion's animation length,
since only two fighters are loaded): 2777 are identical.  The other 182 use
command 0x09 or 0x0F, which have no translation; by their code neither writes a
field the AI reads.  No check against the original machine yet.

The frame advance and what follows are in the next section.

## From one frame to the next (2026-12-23)

`src/native/motion_advance.c` ports three pieces:

- the frame counter in the fighter update 0x8C0A99A6: `+62.+64` grows by the
  rate `+66` (0x100 = one frame); reaching the length sets 0x80000000 in `+0`
  (and 0x2000 when nothing follows);
- the end of a motion in 0x8C0AE0EC: next 0x7FFF repeats, 0x7FFE picks from the
  eight ids at 0x0C102D6C, another id is installed, 0 holds the last pose;
- the fields 0x8C0AD178 changes around an install (flags, angle, motion id).
  An id carries 0x8000 / 0x4000 / 0x2000 above its 13 bits.

`vf3motionadvance` compares them with the translation over a captured state:
2841 installs, 3999 updates and 2000 ends of motion identical; 32/32 planted
faults caught.  No check against the original machine yet.

Not done: the other callees of 0x8C0A99A6 (timers, movement, hits), and the
connection to `vf3port`.

## Port fighters carry the retail motion (2026-12-23)

`src/native/retail_motion.c` keeps, for each `vf3port` fighter, the retail
motion id, frame and flag words of the clip the port is showing.  It restarts
when the port changes or restarts the clip and advances with the port's frame.
`vf3port` updates it every fight tick; the retail AI reads it.
`VF3_RETAIL_MOTION=1` logs each change of motion.

`vf3retailmotion [snapshot...]` checks the 24 Akira and Wolf clips (none hits a
missing script command) and, given captured states, replays each fighter's
motion up to its frame.  On the `normal-fight*` states (14 fighter states):
length, next motion, attack class and flags4c 14/14; flags72 and phase 12/14.
The differences are a fighter whose phase the machine has zeroed in a reaction
(0x0A2) and bit 0x08000000 of the attacker's flags72 (0x676) after its blow
landed: both look like the work of the hit code, which is not ported.

Not modelled: hits, movement, the globals 0x0C29B864/868 and the successor
choice word (taken as zero).  Which clip a port action shows is still the
port's choice; only the standing strikes, guard entry and two reactions were
observed in retail, locomotion is preview.

## The retail AI in vf3port, experimental (2026-12-23)

`src/native/retail_cpu.c` fills the AI's inputs from the port's fighters and
turns the pad byte into the opponent's input.  On by default in interactive
play; `VF3_RETAIL_CPU` names another image and turns it on in scripted runs:

    $env:VF3_RETAIL_CPU = "extract\gamedata\1ST_READ.BIN"
    $env:VF3_RETAIL_CPU_LOG = "1"   # optional, one line a second
    build\play\vf3port.exe

Pad bits, measured by pressing one button at a time in Flycast and logging
+0x1B80 (`extract/analysis/pad-bits-v1`): 0x01 punch, 0x02 kick, 0x04 guard,
0x08 escape, 0x10 down, 0x20 up, 0x40 right, 0x80 left.

The first version fed a constant for +80 and the CPU hardly moved.  The range
bits, dashes and strike travel below replaced that.

## Range and facing bits, 0x8C0B08A4 (2026-12-23)

`src/native/pair_flags.c` ports the per-fighter half of the pair update: +0x50,
+0x13B8, +0x5C, +0x1944, +0x6A and +0x1A7C, with 0x8C0B0F28 and 0x8C0B0FD2
inlined.  The special case 0x8C0B1134 is reported, not run.

- `vf3pairflags`: 198432 random states against the retained translation, no
  difference; `tests/pair_flags_mutations.json` 29/29 caught.
- `vf3pairflags --snapshots extract/analysis/pairflags-v1`: every captured pass
  of an Akira Normal Mode fight matches.  Capture with flycast_capture.py and
  `--reference-state-pc-series 0x8c0b08a4:47:0` and `0x8c0b0f24:47:0`.
  The capture (44 GB) was deleted on 2026-12-23; to make it again, run it with
  `--emulator tools/emu/flycast-ref-build/flycast.exe --hle-bios --arcade-trace`,
  `--arcade-pad extract/analysis/normal-fight-akira-early-kick.pad` and
  `--reference-frame 2600`.
- Install command 0x0B (0x8C0ADD3E) writes +0x1A38 and +0x1A40; motion_install.c
  keeps both.

In `vf3port` (retail_cpu.c) these words are now computed instead of stubbed.
Stand-ins left: +0x1BCE, +0x140C/+0x1410, +0x3B, +0x100, +0x1A76/+0x1A78,
+0x23A5; 0x0C29B864 and the stage byte are the captured values; fighter angles
are "facing the other one".  Walking is a preview: the port moves one axis at a
time, so the bridge adds the depth step towards the opponent.

**Correction.** The headless runs behind the first reading of this took live
controller input, so the player was not idle.  Always pass
`--physics-input` with a file of `0` lines; two such runs are identical.

With the player idle for 3600 frames: the pad is non-zero on 47 frames, the CPU
starts 24 attacks from 2.0 units (the starting distance), never advances and
never lands one.  Only walking and sidestepping move a port fighter
(`vf3_native_motion_step_distance`); attacks do not.  That retail closes the
gap through the attack animations' own travel is the likely explanation, not
yet measured.

Also found: `describe()` leaves +30, +0x6A, +0x1394 and +0x3B at zero, though
retail varies all four.

## Strikes travel (2026-12-23)

Cause of the port CPU never landing.  In the write trace of the Normal Mode
fight (`extract/analysis/cpuai-both-actors-v1/run.log`, actor +0x1F0/+0x1F8 on
every frame) a punch, motion 0x966, takes the CPU from 1.78 to 0.95 units; 0.65
of that is its own travel.  The travel is the clip's root channel (MT channel
2, forward is -Z).  Motion 0x2cd, frames 10..24: 1.61 captured, 1.61 in
`MTAKIPAI.BIN`, at most 0.05 apart on the frames between.

The port cancelled 93% of that channel when drawing and never moved the
fighter.  `vf3_native_motion_attack_travel` now moves both fighters during
punches and kicks.  Checks: `vf3attacktravel` (the captured positions above),
`vf3nativefight`; mutations 5/5 and 5/5.

Headless, 3600 frames, idle player (`--physics-input` with zero lines): no
hits before, 3 hits now.  Live controller input still reaches a run without
`--physics-input`.

Not reproduced:
- the start of a motion.  Retail eases in from the stance: 0x966 has covered
  0.47 at frame 7 and 0.65 at frame 9, the clip alone 0.42 and 0.54;
- sideways root travel, and travel that would leave the ring (held at the edge);
- travel of throws and reactions.

Open: near 1.4 units the CPU picks throws over and over and none connects.
The port's standing throw, player against an idle opponent, connects at 0.6,
0.7, 0.8, 0.9 and 1.0 units and misses at 0.5, 1.17 and 1.3.  Retail Training
caught at 1.173 and missed at 2.0 (docs/re/native_physics_audit.md), so the
port's reach is short of retail at 1.17.  Retail's limit, and whether it would
catch at 1.4, are not measured: the port tests hand capsules against the
torso, and the retail catch test has not been found.  The Normal Mode fight
used above has no CPU throw.

`--physics-input` values are hexadecimal (`10` punch, `20` kick, `200` throw),
with an optional `,mask` for the opponent.

### Retail standing throw range, Akira (2026-12-23)

Twelve Training captures, `throw-range-v1/w<N>` (deleted on 2026-12-23):
the probe route up to poll 2600, then forward `80` from poll 2630 for N polls,
and `404` (P+G) from 23 polls after the walk ends.  The opponent stands idle.
Distance is horizontal, between the actor positions the trace logs, at the
P+G poll.  A catch is motion `0x9c1` on Akira and `0x00a` on the opponent.

| N | distance | result |
|---|---|---|
| 20, 30, 32, 34, 36 | 1.84, 1.59, 1.51, 1.44, 1.44 | miss (`0x52b`) |
| 38, 40, 50, 60, 80, 95, 110 | 1.39, 1.35, 1.33, 1.32, 1.35, 1.31, 1.13 | catch |

So the limit is in (1.388, 1.443].  The record at `0x0C11D8E8` has 1.4 at +12
for Akira (identity 0), inside that interval.  That the catch test reads it is
a hypothesis: the pair update applies it only to an attacking or reacting
opponent, and the catch code has not been found.  Other characters are not
measured.  The port's hand capsules miss at 1.17 and beyond.

### Where the throw is decided (2026-12-23)

From a catching Training throw (walk `2630 2668 80`, then `2691 2696 404`),
player record at 0x0C1FEFE4, at distance 1.388:

| TA | request (+0x30) | writer |
|---|---|---|
| 1443 | `0x08000000` (one frame of motion 0x93) | 0x0C077EE4 |
| 1444 | `0x0C0009C1`, the catch | 0x0C078908 |

The command tables are static data in 1ST_READ.BIN (load address 0x0C010000);
the interpreter starts at 0x8C0782E4 and reads one opcode at 0x8C07837C.  At TA
1444 the player's path ends:

| address | bytes | meaning |
|---|---|---|
| 0x0C02160C | `26 01` | bit 30 of the situation word; clear, skipped |
| 0x0C02161A | `26 08` | bit 23 of the situation word; set |
| 0x0C02161C | `02 C1 09 00 0C` | request `0x0C0009C1` |
| (after)    | `02 2B 05 00 00` | request `0x052B`, the miss |

Opcode 0x26 `n` (0x8C0793E4) tests bit `31-n` of the word the recogniser was
handed, which is the fighter's own +0x50.  `src/native/pair_flags.c` already
computes +0x50.  Bit 23 (0x00800000) needs the two fighters facing each other
and the distance not above the near range (+0x14E4: 1.4 for Akira, plus 0.1
in some opponent states).  This matches the measured limit, between 1.388 and
1.443.

Not checked: the other conditions earlier in the path (the P+G input match),
other characters, and throws from behind (the `26 01` arm).

Reproduce: `--reference-state-ta 1440 --reference-state-pc-series
0x8c078906:1:0` for memory at the request, `--reference-state-ta 1443
--reference-state-pc-series 0x8c07837c:1:0:1` for the opcode path (r2 is the
table pointer), `--reference-frame 1446`.

### The rule in the port (2026-12-24)

`vf3_retail_throw_range` runs the pair update on both port fighters and sets
`throw_range`; a plain P+G latches it when the throw starts.  In range it
connects without the hand contact, out of range it cannot.  It needs
1ST_READ.BIN (`extract/gamedata/1ST_READ.BIN`, or the `VF3_RETAIL_CPU` path);
without it the hand contact preview stays.

Akira also gets the recorded catch: 9c1, the opponent's 00a, 20/10/10 damage.
Headless, walking in and then P+G: the port catches at 1.39 and misses at 1.41
(retail 1.388 and 1.443).

Preview: characters other than Akira and Wolf keep the attempt clip and 24
damage, and two catches on one tick cancel.  Where the pair ends up after a
catch is covered below.

## Where both fighters end up after a catch

Recorded in retail: Akira in Training (distance 1.35, two captures, identical)
and Wolf in Normal Mode (1.18, three captures that all caught). Captures are in
`extract/analysis/throw-after-v1` (`w40`, `w80`, `wolf2000-02200` and siblings);
the Wolf pad is the early-kick route up to poll 1900 plus `404` at poll 2010 and
again at 2200.

| | Akira `9c1` | Wolf `450` |
|---|---|---|
| Victim clips (start frame) | `00a`, `06d` (73), `6a8` (143), 193 total | `451`, `06d` (140), `705` (161, turned), 221 total |
| Thrower clips | `9c1`, 125 frames | `450`, `06d` (140), `6a8` (180), 230 total |
| Life lost (frame) | 20/10/10 (39/46/61) | 60 (115) |

- The position field is the anchor of a clip, not the drawn body: it moves in
  steps when a clip commits its root. Body = anchor + clip root.
- On the catch both roots go behind the thrower by the distance the victim's
  first clip starts ahead of its root (`distance - 1.40` for `00a`,
  `distance - 1.50` for `451`). The thrower closes half the gap each frame.
- Akira also steps back 0.10 (frame 73) and 0.15 (frame 89), measured, not
  explained by his clip.

The port plays these paths (`catch_records` in `native_port_sdl3.c`, followed
by `fight_combat.c`), with push-apart off while either fighter is on one.
Headless against retail: Akira's final distance 1.51 (retail 1.53); Wolf's final
anchors within 0.15.

Not covered: the other ten characters, throws from behind, other distances than
those recorded, and no check by eye in a window. The port maps clip side offsets
to depth with the same sign as the AI bridge; that is unverified on screen.

With this, an idle player is caught twice in 3600 frames instead of 18 times.
The CPU still idles for long stretches and hits nothing else in that run.

## Dashes (why the CPU stood still)

Far from the player the AI picks move 0x15F (behaviour 5), whose pad sequence is
forward, release, forward: a dash. The port only walked, one tick per press, so
the CPU did not move. Measured in retail (Training, and Normal Mode for Wolf):

| | forward | back |
|---|---|---|
| Akira motion, ticks, travel | 002d, 36, 1.10 | 07aa, 30, 0.92 |
| Wolf motion, ticks, travel | 01a4, 39, 0.94 | 07b5, 30, 0.92 |

- The travel is the clip's root channel, the same as on disc.
- A second forward tap dashes when its press comes at most 16 game frames after
  the first; at 17 it is a second step (06f1). Only Akira forward was measured;
  the port uses the same window for back and for Wolf.
- Actor x holds the anchor during the clip and the root is added when it ends.
  Akira's and Wolf's forward dashes were held back by body collision (anchor
  -0.26 and -0.52), leaving the two about 1.25 apart. The port's capsule
  push-apart let them reach 0.90; the retail push below replaced it.

The port moves a dash along the line to the opponent (fight_movement.c). Against
an idle player over 3600 frames the retail CPU now dashes 3 times, throws 4
times (before: 2) and stands idle 47% of the frames (before: 60%).
Captures: extract/analysis/dash-v1.

## Body push-apart (ported)

- The actor anchor is at +0x10. Each frame 0x8c0747d8 adds the push vector at
  +0x13a8 (x) and +0x13b0 (z) to it.
- 0x8c073aac compares 28 points per fighter (current place at +0x138C, previous
  frame at +0x1390) and leaves a count and a distance; 0x8c07413e turns them
  into the two push vectors, weighted by state (the Akira dasher was pushed
  three times as far as the standing opponent).
- The points are the output of the pose routine 0x8c09eaf2 (its argument
  buffer), which vf3port already runs.
- `src/native/body_push.c` holds both routines.  `vf3bodypush`: the push
  against the generated translation over 200,000 random states, the scan over
  20,000, and both against 30 captured dash frames (6 pushing) - no
  difference.  `src/native/fight_push.c` applies it in vf3port in place of the
  preview separation when 1ST_READ.BIN is found.
- Headless, walking into the standing opponent holds the bodies near 0.97
  (min 0.89); an idle player against the retail CPU stays at 1.18 or more
  outside recorded catches.
- The port's points against one retail standing frame (opponent, Akira): legs
  and trunk within about 0.1, mean 0.17, worst 0.55 on the arms.  Not the same
  animation frame, so this bounds the error rather than proving equality.
- The port mirrors the second fighter in x only when drawing; retail turns it
  half way round, so the push points also flip z.  The drawn model was not
  checked.
- Stand-ins: wall distances are passed as zero (used only when +0x2277 bit 64
  is set, which the port never sets); +56 and +0x2277 read zero; the push is
  skipped during recorded catches and launches; the 0x8c29bcc0 pause check and
  the stored angle at +0x1942 are not ported.
- Recapture: flycast_capture `--reference-state-pc-series 0x8c07413e:2:316`
  and `0x8c073a2c:2:316` with the Akira dash pad, into in/ and out/ folders,
  then `vf3bodypush --snapshots <folder>`.

Idle share: in three captured retail fights the CPU held its standing motion
(1480) 46%, 50% and 71% of the frames, so the port's 47% is in that range.
Another character and another player script: a rough comparison only.

## Moves the retail CPU used (survey)

The CPU opponent in the arcade_polls.csv (identity 19, idle 952) is Pai, not
Wolf: all 13 attack clips below and the idle clip are present together only in
MTAKIPAI.BIN.  In the arcade_polls.csv of 36 normal-fight-* captures (25 distinct
motion sequences, mostly the same opening): 13 attack motions (attack class
from the MOTHEAD script is nonzero), none of them among the port's clips.
Starts over all captures: 676 27, 6a4 17, 1b0 11, 675 11, 9fa 11, 1ac 9,
8b8 6, 5ce 4, 90d 4, b38 2, 0fe 1, 8ed 1, 8ee 1.  The first six are 86 of
105.  `676` has since been ported (below).  The list does not contain `966`,
`968` or `969`, the punches that lead into `676`, so it is incomplete; why was
not investigated.  No capture of a CPU Wolf, the port's default opponent, has been surveyed.

## Pai's string P,P,P,back+K (966, 968, 969, 676)

Retail pad in `cpu-moves-v1`: punch three times, every other tick, then
`0x42`.  Actor 1 was mirrored (+0 bit 0x40000000), so right + kick on the pad
is **back + kick**, as the command script says (`docs/re/moves.md`).  The port
first bound forward+kick; corrected 2026-12-25.  Actor 1 starts the moves 0,
9, 17 and 34 game frames after the first; the early presses are kept until
each move's own tick.

`vf3port` binds it for Pai, player or CPU, when no `--preview-moves` file is
given (`bind_recorded_combo`). Clips and strike windows come from the disc.
`chain_at` holds a press for tick 9, 8 and 17 of the move before. Headless, the
port starts them at 1, 10, 18 and 35 and returns at 85 (retail 966..952: 85).

- The three punches take 10, 10 and 12; 676 takes 20, the retail figure
  (health 179 to 159 in `normal-fight-akira-a`).
- From the opening 2.0, pressing 2 ticks after the round starts, the port hits
  on ticks 16, 27 and 45 (retail 15, 26, 44); 966 misses in both. Pressed on the
  first tick only 968 landed, with the preview CPU walking in; not investigated.
- The tick numbers are measured, not read from the retail command table.
- `tests/native_fight_replay.c` covers the holding of presses; 8 of 8 planted
  faults in `tests/fight_combo_mutations.json` are caught.
- Measure with `--title` and the menu inputs: the direct start opposes Wolf.

## Reactions to Pai's string (vf3port)

Defender motions in the CPU fight captures: 966 and 968 give `a0` (or `a2`),
969 gives `a2`, 676 gives `60f`. The dominant one per move is bound.

- Length: `a0`/`a2` 33 frames when nothing cuts them; `60f` 56, then `6d`
  (get up) and `63e`, which the port does not play.
- `a0`/`a2` roots barely move. The fighter's position slides by a first step of
  0.150 (966), 0.123 (968) or 0.150 (969), then 2/3 of the previous step each
  frame. `60f` moves by its clip root (1.99 over 90 frames) and gets no slide.
- Position in the captures excludes a chain's clip root until the chain ends:
  966->952 jumps 0.49 and 676->952 jumps 0.82, the clips' end roots. The port
  applies root deltas each frame, which lands in the same place.
- Not covered: blocked pushback, other attackers or moves, the get-up.
