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
interactive controller now uses the original eye meshes and eyelid
geometry described below.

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

## Eyes and eyelids in the fight

The opponent-tracking path at `0x0c08daf4` reads the other actor's head
position from `+0x1f0`. Helper `0x0c08ddd0` projects it into the inverse
head basis and derives the eye turns from the local X and Y deltas and
the world-space difference in head height. Under the observed scene
flag, Akira's Y turn stays zero. The two eyes have different Z limits
and each advances by at most 1,600 16-bit turn units per update.
`0x0c08dee6` draws both from the mirrored costume sockets under the head
joint. The native fight applies those operators to its own two poses
every simulation tick. It uses the neutral return path for the preview's
knockout state. The use of host `atan2f` leaves a small rounding difference
from the retail lookup table.

The linked face slots 4 through 7 close the eyelids in stages. The
opening's selector writes give the sequence `4 5 6 7 6 5 4 4`, followed
by slot 1. Akira and Wolf have those same four slots in their own head
packages.

The trigger is now recovered. The opening director at `0x8c0673a8`
walks six-byte records `{u16 due, u8 opcode, u8 actor, u16 mode}` and
opcode 10 reaches the face store at `0x8c06829a`. The retail image holds
the actor-1 records at `0x8c115a36` with due times 617 through 624, and
the actor-0 records at `0x8c115acc` with due times 277 through 284.
Their modes are `10 11 12 13 12 11 10 10`; a mode-0 record restores the
default face on the following tick. Observer RAM dumps at every eyelid
store resolve all 16 writes to those exact record addresses. An
interleaved opcode-5 command at maximum closure does not write the face.
`tools/face_stream_evidence.py` scans the image and checks the dumps.

These are authored opening events, not a periodic fight blink. The
26,000-frame reference poll has no other eyelid closures, and no retail
idle-fight interval has been observed. The native fight therefore keeps
the neutral face unless a MOTHEAD event authors another one; it no longer
inserts the old 95/141-tick, 240-tick preview sequence. Authored
nondefault expressions take priority, including slot 14 during knockout.

The retail image has no blink timer. Its writes to actor `+0x2232` are the
opening director (`0x8c06829a`), the MOTHEAD handler (`0x8c0aeb32`), and
code that installs or offsets the default face (`0x8c0998c2`, `0x8c099976`,
`0x8c099d9e`, `0x8c099df4`, `0x8c0a986a`, `0x8c0a9884`, `0x8c0ae786`).
Only the first two read the eyelid entries of the costume descriptor. This
comes from a scan of PC-relative loads of `0x2232`; a computed offset would
escape it.

Fights therefore close the eyes only where a motion's MOTHEAD stream says
so. Akira's and Wolf's pair package has such events in win motions: the
routine at `0x8c0a93f8` draws one of six rows (`0x8c102d7c` onwards) and
reads the motion id by fighter kind. Akira's `0x8e2` closes at frames 44-50
and reopens at 87-93; Wolf's `0x9fb` closes at 4-10 and reopens at 64-70.
The native fight plays these two as `VF3_NATIVE_POSE_WIN`. The other five
rows are not played yet.

The Dreamcast comparison replays the tracking math over 24 updates
from Akira and Wolf in Flycast state 47. It compares all four displayed
halfwords per update with a one-unit tolerance. The standalone
assembly check covers both eyes and all four eyelid slots for both
fighters. A fresh scripted ST01 run finishes 1,200 ticks with only
face slots 1 and 14 in its 2,402 trace rows; the old timer-driven blinks
are gone. The opening capture at field 408 is pixel-identical to the
previous native render.

```powershell
$ref = 'tools/emu/flycast-ref-build/flycast.exe'
$out = 'extract/analysis'
python tools/flycast_capture.py --emulator $ref `
    --state tools/emu/flycast-build/data/vf3_47.state --reference-frame 8 `
    --reference-state-ta 0 --reference-state-pc-series 0x0c08deca:1:0 `
    --reference-state-pc-series 0x0c08dfec:1:0 --timeout 10 `
    --out "$out/fight-eyes-oracle-points-v2"
python tools/fight_eye_samples.py "$out/fight-eyes-oracle-points-v2" "$out/fight-gaze.txt"
.\build\vf3nativeviewtest.exe --fight-gaze "$out/fight-gaze.txt"
```

## Reproduction

```powershell
python tools/face_stream_evidence.py extract/exe/1ST_READ.unsc.bin `
    --states extract/analysis/fight_face_states_v1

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
