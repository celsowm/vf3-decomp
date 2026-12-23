# Capture storage cleanup (2026-10-05)

## Large video and TA captures

Keep the input script, capture recipe, draw log, and small checkpoints used
by each comparison. Request `--reference-rgb` only when actual OpenGL frames
are needed. When a comparison only reads logged events, use
`flycast_capture.py --reference-metadata` to avoid saving the TA stream.
On Windows, the Flycast launchers use `tools/flycast_env.py` to put the local
MSYS2 `ucrt64\bin` first on the child `PATH`. The local reference executable
uses UCRT64 and its `libpng16-16.dll` imports `zlib1.dll`. The launcher looks
for both DLLs in the same directory. Set `MSYS2_ROOT` if MSYS2 is installed
outside `C:\msys64`.
Bounded state series stop only after the requested checkpoint files are
complete; a newly created, partial file does not count toward the limit.

The capture runner hard-links the emulator into an isolated output directory
when the source and capture are on the same volume; it falls back to a copy
when the filesystem cannot create a hard link. This keeps each capture's
private data directory without duplicating the large executable. Archive
completed raw streams with Zstandard. The archiver reserves free disk
space and compares the decoded size and SHA-256 with the original before
publishing the `.zst` and its `.zst.json` manifest. The manifest records the
original filename, byte count, and hash. The command retains the source file.
After verification, the raw copy can be removed. Restore it before running
tools that expect to seek within the original stream.

```powershell
$captureZstd = 'C:/msys64/ucrt64/bin/zstd.exe'
$captureRgb = 'extract/analysis/st0d-rik-training-1640/reference_rgb.bin'
python tools/archive_capture.py --zstd $captureZstd $captureRgb
& $captureZstd -d "$captureRgb.zst" -o $captureRgb
Get-FileHash -LiteralPath $captureRgb -Algorithm SHA256
```

## Generated builds

`build/play` is the playable Release build from `cmake --preset play`.
The game uses `vf3port.exe`, `vf3_assets.vfa`, and the adjacent title sidecars.
`build-rel` is a separate research build. Its generated targets can be
removed with `cmake --build build-rel --target clean` and rebuilt using its
existing configuration. A benchmark executable can be archived before
cleaning to preserve the exact build used by a measurement.

## Original cleanup

The user requested removal of old files after the capture campaign exhausted
drive E. Cleanup reclaimed approximately **21.6 GiB**:

- The redundant `tools/ghidra.zip` archive (569,445,154 bytes), after checking
  that the installed Ghidra headless launcher exists.
- 1,738 old raw capsules (9.45 GiB allocated) whose corpus manifests contain
  zero valid specimens. Sources referenced by credited bindings were protected.
- 147,732 old decoded RAM input/output shadows (11.60 GiB allocated) from
  unbound corpora with successful, complete original captures. Their original
  raw capsules, manifests, case headers and operation tapes remain available.

ROM tracks, original executable images, SDK corpora and credited proof inputs
were preserved. Current `target` captures and the old development sources
selected for the retained-scene and body-gap campaigns were also excluded.
The decoded shadows can be regenerated with `merge_batches.py` from the
preserved original captures; direct replay of a pruned old corpus requires
regenerating these shadows first.

Reusable tools replace one-off cleanup scripts:

```powershell
python tools/oracle/capture_storage.py --out extract/analysis/cleanup_plan.json
./tools/oracle/apply_capture_cleanup.ps1 -Plan extract/analysis/cleanup_plan.json
python tools/oracle/decoded_storage.py --preserve-sources extract/analysis/target_gaps_sources.json --preserve-sources extract/analysis/target_retained_scene_sources.json --out extract/analysis/decoded_plan.json
./tools/oracle/apply_decoded_cleanup.ps1 -Plan extract/analysis/decoded_plan.json
```

Planning and application default to dry runs. Application requires `-Apply`;
both PowerShell tools validate every exact workspace path before deletion,
reject reparse points and changed sizes, and save a deletion journal. No
recursive deletion is used. Plans must be regenerated after bindings or
selected development sources change. The raw capsule planner also preserves
sources named by any manifest with valid specimens. Older runs reused capsule
filenames across successful and empty manifests.

Evidence is retained in ignored analysis artifacts:
`target_cleanup_plan_checked.json`, `target_cleanup_applied.json`,
`target_cleanup_postcheck.json`, `target_decoded_cleanup_plan.json`, and
`target_decoded_cleanup_applied.json`. The raw-capsule postcheck found no
remaining eligible empty-corpus capsules and protected 1,574 bound sources.
`target_cleanup_tests_final.log` records **35 passing campaign-tool tests**,
including preservation rules, closure filtering and the low-space guard.

`isolate_planned.py` now stops between capture groups when less than 4 GiB
remains. Run one emulator capture process at a time: simultaneous large
groups can consume the reserve before any between-group guard runs. Failed
disk-full groups remain invalid evidence and require a fresh successful
capture; cleanup does not turn them into proofs or grant C coverage.
