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
When the matching local captures are available, it also builds the opening
animation tracks.
To play from another directory, keep `vf3port.exe`, `vf3_assets.vfa`, and any
`vf3_assets.vfa.*` sidecars together.
The older `build/vf3sdl.exe` is the guest research host and still loads the
shared MSYS2 SDL runtime. Use `build/play/vf3port.exe` for the standalone game.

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
three rounds of 30 seconds to win a match. A lost match offers to continue. The
draw, costumes, stages and CPU level follow the retail rules; the screens
between matches are the port's own, without ending movies or name entry. With
the local snapshots of the
[original fight engine](#original-fight-engine-experimental) each match runs on
the retail rules. Without them it is a fight preview, with shared combat rules
and fighter-specific models, idle and punch clips. X or the controller's East
button goes back one screen and returns to the menu from a completed match.

Up and Down cycle through the six main menu entries. The five entries beside
Normal Mode report that their mode is unavailable.

The logo fade uses the 128-field retail sequence. The stand-alone preview
still needs the idle demonstration fight and the remaining soundtrack cues.

The standalone runtime plays the fight preview on
ST01, ST02, ST04 through ST09, or ST0C through ST0F. The combat camera follows both fighters
over the stage mesh. Motion clips from
`MTAKIWOL.BIN` feed the recovered pose solver, which builds all 18 attachment
matrices. Standing punches and kicks use the retail motion IDs, active
windows, and base damage, and attacks move the fighter as their clips do.
Guard, most hit reactions, and animation transitions still use preview
behavior. Matches the original engine runs play the game's own sound:
its sound program, banks, voices and stage music, read from `extract/gamedata`
([how](docs/re/port_sound.md)). In the port's own fight, effects are
synthesized, voices use candidate samples from the fighters' packages, and
music plays when the archive includes `FIGHT_MUSIC.WAV`.

### Behavior that needs `1ST_READ.BIN`

Some recovered behavior reads tables from the game executable, which is not
packed into the VFA. `vf3port` uses the path in `VF3_RETAIL_CPU`, or looks for
`extract/gamedata/1ST_READ.BIN` from the current directory and then from the
repository it was built in. Without it the preview behavior stays.

- Akira and Wolf: dash (tap forward or back twice) and their recorded standing
  catch. The retail catch range applies to every fighter.
- Body push-apart between the fighters.
- Pai: punch, punch, punch, back+kick, with the recorded hit reactions.

### Retail CPU opponent (experimental)

With `1ST_READ.BIN` present, the opponent is driven by the retail CPU AI,
rewritten in readable C (`src/native/cpu_ai*.c`); without it, by a preview AI.
Scripted `--frames` runs use it only when `VF3_RETAIL_CPU` is set.

In the preview fight it is not yet faithful: the port has only a few of the
moves it asks for and no jump or crouch. [CPU AI notes](docs/re/cpu_ai_recon.md)
list what is verified and what is missing.

### Original fight engine (experimental)

Every match of the Normal Mode ladder, for any of the 12 fighters, is run by the
translated retail fight tick, which decides input, hits, damage and reactions.
The choice of moves and the CPU in it are readable C. It needs one local memory
snapshot per pair of fighters (`python tools/engine_snapshots.py`), which cannot
be distributed. See [the engine notes](docs/re/port_engine.md).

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

Keyboard controls: arrows move, Z punches, X kicks, V throws, C guards, Enter
advances between rounds or starts a rematch, and R restarts a match. Gamepad
controls use the D-pad/stick, South punch, East kick, West guard, Right
Shoulder throw, Start to advance, and North to rematch.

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

## Decompilation and research tools

The research tools recover behavior and compare readable C against the
reference. `vf3` runs the guest replay harness. `vf3sdl` runs the guest boot
in SDL for capture and diagnosis. Its [guest boot notes](docs/re/boot_sdl_intro.md)
track guest throughput in fields per second. The generated-adapter coverage
ledger tracks the research translation, while the
[native port plan](docs/re/native_decomp_port.md) tracks the playable game.

Reference captures and reverse-engineering notes live under `docs/re/`. Build
and trace recipes for the research tools remain there so they stay out of the
player-facing workflow.

## Repository data

`rom/`, `extract/`, and `refs/` are local research inputs and are gitignored.
The VFA asset pack is generated locally from the extracted data files; it
contains game assets but excludes the guest executable and firmware images.
The program is a clean-room source reconstruction and contains no bundled
game data.
