# VF3tb native decomp port

This project aims to produce a playable, readable C port of Virtua Fighter 3tb
for Dreamcast. The runtime is native C: it does not run the Dreamcast program,
execute generated guest adapters, emulate a CPU, boot firmware, or load a disc.

The disc is used once, offline, to extract the game data. The extracted assets
are packed into a VFA archive; `vf3port` reads that archive and SDL input at
runtime. The standalone executable does not need `rom/`,
`extract/gamedata/`, an emulator, a savestate, or the original disc.

## Current state

Interactive launches play the SEGA Presents fade in native C from
`CP_LOGO.BIN` and then show the preview title with the opening track from
`BGM_VAN.BIN`. The native sequencer renders the disc's instruments and
samples at 44.1 kHz and sends stereo PCM to SDL.
Press Enter or Start to open the main menu, then press Down once to reach
Normal Mode. Confirm with Z, Enter, or the controller's South button to open
character selection. Use the arrows or D-pad to browse the 12 portraits.
Confirm Akira or Wolf to play against the other fighter. The remaining ten
fighters are available to browse. X or the controller's East button goes
back one screen and returns to the menu from a completed match.

Up and Down cycle through the six main menu entries. The five entries beside
Normal Mode report that their mode is unavailable.

The logo fade uses the 128-field retail sequence. The stand-alone preview
still needs the idle demonstration fight and the remaining soundtrack cues.

The standalone runtime plays the Akira–Wolf matchup in either direction on
ST01, ST02, ST04 through ST09, or ST0C through ST0F. The combat camera follows both fighters
over the stage mesh. Motion clips from
`MTAKIWOL.BIN` feed the recovered pose solver, which builds all 18 attachment
matrices. Standing punches and kicks use the retail motion IDs, active
windows, and base damage. Movement, combat rules, and animation transitions
still use preview behavior. Effects and fight music are synthesized, and
voices use candidate samples from the fighters' packages.

The minimum playable target is a full one-player-versus-CPU best-of-three
match, with working movement, attacks, guard, hit reactions, extracted fighter
motion, stage presentation, audible asset-based sound, and rematch. Work and
remaining gates are tracked in [the native port plan](docs/re/native_decomp_port.md).

## Build and run the native port

SDL 3.4 or newer and the previously extracted asset files are required to build. CMake
packs `extract/gamedata/` into an asset-only VFA archive; this step reads the
extracted files and does not access the disc.

```powershell
cmake -S . -B build -DVF3_NATIVE_PORT=ON
cmake --build build --target vf3port
build\vf3port.exe
build\vf3port.exe --stage ST0C
```

By default, `vf3port` looks for `vf3_assets.vfa` beside the executable, then
in the current directory and `build/`. Pass an archive path as the first
argument to select a different VFA file. This lets the executable and archive
run together from any working directory.

Use `--stage ST02`, for example, to select a different arena. The selectable
arenas use extracted models and CLI height maps. Scene-specific backgrounds,
cinematic transitions, and round rules are still being ported.

With a retail archive, the opening preview draws all six fighter pairings in
the original ST0C arena under the authored camera tracks. Normal Mode uses
the selected fight arena. `--title --frames N` plays a bounded run.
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
python tools\pack_assets.py --source extract\gamedata --output build\vf3_assets.vfa
```

Use `--audio-dir <directory>` with the packer to add optional WAV tracks and
cues. The host uses the following archive names.

- Music loops `TITLE_MUSIC.WAV` (overrides the disc track) and `FIGHT_MUSIC.WAV`
- Contacts `FIGHT_PUNCH.WAV`, `FIGHT_KICK.WAV`, `FIGHT_THROW.WAV`, `FIGHT_BLOCK.WAV`
- Round cues `FIGHT_START.WAV`, `FIGHT_END.WAV`, `FIGHT_RINGOUT.WAV`
- Fighter voices `FIGHT_AKIRA.WAV`, `FIGHT_WOLF.WAV`

`vf3port --frames 120 --capture build/fight.png` starts at the fight preview,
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

The repository also contains offline decompilation, capture, and differential
replay tools. They help recover behavior and compare readable C against the
reference. The `vf3` research harness and the optional legacy `vf3sdl` host are
not the native port, are not linked into `vf3port`, and are not needed to play
the eventual port. The generated-adapter coverage ledger measures that
research track; it does not count as completion of the playable native port.

Reference captures and reverse-engineering notes live under `docs/re/`. Build
and trace recipes for the research tools remain there so they stay out of the
player-facing workflow.

## Repository data

`rom/`, `extract/`, and `refs/` are local research inputs and are gitignored.
The VFA asset pack is generated locally from the extracted data files; it
contains game assets but excludes the guest executable and firmware images.
The program is a clean-room source reconstruction and contains no bundled
game data.
