# The original fight engine in vf3port (experimental)

`vf3port` can hand a whole fight to the translated retail tick (vf3core, entry
`0x8C09616A`): the tick decides input handling, moves, hits, damage, reactions
and the CPU, and the port draws the two fighters it reads back.  It exists to
play and to compare against while the readable port catches up.  It is **not the
product**: it runs the translation over an image of the game's memory, and that
image cannot be distributed.  It was a separate program, `vf3port_engine`,
until 2026-12-25; the user wants one executable.

## When it runs

In Normal Mode, for whichever of the twelve fighters you pick, against Pai on
ST09, when that fighter's snapshot is there
(`extract/analysis/enginesnap/kindNN.bin`).  Without it the match is the port's
own fight.  The window title says `Fight (original engine)` or `Fight Preview`,
and the terminal names the snapshot.  Scripted runs (`--frames`) use the engine
only when `VF3_ENGINE_SNAPSHOT` names a capture file (used for the fighter it
holds) or a folder of `kindNN.bin`.

```
cmake --build build/play --target vf3port      # MSYS2 ucrt64 on PATH
build/play/vf3port.exe
```

Keys: arrows/WASD move, Z punch, X kick, C guard, V throw, R restart, Enter
skips the K.O. pause; after a match, Enter plays it again and X returns to the
menu.

`vf3core` is linked in, so `vf3port.exe` is about 128 MB (it was 8 MB).

## The snapshots

The engine starts from one frame of a real game: the scheduler entry at the
start of a Normal Mode round, ST09, both at 201.  One capture per fighter, all
against Pai, which is who Normal Mode puts first for every one of them.

```
python tools/engine_snapshots.py            # all twelve, four at a time
python tools/engine_snapshots.py Lion Taka  # some of them
```

It boots the reference emulator (`tools/emu` is local), walks the character
select with the d-pad (`tools/vf3_engine_start.pad` plus the presses), keeps
RAM at the 786th scheduler tick and checks that it holds that fighter against
Pai.  Each file is about 32 MB of game content, so they stay local.  The port
looks for them from the current directory and then from the repository the
program was built in (`build/<preset>/`).

The fighter is the byte at actor+97: 0 Akira, 1 Jacky, 2 Sarah, 3 Kage, 4 Lau,
5 Jeffry, 6 Pai, 7 Wolf, 8 Shun, 10 Lion, 11 Aoi, 12 Taka-Arashi.  Lion's
files are named `TOU` and Taka-Arashi's `RIK`.  On the select screen the top
row is Akira, Pai, Lau, Wolf, Jeffry, Kage and the bottom one Sarah, Jacky,
Shun, Lion, Aoi, Taka-Arashi.

## What is retail and what is not

Retail (the translated tick): input handling, moves, hits, damage, reactions,
positions and the 18 attachment matrices of each fighter.

Two parts of the tick are replaced by readable C:

- The CPU opponent, the retail AI (`src/native/cpu_ai*.c`):
  `src/host/native_port_engine_ai.c` takes the CPU task's setup and step calls
  from the tick (`vf3_native_tick_override`), copies the game's memory into the
  C structs, runs them and copies the results back.
- The choice of moves for both fighters: `src/host/native_port_engine_moves.c`
  takes the step of the move task (`0x8C076B92`) and runs
  `src/native/move_task.c`, which runs the retail command scripts
  (`src/native/move_script.c`, `docs/re/moves.md`).

`vf3engineai 7200 <snapshot>` runs the same random pad with the readable code
and with the translation, each in its own process (the tick keeps device state
in globals), and compares RAM on every frame, apart from the guest stack and one
word that points into it.  Equal on 2026-12-25 over 7,200 frames with Akira and
2,400 with each of the other eleven.

Port or preview:

- Rounds: the K.O. pause, the score, the timer, the match result and the
  restart (the restart copies the snapshot back).  The tick has no round logic.
- Drawing: the preview costumes, hands, faces and camera, fed with the retail
  matrices.  The stage animation is the port's.
- Sound: a hit sound whenever a fighter loses health; no voices from the tick.
- A snapshot fixes the two characters and the stage, so the opponent is always
  Pai and the stage ST09.
- With Pai against Pai both are drawn in the same costume; which colour the
  game gives the second one has not been checked.

## Speed and threading

The tick costs about 14.5 ms on the development machine, so it runs on its own
thread (`src/host/native_port_engine_play.c`), one field ahead: each field
waits for the previous one and starts the next with the current input.  That
keeps 60 fps in a window, and adds one field (17 ms) of input delay.  A faster
tick would let it go back to the drawing thread.

While the engine runs, a late frame delays the fight instead of being caught
up: several 14.5 ms ticks per picture stuttered for about half a second after
the engine loaded.  Measured in a window (2026-12-25): one pause of about
0.14 s when the fight loads, then 60.0 fps with no frame over 25 ms for the
remaining 10 s.

## Checks

- A scripted run drives the menu into the engine fight:
  `VF3_ENGINE_SNAPSHOT=... vf3port --title --frames N --physics-input script
  --capture out.png`.  The physics trace does not cover engine fields.
- `vf3enginesoak <snapshot> <ticks>` chains ticks without a window and reports
  the first one that fails and the speed
  (`cmake --build build/play --target vf3enginesoak`).
- 200 chained ticks against 200 emulator frames from one snapshot: health,
  motions and the CPU's buttons identical; positions differ by up to 0.08
  (unexplained).
- With no input, field 30 of round two draws the same fighters and camera as
  field 30 of round one.
- Ticks that reached untranslated code were fixed by
  `src/fight/vf3_gap_b08_adapter.c`.  Regenerate it with

```
python tools/oracle/translate_adapters.py extract/analysis/_empty_caps \
  --watch tools/gap_b08_roots.txt --out src/fight/vf3_gap_b08_adapter.c \
  --function vf3_gap_b08_adapter --reuse-adapter "src/fight/*.c" \
  --reuse-exclude src/fight/vf3_gap_b08_adapter.c
```

  (`extract/analysis/_empty_caps` is an empty directory.  The roots are the
  entries the ticks reached plus the untranslated code pointers that
  `tools/gap_roots.py` finds in the image's tables.  One `TRAPA` at
  `0x0C039D90` fails closed.)  These entries have no per-entry oracle replay.

A tick that does fail restarts the round in the window and ends a `--frames`
run with an error, naming the address.
