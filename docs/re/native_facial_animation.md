# Facial animation in vf3port

The Dreamcast build stores the current facial model selector at actor
`+0x2232`. The draw callback at `0x0c0b1c92` uses the head joint matrix
at actor `+0x1c0` and submits that selector to `0x0c0a7662`. In
`MKAO_*.POL`, slots 1 and 14 are tagged meshes. Slots 2, 4–13 and 15
point to linked display nodes. The native renderer sends the selected
geometry through the same depth buffer as the head and eyes. Shun's
linked face repeats the 16-byte `0x0008000e` polygon-list header between
strip batches.

Timed command `0x11` in `MOTHEAD.BIN` selects the face at `0x0c0aea5c`.
The mode is byte 3. For the Akira and Wolf costumes in the interactive
port, mode 8 reads the selector at costume descriptor `+0x28` (slot
14), modes 10–13 read `+0x2a..+0x30` (slots 4–7), and default reads
`+0x22` (slot 1). The native preview uses the authored facial events of
its active clips. Akira's motion `0x56a` and Wolf's `0x7c6` both install
slot 14 on the first authored frame of their knockout clips. The
interactive gaze controller and any independently timed eyelid behavior
remain to be recovered.

The opening also has scene commands that write the selector directly.
Its native player reads a local `vf3_assets.vfa.title-face` alongside the
existing `title-travel` track. The file holds an eight-byte `VF3FACE1`
header and one pair of costume/slot bytes per actor per TA, beginning
at TA 149. It preserves the reference timing when entering at an
arbitrary opening field. Without the sidecar the opening uses slot 1
as a static preview.

The capture resolves 8,872 actor samples across TA 149–4584 using the 12
costumes' retail selector tables. The six independent Flycast savestates
match both actors' selector words. A separate 38-draw comparison checks
both the selector and the corresponding POL node relative to the
submitted head model. Wolf changes from slot 2 to 14 at TA 284 and to
1 at TA 324. Akira changes from slot 2 to 14 at TA 562 and to 1 at TA
573. Pai and Taka-Arashi use slots 4–7 in short sequences. A native
960×540 capture at TA 285 changes 353 pixels inside the face bounds
`[450,590) × [183,227)` against the previous static face build, with the
same native stage, camera and poses.

The native motion test reads the actual MOTHEAD records for both knockouts.
A render check projects both alternate faces through the fighter assembly.
A standard SDL fight driven by forward and periodic kicks also reached
both expressions. The physics trace reads slot 14 on Wolf at tick 269
and Akira at tick 850. This run completed all 1,200 ticks with a median
presentation interval of 16.66 ms and a 95th percentile of 18.20 ms.

## Reproduction

```powershell
$ref = 'tools/emu/flycast-ref-build/flycast.exe'
$out = 'extract/analysis'
python tools/flycast_capture.py --emulator $ref --hle-bios --reference-metadata `
    --reference-frame 4900 --reference-write-range 0x0c201216 2 `
    --timeout 480 --out "$out/intro_face_selector0"
python tools/flycast_capture.py --emulator $ref --hle-bios --reference-metadata `
    --reference-frame 4900 --reference-write-range 0x0c2035be 2 `
    --timeout 480 --out "$out/intro_face_selector1"
python tools/flycast_capture.py --emulator $ref --hle-bios --reference-metadata `
    --reference-frame 650 --reference-draw-tas '277,283,284,285,323,324,325,561,562,563,572,573,575,586,595,607' `
    --timeout 180 --out "$out/intro_face_draw_boundaries"
python tools/title_faces.py --clock "$out/intro_travel_clock/run.log" `
    --actors "$out/intro_face_selector0/run.log" "$out/intro_face_selector1/run.log" `
    --savestates "$out/st01_oracle_view_v1/data" `
    --draws "$out/intro_face_draw_boundaries/reference_draws.txt"
cmake --build build --target vf3port vf3nativeviewtest
.\build\vf3nativeviewtest.exe --fight-faces build/vf3_assets.vfa
.\build\vf3port.exe build/vf3_assets.vfa --title-field 408 --capture build/title-face-285.png
$pad = for ($tick = 1; $tick -le 1200; ++$tick) {
    if (($tick % 46) -eq 24) { '22' } else { '2' }
}
$pad | Set-Content build/face-ko-pad.txt -Encoding ascii
.\build\vf3port.exe build/vf3_assets.vfa --stage ST01 --frames 1200 `
    --physics-input build/face-ko-pad.txt --physics-trace build/face-ko.csv
```
