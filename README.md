# VF3tb native decomp port

**`vf3port` is the playable native C port of Virtua Fighter 3tb for Dreamcast.**
It runs from a VFA archive of extracted game assets and uses SDL for input,
video, and audio.

## Play on Windows 10 or newer

Install CMake 3.20 or newer, Ninja, a C/C++ toolchain, SDL 3.4 or newer with
its static CMake target, and Python 3. Place the extracted game data in
`extract/gamedata/`, then run from the repository root.

```powershell
cmake --preset play
cmake --build --preset play
.\build\play\vf3port.exe
```

The Release preset builds the game and packs its VFA assets under `build/play/`.
When using MSYS2 from PowerShell, use `cmake --build --preset play` for rebuilds,
too. The build preset puts `C:\msys64\ucrt64\bin` on the child `PATH` so the
compiler can load its runtime DLLs.
Local emulator captures are never needed; `-DVF3_TITLE_CAPTURES=ON` adds the
opening's hair and cloth tracks for whoever has them.

On macOS and Linux, SDL 3.4 or newer (the shared library is enough) is found
automatically: configure with `-DVF3_NATIVE_PORT=ON` and build.
Configure with `-DVF3_UPSCALED_HUD=ON` for larger pictures of the fight's
messages, timer and life gauges. CMake downloads two images of
<https://imgur.com/a/e9Q68i3> into the build directory and checks their hashes;
without them the game's own pages are used. Small text and the Round and
Continue digits stay original. Keep `upscaled_hud/` beside the program.

To play from another directory, keep `vf3port.exe`, `vf3_assets.vfa`, and any
`vf3_assets.vfa.*` sidecars together.
On Windows, `vf3port` uses the D3D11 compute rasterizer when SDL provides a
compatible device. The [game FPS benchmark](docs/re/native_frame_cadence.md)
records the raster backend and presentation cadence for each measured scene.

To boot the local disc in Flycast in a separate playback profile, run
`python tools/flycast_play.py`. It enables the SH-4 recompiler and uses
the normal framebuffer path. Add `--show-fps` for Flycast's on-screen
counter. Playback uses `build/flycast-play/` for settings and VMU files.

## Current state

Interactive launches play the SEGA Presents fade in native C from
`CP_LOGO.BIN` and then show the preview title with the opening track from
`BGM_VAN.BIN`. The native sequencer renders the disc's instruments and
samples at 44.1 kHz and sends stereo PCM to SDL.
Press Enter or Start to open the main menu, then press Down once to reach
Normal Mode. Confirm with Z, Enter, or the controller's South button to open
character selection. Use the arrows or D-pad to browse the 12 portraits.
Confirm any of the 12 fighters to start the Normal Mode ladder: nine fights,
eight opponents drawn by lot and then Dural, each on that opponent's stage,
by default three rounds of 30 seconds to win a match. A lost match offers to continue. The
draw, costumes, stages and CPU level follow the retail rules; the screens
between matches are the port's own, without ending movies or name entry. X or
the controller's East button goes back one screen and returns to the menu from
a completed match.

Up and Down cycle through the main menu: Team Battle, Normal Mode, Training,
VS Records, History and Options, and the two VS modes when a gamepad is
connected.

VS Normal and VS Team are for two people: with one gamepad the keyboard is the
first player, with two each has one. Both choose at the same time, then the
challenger chooses the stage, and after a match the one who lost; with the
stage select option off the stages come in turn. START or punch after a match
chooses again and kick leaves. VS Records counts these matches as the console
does (`src/native/records.c`, `records_test`) over its 17 pages, and the port
keeps them by itself. History plays the disc's movie, and the ending joins it
once Normal Mode or Team Battle is cleared; the pictures are decoded by
pl_mpeg (`third_party/pl_mpeg`, MIT) and the sound by `src/media/adx.c`.

Team Battle asks for as many fighters as the match point option says, with
START for the other suit, and then leaves a second in which punch changes the
order. Who loses a bout is out, who wins stays and recovers by the energy
recovery option, and the ladder is nine teams, the last one of Durals. A draw
costs both sides a fighter; where that would end the match for both, one more
bout at a sliver of health decides it. `team_test extract/gamedata` checks this.

Training asks for both fighters and a stage on the game's own page, with the
original's hidden way to Dural (down, up, right, left, START) and START held
for the other suit. Nothing costs health and the clock stands; the top of the
screen counts the best and the last combination of each side, and the left
side lists what was entered and for how long. START opens the page with the
command screen, the COM level (0 repeats one attack, 1 to 9, or one it finds
by itself), the attack and its frequency. `training_test extract/gamedata`
checks the rules and plays every drill.

Options has the game's lines, ranges and defaults (`src/native/settings.c`),
drawn with its own cells. Match point, difficulty, time limit and both energies
apply to the next Normal Mode match or team, energy recovery to Team Battle,
stage select to the VS modes, and the values are kept between games. Ranking mode only holds its
value so far; key assign and the sound test have no screen yet.

The logo fade uses the 128-field retail sequence. The stand-alone preview
still needs the idle demonstration fight and the remaining soundtrack cues.

Fights run on ST01, ST02, ST04 through ST09, and ST0B through ST0F with the
game's own rules, in readable C (`src/native/retail`): commands, motions,
hits, guards, falls, throws, ring edges and the CPU opponent. It reads the
tables of the user's disc and answers like the original, frame by frame;
`retail_fight_test` and `retail_whole_fight_test` compare both.
`retail_moves_test` goes through the move list instead: it does each attack
and throw of the 13 with the pad, in the situations its script asks for, and
then plays the same pads on the original. The disc has no list of combos, so
`vf3combos` finds them: it plays every move after every blow, keeps what the
game itself counts as one combo, and plays the result on the original too; the
move list's second page (punch) shows them. The combat camera follows the
fighters over the stage mesh. The stage's music, the effects, the fighters'
voices and the announcer play from the disc's own sound banks, by the game's
own numbers; reverb is not rendered.
`vf3music extract/gamedata` lists each fighter's stage track, and
`vf3music extract/gamedata lion lion.wav` exports one from the disc's files.

### `1ST_READ.BIN`

The fight reads its tables from the game executable, which is not packed into
the VFA. `vf3port` looks for `extract/gamedata/1ST_READ.BIN` from the current
directory and then from the repository it was built in. Without it a much
simpler preview fight plays; `VF3_PREVIEW_FIGHT=1` asks for that one.

During a fight, L or Tab (Back on a pad) opens the move list: every attack and
throw of the 13 fighters, with the command, frames and damage read from the
disc (`src/native/retail/move_list.c`). Punch switches it to the combos that
`tools/vf3combos.c` found. The disc has no move names; the ones
shown are the community's, from virtuafighter.com, tied to the motions by
`tools/move_names_check.py` and kept in `move_names.c`. `move_list_test` checks
them against the disc.

`VF3_FIGHT_LOG=1` prints every motion as it starts, by its number in the game.

The minimum playable target is a full one-player-versus-CPU best-of-three
match, with working movement, attacks, guard, hit reactions, extracted fighter
motion, stage presentation, audible asset-based sound, and rematch. Work and
remaining gates are tracked in [the native port plan](docs/re/native_decomp_port.md).

## Game options

By default, `vf3port` looks for `vf3_assets.vfa` beside the executable, then
in the current directory and `build/`. Pass an archive path as the first
argument to select a different VFA file. This lets the executable and archive
run together from any working directory.

Use `--stage ST02`, for example, to select a different arena. The selectable
arenas use extracted models and CLI height maps. Scene-specific backgrounds,
cinematic transitions, and round rules are still being ported.

With a retail archive, the opening preview draws all six fighter pairings in
the original ST0C arena under the authored camera tracks. In the Normal Mode
ladder the opponent sets the arena; `--stage` applies outside it.
`--title --frames N` plays a bounded run.
`--title-field N --capture build/title.png` captures one field directly.
Builds with the [local intro capture](docs/re/boot_sdl_intro.md#portrait-submissions-between-the-first-two-pairings)
include the original portrait and strip commands, with images read from the VFA.
The animation transitions and the separate idle demonstration fight remain in
development.

Keyboard controls: arrows move (up jumps, down crouches), Z punches, X kicks,
C guards, B escapes, V is punch and guard together, Enter
advances between rounds or starts a rematch, and R restarts a match. Gamepad
controls use the D-pad/stick, South punch, East kick, West guard, Left
Shoulder escape, Right Shoulder punch and guard, Start to advance, and North to rematch.

To create the archive separately from the build, run:

```powershell
python tools\pack_assets.py --source extract\gamedata --output build\play\vf3_assets.vfa
```

Use `--audio-dir <directory>` with the packer to add optional WAV tracks and
cues. The host uses the following archive names.

- Music loops `TITLE_MUSIC.WAV` (overrides the disc track) and `FIGHT_MUSIC.WAV`
- Contacts `FIGHT_PUNCH.WAV`, `FIGHT_KICK.WAV`, `FIGHT_THROW.WAV`, `FIGHT_BLOCK.WAV`
- Round cues `FIGHT_START.WAV`, `FIGHT_END.WAV`, `FIGHT_RINGOUT.WAV`
- Fighter voices `FIGHT_AKIRA.WAV`, `FIGHT_WOLF.WAV`

`vf3port --frames 120 --capture build/fight.png` starts at the Akira–Wolf fight preview,
exits after 120 simulation ticks, and saves the final frame. Set `SDL_VIDEODRIVER=dummy` and
`SDL_AUDIODRIVER=dummy` to run the capture without a window or speakers.

## Clean local build files

Use PowerShell to preview the cleanup, show individual file paths, or remove
the selected files. Run cleanup with builds stopped.

```powershell
.\tools\clean_repo.ps1
.\tools\clean_repo.ps1 -BuildCache -List
.\tools\clean_repo.ps1 -Apply
```

The default finds Python bytecode and packaging or archiver temporaries older
than three days. Add `-BuildCache` to `-Apply` to also reclaim compiled objects
and static libraries. The next build regenerates them. The cleaner preserves
tracked files, runnable builds, VFA bundles and sidecars, ROMs, extracted data,
and capture evidence. Capture storage has its own reference-aware tools.
[Capture cleanup](docs/re/capture_cleanup.md)

## Research tools

`tools/` and the replay tests recover behavior for readable C ports. Progress on
the playable game is tracked in the
[native port plan](docs/re/native_decomp_port.md), and reference notes live under
`docs/re/`.

## Repository data

`rom/`, `extract/`, and `refs/` are local research inputs and are gitignored.
The VFA asset pack is generated locally from the extracted data files; it
contains game assets but excludes the guest executable and firmware images.
The program is a clean-room source reconstruction and contains no bundled
game data.
