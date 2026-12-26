# The original fight engine in vf3port (experimental)

`vf3port` can hand a whole fight to the translated retail tick (vf3core, entry
`0x8C09616A`): the tick decides input handling, moves, hits, damage, reactions
and the CPU, and the port draws the two fighters it reads back.  It exists to
play and to compare against while the readable port catches up.  It is **not the
product**: it runs the translation over an image of the game's memory, and that
image cannot be distributed.  It was a separate program, `vf3port_engine`,
until 2026-12-25; the user wants one executable.

## When it runs

In Normal Mode, every match of the ladder (below), for whichever of the twelve
fighters you pick, when the snapshot of that pair is there
(`extract/analysis/enginesnap/kindPP_vsOO.bin`, player then opponent).  Without
it the match is the port's own fight.  The window title says
`Fight (original engine)` or `Fight Preview`, and the terminal names the fight.
Scripted runs (`--frames`) use the engine only when `VF3_ENGINE_SNAPSHOT` names
a folder of them or one capture file.

```
cmake --build build/play --target vf3port      # MSYS2 ucrt64 on PATH
build/play/vf3port.exe
```

Keys: arrows/WASD move, Z punch, X kick, C guard, V throw, R restart, Enter
skips the K.O. pause; after a match, Enter plays it again and X returns to the
menu.

`vf3core` is linked in, so `vf3port.exe` is about 128 MB (it was 8 MB).

## The Normal Mode ladder (`src/native/arcade.c`)

Retail rules, read from `1ST_READ.BIN`: nine fights, eight opponents drawn by
lot (`0x8C0C7558`) and then Dural; the CPU's costume (`0x8C0C72D4`); a stage per
opponent (table at `0x8C110951`, Dural's drawn from the table behind
`0x8C110AFC`); the CPU's level follows the fight number; three rounds of 30
seconds win a match; a lost match asks to continue, and the ninth ends the run
either way (`0x8C099DE0`).

The port's own: the screens between matches (next stage, continue, game over,
the two endings) and their timing.  No ending movies or name entry.

`VF3_ARCADE=<1..9>` starts at that fight and `VF3_ARCADE_SEED` fixes the draw.
`vf3arcade` compares the draw, costume and stage with the translated routines.

## The snapshots

The engine starts from one frame of a real game: the scheduler entry at the
start of a Normal Mode round, both at 201.  One capture per pair, twelve
players by thirteen opponents.  Each file also fixes the stage.

```
python tools/engine_snapshots.py            # every pair, four at a time
python tools/engine_snapshots.py Lion Taka  # some players only
```

It boots the reference emulator (`tools/emu` is local, built with
`docs/re/patches/arcade_poke.patch` so that the opponent can be chosen), walks
the character select with the d-pad (`tools/vf3_engine_start.pad` plus the
presses), keeps RAM at a scheduler tick and checks who is in it.  Each file is
about 32 MB of game content (4.9 GB for all), so they stay local.  The port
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
- Sound: the game's own driver and banks play what the tick asks for
  ([port_sound](port_sound.md)); nothing asked outside the tick.
- A snapshot fixes the two characters, the CPU's costume and the stage.  The
  CPU's level is written into the engine from the fight number.
- Dural has one captured stage; the port draws the stage that capture holds.
- The headwear of the second colours of kinds 3, 6, 7 and 8 is not drawn.

## Dural's metal

Retail draws every part of Dural with the one 64x64 texture of `ROB_DUR.TEX`,
environment mapped from the vertex normals: the same conversion as `0x8C057060`
(model draw `0x8C0556A0`, model flag bit 32).  This includes the meshes whose
file names no texture, so the port sets texture 0 and normal mapping on all of
her meshes when the costume is loaded.

Measured on an Akira-Dural frame of the reference emulator (frame 2400, capture
with `--arcade-poke 600:0x0c29c0e3:9` and `--reference-draw-tas 2399,2400`):
all her polygons use that texture, with packed UVs inside a disc of radius
1.0025 around the centre; the port's UVs have the same maximum.  The retail
light intensity goes down to 0.55, while the port's fight light stops at 0.70
for every fighter, so her shaded side is lighter in the port.  `ROB_DU2` gets
the same treatment and has not been seen on screen.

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

## Readable ports checked inside the engine (2026-12-25)

The engine runs the rows of `src/fight/readable.c` in place of the translation,
so a wrong port changes the game.  The earlier "memory identical" checks only
switched off the AI and move ports, never this table.  Three rows were wrong and
all three had passing tests:

| Routine | Error | Effect |
|---|---|---|
| `pose_orchestration` (0x8C09EAF2) | actor offset +0x420B; the literal at 0x8C09EDB2 is +0x1FBF | wrong aim record: Akira's arms spread on hit reactions |
| `hitbox_overlap` (0x8C073AAC) | the `fsub` after a plain `bf` at 0x8C073D8C ran on both paths | some overlaps, and so some hits, were missed |
| `terrain_probe` (0x8C06938C) | stage 11 pushed frame +28 instead of +24 | zero ground normal on that stage |

The second error came from `tools/sh4dump.py`, which marked the instruction after
a plain `bt`/`bf` as a delay slot.  It no longer does.

`tools/readable_diff.py` runs every fighter with and without the table, one
process per run, and compares memory after each tick
(`cmake --build build/play --target vf3enginesoak` first).  Run it after adding
or changing a row.  It covers only the routines and branches that these matches
reach, it leaves the stack out of the comparison, and it cannot check
`quad_strip` and `vertex_lit`, which the translation has no code for.

A fourth error showed up only in the long run (2400 ticks): `steer_flags`
(0x8C0C6770) had the `bf/s` at 0x8C0C6E00 inverted, so one contact-normal limit
was swapped.
