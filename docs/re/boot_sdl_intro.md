# VF3tb opening on the SDL boot path

The `vf3sdl` host runs the retail SH-4 opening from a local MK-51001
disc or asset bundle. This investigation starts at the game's entry
`0x8c004000` with neutral input. The comparison covers the game's own
opening through the title and attract sequence.

The cold SDL boot reaches the title and plays the opening music. At logo
countdown 126, all 352 bytes in the SDL and Flycast TA streams match.
The scanout pixels, absolute start timing, and full audio output still
differ. Earlier checkpoints below describe the progression of fixes.

## Guest boot throughput

This benchmark measures the `vf3sdl` research host. See
[the playable game's FPS measurements](native_frame_cadence.md) for
`vf3port` and its D3D11 compute rasterizer.

For a separate Windows research build with the local GDI and guest image,
configure and build the guest host explicitly.

```powershell
cmake -S . -B build/research -G Ninja -DCMAKE_BUILD_TYPE=Release -DVF3_SDL3=ON -DVF3_NATIVE_ASSETS=ON
cmake --build build/research --target vf3sdl
```

Measure the same SDL field interval on both builds. The tool runs a cold boot
with dummy video and audio drivers and disables the host frame limiter. It
times the interval between two field-boundary messages. The log records TA
words and render starts so the workload can be checked before comparing rates.

```powershell
python tools/vf3sdl_field_rate.py build/research/vf3sdl.exe 445 465 --assets build/research/vf3_assets --log build/research/intro_445_465.log
```

On the Windows Release build with the diagnostic cache, this 3D interval took
5.897 seconds for 20 fields (3.392 fields/s). The two boundary records logged
180,128 and 160,880 TA words respectively, with one render start each.

The guest's hot diagnostic checks cache whether each switch was set at
launch. `VF3_NATIVE_DISPLAY_LIST` is read dynamically because the display
replays toggle it between ticks in the same process.

The default dispatcher memoizes the selected adapter by masked guest PC.
On a cache miss it checks the same claims in the same order and still ends
at `vf3_matrix_adapter`. The handwritten cases and state-dependent routes
run before the cache, and the selected adapter handles the address mirror
as it did before. `python tools/gap_serve_audit.py` checks the ownership
chain and its fallback.

With the adapter cache, the same 20 fields took 5.572 seconds (3.589 fields/s,
about 6% more throughput). The two runs logged identical TA word and class
counts, rasterized pixel counts, render starts and guest instruction counts
for all 466 fields. Five strict replay corpora matched all 1,682 cases.

## Rasterizer and render completion

The SDL window now presents one output pixel per PVR scanout pixel. When
the scanout is 640×476, the 640×480 window adds two black rows at each
edge. `tools/intro_video_replay.py --sdl build/vf3sdl.exe` reads the SDL
render target and verifies the 304,640 source pixels and the border for
each checkpoint below. The script renders the captured TA list into PVR
VRAM, points the scanout registers at that bank, and passes the result to
the same SDL presentation path as the running game. It compares those
pixels with the reference scanout decoded independently from Flycast's VRAM.

The normal Windows launch finds `vf3_assets` beside the executable with
`SDL_GetBasePath`. SDL3 owns the returned string. Freeing it during bundle
lookup corrupted the heap when `SDL_Quit` later cleaned up. The same build
exited normally when passed an explicit `--assets` path. After removing
the free, the default launch with SDL's dummy video and audio drivers
reached the demo and exited with code 0 after 445 fields. The SDL PPM
matches all 304,640 pixels decoded independently from that run's VRAM
snapshot. The final winding correction was verified in the offline
replays below.

The retail demo sets `FOG_DENSITY=0x890d`. The old rasterizer treated its
exponent as four signed bits and used the inverse of the fog-table
coefficients. The replacement uses the signed low byte and the
interpolated reciprocal depth, as in the reference's Dreamcast PVR model.
The renderer also keeps the blend target in ARGB8888 until RGB565
writeback, uses perspective-correct Gouraud colors, applies the cull mode
with strip winding, and sorts translucent triangles when the region
configuration enables autosort.

| Capture | TA | Scanout | Previous differing pixels | Current differing pixels | Largest current RGB channel error |
| --- | ---: | ---: | ---: | ---: | ---: |
| Logo fade at countdown 126 | 24 | 25 | 0 | 0 | 0 |
| First 3D transition with the logo overlay | 152 | 154 | 13 | 13 | 8 |
| Attract | 173 | 175 | 90 | 77 | 8 |
| Akira close-up | 218 | 220 | 28 | 24 | 8 |
| Attract | 263 | 265 | 55 | 26 | 80 |
| Attract | 318 | 320 | 51 | 23 | 8 |
| Attract | 478 | 480 | 18 | 14 | 8 |

Each comparison covers 304,640 pixels with the same TA stream and VRAM
snapshot. Flycast's `core/hw/pvr/ta_vtx.cpp` converts the face colour and
intensity separately from the upper float halfwords to bytes, multiplies
RGB as integers and divides by 256 before interpolation. It passes face
alpha through and preserves the offset latch when a header only updates
the base latch. The research renderer's TA decoder also reads the alpha components
of all three float-colour vertex layouts. Flat shading takes the strip
triangle's last vertex, as described in Flycast's `core/rend/sorter.cpp`.

The ARGB4444 texture path now expands alpha to eight bits by replicating
the nibble, like RGB. This matches `Unpacker4444_32` in Flycast's
`core/rend/texconv.h`. Using the original four-bit value for alpha reduced
even the fully opaque texel's source blend to 15/255. The close-up dropped
from 10,644 differing pixels to 2,048 with this fix alone. With coverage
and interpolation on the 8-bit subpixel grid and a top-left fill rule,
the remaining 17 high-error title pixels at x=322 disappeared. The sprite
sample there lands just below texel U=170 on that interpolation grid and
just above it using the original floating-point vertices.

For 8-bit fractional offsets X and Y, the hardware sampler rounds the
bottom-right weight with `(X * Y + 128) >> 8`. The other three weights keep
the X and Y totals intact, and the filtered channel rounds to UNORM16 before
conversion to float. A D3D11 compute probe on the local GPU matched the model
for all 4,194,304 channels of a synthetic 2×2 RGBA8 texture sampled on a
1,024×1,024 grid. The TA replays verify the model against the NVIDIA OpenGL
captures, including the normalized precision of the fog-table lookup. The
rasterizer applies the reference's clip-space and viewport conversions
before rounding vertices to even at subpixel ties. Together these changes
lowered the total from 7,282 to 255 differing pixels across seven checkpoints.

For the later fight shots the PVR now evaluates opaque modifier volumes
against opaque and punch-through depth, combines their inclusion and
exclusion areas, and scales RGB by the low byte of `FPU_SHAD_SCALE` over
256 for receivers with the PCW Shadow bit. This follows the ordering and
stencil operations in Flycast's `core/rend/gles/gldraw.cpp`. The TA 263
replay had 8,818 pixels with a channel difference above 24 before applying
the modifier volumes. TA 318 had 4,698 such pixels before that pass.

The OpenGL reference writes logarithmic reciprocal depth in `core/rend/gles/gles.cpp`
and allocates a 24-bit depth attachment in `core/rend/gles/gltex.cpp`. The port
now compares quantized depth keys, retaining reciprocal depth for shading.
Triangle edge equations use double precision, and Gouraud interpolation
starts from the per-vertex colour products, matching the shader's operation
order. These changes lowered the total from 255 to 177 differences. At
TA 263, pixel (483, 207) now differs by up to 80 in one RGB channel. Two
opaque fragments at reciprocal depths 0.0984085873 and 0.0984086245 map to
the same local depth key, 6,545,441. The strict greater-than test keeps the
first fragment at that pixel, while the capture has the second. TA 318 now
has zero channel errors above 8. Translucent modifier volumes and a complete
cold-boot comparison remain open.

An experiment evaluated the shader expression with host `float` operations
(`log2f(1 + max(100000*z, -0.999999))/34`) instead of the current double
intermediate. The same seven TA/VRAM replays gave pixel differences
`0, 13, 78, 24, 26, 26, 14`, versus `0, 13, 77, 24, 26, 23, 14` for the
existing path; the maximum error in TA 318 rose from 8 to 28 and the TA 263
depth conflict remained. The experiment was reverted. Shader source precision
alone does not establish the OpenGL implementation's depth quantization.

### Character selection reference replay

The reference capture tool can now record the Maple poll script and TA / PVR
checkpoints in the same run. It forces the interpreter for this combined mode
because the TA observer is initialized there. A cold boot using
`tools/vf3_arcade_menu_polls.txt` reaches scene 5, the retail **SELECT 3
CHARACTERS** screen. At TA 298 the title trace says scene 5, substate 0,
countdown 18; the latest preceding Maple observation is poll 862, game frame
279. At TA 348 the trace says scene 5, substate 1, countdown -32; the latest
preceding poll is 912, game frame 329. The PVR checkpoints at 300 and 350
show the same Akira portrait, information and character grid, with the first
selection marked by the latter checkpoint.

`tools/frontend_video_replay.py` replays the captured TA list into the same
PVR state and compares its scanout with Flycast. TA 298 against scanout 300
differs in 292/304,640 pixels, maximum channel error 168; TA 348 against
scanout 350 differs in 384/304,640, maximum 240. The following TA lists
(299/349) differ in 18,071/11,939 pixels respectively, which supports the
two-frame pairing but does not prove the live SDL produces those commands.
In both replays the SDL presentation readback is identical to its own PVR
scanout, including black borders. These measurements cover reference TA
playback, not the live boot-to-selection path.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --arcade-trace --arcade-pad tools/vf3_arcade_menu_polls.txt `
    --reference-frame 400 --pvr-checkpoint 250 --pvr-checkpoint 300 `
    --pvr-checkpoint 350 --reference-title --timeout 70 `
    --out extract/analysis/menu_ref_arcade_select
python tools/frontend_video_replay.py extract/analysis/menu_ref_arcade_select `
    --ta 298 --scanout 300 --out extract/analysis/menu_replay_298 --sdl build/vf3sdl.exe
python tools/frontend_video_replay.py extract/analysis/menu_ref_arcade_select `
    --ta 348 --scanout 350 --out extract/analysis/menu_replay_348 --sdl build/vf3sdl.exe
```

The replay exits 1 when pixels differ, even if SDL presentation matches.

`--ties` re-renders the frame with point-sampled coordinates shifted by
0.001 texel in each direction. At TA 298, 221 of the 292 differing pixels
are reproduced by a neighbouring texel; at TA 348, 270 of 384. The other 71
and 114 differ by at most 8 in a channel, one RGB565 step. The
full-width rows 23, 167 and 403 and most of rows 470/475 are sprites scaled
by about 1.25 whose sample lands exactly on a texel boundary after subpixel
snapping. The reference takes the texel below at rows 23, 167, 403 and 470,
and takes either one at row 475 depending on the glyph's V tile, so a
constant bias does not reproduce it.

Two explanations were tested and not adopted. `pvr2_filter_probe` shows the
local GPU's D3D11 point sampler truncates (the upper texel starts exactly at
the boundary), so rounding coordinates to 1/256 texel is not supported; this
does not measure the OpenGL projective divide. Forming `uv*z` in float
before interpolation, as Flycast's vertex shader does, gave 290 and 381 here (from 292 and 384)
but moved the seven intro checkpoints from 177 to 182 differences
(`0, 11, 80, 20, 31, 28, 12`), so it was reverted. These ties are a property
of the Flycast/OpenGL reference; they are not evidence about PVR2 hardware.

The replay returns 1 when a frame differs from Flycast.

```powershell
cmake --build build --target vf3sdl vf3frameevents vf3pvr vf3ta
.\build\vf3frameevents.exe
.\build\vf3ta.exe --self-test
.\build\vf3pvr.exe --self-test
python tools/intro_video_replay.py --sdl build/vf3sdl.exe
```

The standalone sampler probe uses a D3D11 compute device and a synthetic
texture. It opens no window and requires no game files.

```powershell
gcc -std=gnu99 -Isrc tools/pvr2_filter_probe.c -o build/pvr2_filter_probe.exe -ld3d11 -ld3dcompiler
.\build\pvr2_filter_probe.exe
```

With these raster changes, the SDL host also ran 18 live attract fields
from `extract/analysis/p1/frm_keep/st.bin.000280` at entry `0x8c059b48`
with the VRAM snapshot from scanout 265. The final field submitted 146,576
TA words and its exported PPM matched all 304,640 pixels decoded from the
port's own VRAM. This checks runtime rendering and scanout from the saved
state. The seven captured checkpoints above measure Flycast parity.

With the colour changes, the cold SDL run reached scene 3, substate 5
and exited at field 465. The exported image matched all 304,640 pixels
decoded independently from the SDL run's VRAM snapshot.

```powershell
$env:SDL_VIDEODRIVER = 'dummy'
$env:SDL_AUDIODRIVER = 'dummy'
$env:VF3_TALOG = '1'
$out = 'extract/analysis/intro_video_replay/sdl465'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 465 --headless --fps 0 `
    --dump-frame "$out.ppm" --dump-pvr "$out.pvr" --wav-out "$out.wav" *> "$out.log"
python tools/pvr2_scanout.py "$out.pvr" "${out}_vram.ppm"
python tools/pvr2_frame_diff.py "$out.ppm" "${out}_vram.ppm"
```

The host now schedules the render-completion IRQ using the timing model
in Flycast's `core/hw/pvr/spg.cpp`. A populated TA list takes 450,000 cycles
plus 100 cycles per byte, capped at 1,500,000 cycles. The host delivers the
IRQ at a slice boundary after the deadline. The regression test covers an
empty list, the 88-word fade and a full demo list, including the cycle
before completion and acknowledgement. The boot with this schedule reached
field 475. The first 16 demo TA intervals retained their 3,446,568-cycle
median versus 13,345,472 in Flycast, so the render-end deadline alone does
not account for the cadence gap. Its 349,485 PCM frames matched the
earlier SDL boot, while 19,977 of the first 20,000 stereo frames aligned
at first sound still differ from Flycast.

### Fade to white and the title screen

The demo (scene 3, substate 5) ends at TA 4586 of the cold REIOS boot. TA
index here is the captured list number; `vf3port` numbers the same pictures
one lower (its TA 4497 matches list 4498, and its prompt blink was already in
that convention).

| Captured list | What retail draws |
|---|---|
| 4554–4577 | Table fog goes to white: `FOG_COL_RAM` turns `0xffffff`, and both `FOG_DENSITY` and the 128 table entries change on every list until the density is 0 and every entry is 255. |
| 4587 | White with the centred copyright line only. |
| 4588–4594 | Logo zoom from `CP_TITL.BIN` page 1: each list adds a copy 319.92×240 smaller (6 copies, 2559×1920 down to 959.76×720), point sampled. |
| 4595 | White and copyright. |
| 4596 on | Full `CP_TITL.BIN` page 0, bilinear, alpha 5, 5, 13, 21, … in steps of 8 to 255. |
| until 4907 | Substate 7 counts 320 down, one list per field, then substates 8 and 9 load the idle fight on ST01. |

Both texture pages match `CP_TITL.BIN` in VRAM byte for byte (`0x2f1800`
page 0, `0x6f2c80` page 1). "Press Start" keeps its 24-on, 8-off cycle: on
the card it shows when `(list - 121) % 32 < 24`, from list 4588.

`src/host/native_port_title_card.c` draws the card and
`src/native/opening_fade_fog.inc` holds the measured registers, generated by
`tools/opening_fade_fog.py`. Scanout N shows list N−2 rendered with the
registers of snapshot N−1 (list 4568 with snapshot 4569 reproduces scanout
4570 but for 5 pixels). The preview stays on the card after the 320 fields
because the idle fight is not ported.

`vf3port` against scanouts of lists 4498, 4568, 4582, 4588, 4598, 4618, 4638
and 4904, with the port picture cut to RGB565 and scaled from its 960×540
window to 640×480, gave mean absolute RGB errors of 2.61, 2.36, 0.86, 3.14,
0.55, 1.50, 2.70 and 2.70. This compares the 3D renderer's preview with
Flycast; it is not pixel parity.

```powershell
function Capture($out, $last, $lists) {
    python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
        --hle-bios --reference-title --reference-frame $last --timeout 1500 `
        --out "extract/analysis/$out" ($lists | ForEach-Object { '--pvr-checkpoint', $_ })
}
Capture intro_fade_dense_a 4567 (4552..4566)
Capture intro_fade_dense_b 4579 (4567..4578)
Capture intro_end_ref 4930 (4500,4570,4584,4590,4600,4620,4640,4660,4700,4750,4800,4850,4900,4906,4915)
python tools/opening_fade_fog.py extract/analysis/intro_fade_dense_a `
    extract/analysis/intro_fade_dense_b --first 4552 --last 4578 --out src/native/opening_fade_fog.inc
# List L is port field (L-150)*3 in the demo, and 13311 + (L-4587) on the card.
.\build\vf3port.exe --title-field 13342 --capture extract/analysis/title_card_4618.png
```

### Main menu in the standalone port

The cold Flycast main-menu cycle enters scene 23 at poll 699 and draws Team
Battle Mode first. The Down pulse at poll 710 changes to Normal Mode. Later
pulses visit Training Mode, VS Records, History and Options before wrapping
to Team Battle Mode. The Up pulses traverse those entries in reverse.

TA lists 212, 234, 259, 284, 309 and 334 supply the sprite bounds and UVs
for those six entries. The background is the first 524,288 bytes of
`CP_TITL.BIN` at VRAM64 `0x2e4000`. The arrows and labels use 131,072 bytes
from `CP_ASC.BIN+0x48000` at VRAM64 `0x5a9880`. Both ranges match the
scanout-236 VRAM snapshot byte for byte. Black table fog at reciprocal
depth 1/300 gives the title page a retained RGB multiplier of 0.20414.
The labels bypass fog.

`vf3port` uses these quads with the existing title and font textures from the
VFA. It opens the menu immediately on Start. Normal Mode opens character
selection. The retail transition animation, menu sounds and the other modes
remain open. Cancel returns to the paused opening and the completed match
accepts X or controller East to return to the menu.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --arcade-trace --arcade-pad tools/vf3_main_menu_polls.txt `
    --reference-frame 560 --reference-title --timeout 120 `
    --pvr-checkpoint 236 --pvr-checkpoint 261 --pvr-checkpoint 286 `
    --pvr-checkpoint 311 --pvr-checkpoint 336 --pvr-checkpoint 511 `
    --out extract/analysis/menu_ref_main_cycle
python tools/native_menu_replay.py extract/analysis/menu_ref_main_cycle
```

The standalone replay drives the title through the normal input loop with
SDL's dummy drivers. All six rendered labels are closest to the correct
retail checkpoint. Full-aperture mean absolute RGB errors range from 3.17 to
3.36 on an 8-bit scale, after scaling the port's 720×540 aperture to 640×480
and comparing the first 476 rows. The replay also checks both wrap directions,
held Start, five held Down ticks and cancel.

### Normal Mode character selection in the standalone port

The cold retail Normal Mode run confirms A at poll 740. The guest enters
scene 5 at poll 777. The TA 313 list and scanout 315 show the single-character
heading and a 12-cell roster. `CP_SELVF.BIN` supplies the two 512×512
ARGB1555 pages. They match VRAM64 at `0x5f0080` and `0x264000`.
The first cell starts at (41.28, 348) in the logical 640×480 aperture.
Each column steps by 92.88 pixels and the second row starts at y=408.

The native menu uses those pages for the background, heading, names, grid,
cursor, eight biography rows and two countdown digits. The first change from
20 to 19 occurs at TA marker 358, 100 lists after scene 5 enters at marker
258. Subsequent changes occur every 64 lists through marker 934. The native
countdown shows zero until the player confirms or cancels.

The large panel draws the original `MKAO_*.POL` head and eye meshes with
their `MKAO_*.TEX` textures. The capture tool matches vertices by UV within
each material and solves for screen X times W, screen Y times W and W from
the original model-space vertices. Across the 12 heads, the fits use
37–169 matched vertices per head, with maximum screen-space error under
0.00005 px in those points. The head turns and blinks as measured in
[select_head_motion.md](select_head_motion.md); the lists before a head appears
and the blink schedule are preview parameters. Gaze, transitions and automatic
selection at timeout remain open.

The original native fight slice wires Akira and Wolf in both roles. The expanded
SDL preview also launches the other ten choices against Pai or Lau, using
character-specific costumes, idle and punch clips alongside shared preview
actions. Both sides retain their assets through rematches. Retail combat for
the expanded roster and campaign progression remain pending.

```powershell
$env:Path = 'C:/msys64/ucrt64/bin;' + $env:Path
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --arcade-trace --arcade-pad tools/vf3_normal_select_polls.txt `
    --reference-frame 430 --reference-title --pvr-checkpoint 315 --timeout 120 `
    --out extract/analysis/native_normal_select_retail
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --arcade-trace --arcade-pad tools/vf3_select_roster_polls.txt `
    --reference-frame 940 --reference-title --pvr-checkpoint 315 --pvr-checkpoint 600 `
    --timeout 180 --out extract/analysis/native_select_roster_retail
gcc -Isrc/media tools/select_model_points.c src/media/pol.c src/media/pol_mesh.c `
    -o build/select_model_points.exe
python tools/select_screen_data.py extract/analysis/native_select_roster_retail/reference_ta.bin `
    src/host/native_port_select_data.inc
python tools/native_menu_replay.py extract/analysis/menu_ref_main_cycle `
    --selection-reference extract/analysis/native_normal_select_retail/reference_pvr.bin.315
```

The native replay checks all 12 portraits, cancel, rejection of an unavailable
pick, and both fight launches and rematches. The first fight and rematch
ticks in the physics traces check actor identities and idle clips
`0x41A` (Akira) and `0x5C8` (Wolf). The retail pixel comparison checks
placement and measures mean absolute RGB error against the Dreamcast
Normal Mode capture on an 8-bit scale. The corrected Akira panel differs
by 10.04 RGB levels, down from 94.56 with the versus portrait. The
biography region differs by 18.43, and the full aperture by 20.23.

### Normal Mode standing strikes

Cold Flycast runs with Akira and Wolf selected show the following player
motions. `MTAKIWOL.BIN` supplies the cycle lengths. The delay from the
start of the clip to the first active frame and the base damage come from
`MOTHEAD.BIN` initialization opcodes `0x02` and `0x04`. The window below
uses the retail clip's one-based clock and excludes its end frame.

| Fighter | Input | Motion | Active window | Cycle | Base damage |
|---|---|---:|---:|---:|---:|
| Akira | Punch | `0x62f` | `[9, 11)` | 32 | 12 |
| Akira | Kick | `0x1b3` | `[14, 16)` | 49 | 25 |
| Wolf | Punch | `0x611` | `[12, 14)` | 34 | 14 |
| Wolf | Kick | `0x220` | `[16, 18)` | 51 | 30 |

These runs take place on ST09 against Pai in costume `0x13`, identified by
the actor's costume byte and the `PA2` asset mapping. In the punch run, Pai
takes damage on poll 1929 at Akira's clip frame 9 and starts `0x0a3` on the
next game frame. Her life falls from 201 to 184. With the early kick, she
takes damage on poll 1935 at Akira's clip frame 14 and starts `0x60f` on the
next game frame. Her life falls from 201 to 171. The native Akira–Wolf
preview uses the decoded base damage, the standing-strike counter rule
described below, and those two reaction clips. The remaining counter paths,
reaction selection, blend, and movement during contact still need to be
recovered. In the held-guard
captures, both fighters enter `0x093`. Akira and Wolf retain 201 life through
their first blocked hit. The preview models zero damage on a blocked basic
strike. The guard follow-up is wired from the captured timelines and the
per-character set table (`0x0c031938` Akira, `0x0c031998` Wolf, read through
`0x8c074930`): pressing guard plays `0x093` for its ten authored frames, the
stance entry (`0x6c6` Akira / `0x6cc` Wolf) for two, then the hold clip
(`0x6c7` / `0x6cd`) at its twenty-frame cycle. Releasing lets the active clip
finish (the hold completes its current cycle) unless a movement input leaves
it. The clean Wolf capture shows the whole chain (`0x093` frames 1-10 at
game frames 910-919, `0x6cc` 1-2, `0x6cd` 2-20, idle at 943 after release at
933). Akira's held-guard capture happens to be a block-reaction run (Pai's
`0x966`/`0x968`/`0x969` are blocked), so Akira's variant-0 clips are the
data-derived prediction. The three variants per group and the byte that
selects them are still unresolved; a block keeps the hold clip.

```powershell
python tools/normal_fight_probe.py akira neutral extract/analysis/normal-fight-akira-neutral
python tools/normal_fight_probe.py akira punch extract/analysis/normal-fight-akira-x `
    --compare extract/analysis/normal-fight-akira-neutral
python tools/normal_fight_probe.py akira kick extract/analysis/normal-fight-akira-early-kick `
    --poll 1890 --compare extract/analysis/normal-fight-akira-neutral
python tools/normal_fight_probe.py wolf neutral extract/analysis/normal-fight-wolf-confirmed-neutral
python tools/normal_fight_probe.py wolf punch extract/analysis/normal-fight-wolf-confirmed-x `
    --compare extract/analysis/normal-fight-wolf-confirmed-neutral
python tools/normal_fight_probe.py wolf kick extract/analysis/normal-fight-wolf-200 `
    --compare extract/analysis/normal-fight-wolf-confirmed-neutral
```

Use `--reuse` to compare existing captures. `vf3nativeviewtest --fight-contacts`
checks the four asset records and the native posed contact fixtures.
`vf3nativefight` checks the authored window boundary, base damage, guard
and recovery timing. The menu replay exercises both sets of standing strike
IDs through the SDL launcher.

The paired replay below runs both captures and their neutral controls through
ST09 in the native runtime. The retail capture has three Maple polls per
gameplay sample. The audit checks that both actors' motion, position and life
agree within each poll group and that the game-frame counter advances by one
between groups. It records every packet preceding a sample and flags mixed
inputs, since the guest's input latch has yet to be traced. The native replay
uses the last preceding packet for this diagnostic.

```powershell
$neutral = 'extract/analysis/normal-fight-akira-neutral/arcade_polls.csv'
python tools/physics_audit.py arcade-check extract/analysis/normal-fight-akira-x/arcade_polls.csv `
    $neutral build/normal-punch-pair --start 1878 --ticks 21 --poll-stride 3 `
    --key 0x400:0x10 --require-event health_loss
python tools/physics_audit.py arcade-check extract/analysis/normal-fight-akira-early-kick/arcade_polls.csv `
    $neutral build/normal-kick-pair --start 1878 --ticks 21 --poll-stride 3 `
    --key 0x200:0x20 --require-event health_loss
```

Each replay writes four traces, two input scripts, and `report.json` under
its output directory. Both comparisons are `INCOMPARABLE`. The reference
has Pai (`0x13`) and the native version has Wolf (`0x14`). Their starting
origins also differ. The punch begins at tick 9 in Flycast and tick 8 in SDL.
The kick begins at tick 6 in Flycast and tick 5 in SDL. Retail damage is
visible at ticks 17 and 19, respectively. The native opponent takes no
damage in either window. The different setups and unverified packet latch
prevent those observations from isolating an error in damage or timing.

#### Retail kick life write

The early kick was replayed with a two-byte write watch on Pai's life at
`0x0c2013d2` (`actor + 0x46`). The write log and the controller trace join
uniquely at TA 837. Between polls 1934 and 1935, `0x0c0b1330` changes the
halfword from `0x00c9` to `0x00ab`. Its caller returns to `0x0c076936`.
At `0x0c07692a`, that caller loads the resolved damage from stack `+0x54`
into `r6` and passes it to `0x0c0b12ac`. The life routine then subtracts
that amount on the live-match path and clamps at zero. The extra five
points are already present in the caller's damage value.

```powershell
$env:Path = 'C:\msys64\ucrt64\bin;' + $env:Path
$out = 'extract/analysis/normal-fight-akira-kick-life-write'
Get-Content tools/vf3_normal_fight_polls.txt | Set-Content build/normal-fight-kick.pad -Encoding ascii
Add-Content build/normal-fight-kick.pad '985 995 4', '1890 1895 200' -Encoding ascii
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --arcade-trace --arcade-pad build/normal-fight-kick.pad `
    --reference-title --reference-ta-word 0xdeadbeef --reference-frame 825 `
    --reference-write-range 0x0c2013d2 2 --timeout 55 --out $out
python tools/physics_audit.py life-writes "$out/arcade_polls.csv" "$out/run.log" `
    --press 1890 --end 1940 --actor-address 0x0c20138c
python tools/sh4_linear.py 0x0c0b12d4 0x0c0b1338
python tools/sh4_linear.py 0x0c076926 0x0c076938
```

The same input replay captured the caller's registers and stack at TA 837.
At `0x0c075d56`, stack `+0x54` contains the kick's damage (25), `+0x68`
contains Pai's interrupted motion damage (10), and `+0x8c` contains 5.
The disassembly traces the second value to the defender's byte at `+0x1a22`.
The counter path at `0x0c075a40..0x0c075a48` halves that value with an integer
shift. `0x0c075d48..0x0c075d74` adds the bonus and caps the sum at base plus
half the base. At `0x0c076932` the final `r6` is 30 for this hit. This also
accounts for the punch observation with base 12 against the same interrupted
motion.

For this standing-strike path, `0x0c0ad47c` loads the first MOTHEAD header
word into actor `+0x1a04` and `0x0c0ad4a0` installs its active form at
`+0x48`. The defender's active flags are copied to stack `+0x5c` at
`0x0c075154`. In the kick checkpoint that word is `0x84800000` for Pai's
`0x968`, matching the record header. The contact resolver tests bit
`0x00800000` at `0x0c075a2a` before adding the half-damage bonus. Both Akira
standing strikes and Wolf's punch have header word `0x84800000`. Wolf's
kick has `0x80800000`. The other header flag word is zero for all four.

The native fight now uses this bit for counter damage between supported
standing strikes, with either fighter attacking and either strike as the
interrupted move. The same rule leaves base damage when the interrupted
motion lacks the bit. The regression covers both fighter roles, a kick as
the interrupted action, a cleared flag, integer rounding, and the cap.
Other retail contact branches and follow-up damage modifiers remain open.
The paired full-fight replays still have different opponents and starting states.

```powershell
$out = 'extract/analysis/normal-fight-akira-kick-damage-path'
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --arcade-trace --arcade-pad build/normal-fight-kick.pad `
    --reference-title --reference-ta-word 0xdeadbeef --reference-frame 870 `
    --reference-state-ta 837 --reference-state-pc 0x0c076932 `
    --reference-state-pc 0x0c075d56 --reference-state-pc 0x0c0767ae `
    --timeout 55 --out $out
python tools/state_ram.py "$out/reference_state.bin.0c075d58" --registers
python tools/state_ram.py "$out/reference_state.bin.0c075d58" 0x0c31f998 0x40
python tools/state_ram.py "$out/reference_state.bin.0c076934" --registers
python tools/sh4_linear.py 0x0c07514a 0x0c075156
python tools/sh4_linear.py 0x0c075a24 0x0c075a52
python tools/sh4_linear.py 0x0c075d48 0x0c075d76
.\build\vf3nativefight.exe
```

#### Standing counter reaction selection

The punch replay writes `0x0e0000a3` to Pai's queued motion at actor `+0x34`
on TA 835. The kick queues `0x0a00060f` on TA 837. Both words are still in
the actor when `0x0c076932` calls the life routine with 17 and 30 damage,
respectively. The punch write is at `0x0c0761e0`. The kick path queues the
motion at `0x0c0764ba`.

MOTHEAD initialization command `0x04` supplies the hit flags written to the
attacker's `+0x1a24` at `0x0c0ada38`. Akira and Wolf both have `0x80000000`
for the standing punch and `0x44000001` for the standing kick. In the captured
front counter, the punch calls `0x0c074afe` with group 3. The kick's
`0x40000000` bit sends it to the group 4 call even before the damage threshold.
The helper takes the table number from the low byte of the hit flags. The
captured punch uses table 0, row 25, for `0x0a3`. The kick uses table 1,
whose two front entries in group 4 both give `0x60f`.

The playable slice selects these two reactions from the authored flags on
supported standing counters for either fighter, including when the interrupted
strike is a kick. Its facing test approximates the captured front contact.
The retail selector also uses stance and the contact side. Those inputs, the
remaining reaction branches, and reaction blend and movement still need work.

```powershell
$env:Path = 'C:\msys64\ucrt64\bin;' + $env:Path
$punch = 'extract/analysis/normal-fight-akira-punch-reaction'
$kick = 'extract/analysis/normal-fight-akira-kick-damage-path'
Get-Content tools/vf3_normal_fight_polls.txt | Set-Content build/normal-fight-punch.pad -Encoding ascii
Add-Content build/normal-fight-punch.pad '985 995 4', '1900 1905 400' -Encoding ascii
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --arcade-trace --arcade-pad build/normal-fight-punch.pad `
    --reference-title --reference-ta-word 0xdeadbeef --reference-frame 845 `
    --reference-state-ta 835 --reference-state-pc 0x0c076932 `
    --reference-write-range 0x0c2013c0 4 --timeout 55 --out $punch
python tools/standing_counter_audit.py "$punch/reference_state.bin.0c076934" `
    "$kick/reference_state.bin.0c076934"
```

#### Kick reaction clearance

After the lookup returns `0x60f`, the helper at `0x0c074a3a` subtracts the
attacker's terrain sample (`+0x15dc`) from the defender's attachment 10
world Y (`+0x434`). It keeps `0x60f` when the difference is greater than
`0.75` and returns `0x1a3` otherwise. The ST09 Akira–Pai kick checkpoint
has Y `8.0823975` and terrain `7.2765946`, giving `0.8058028` and keeping
`0x60f`. Two retained invocations of the retail selector start from
`0x60f` and leave with `0x60f` at `0.9999990` and `0x1a3` at `0.6900597`.
Those two invocations exercise the helper with different move flags from
the ST09 standing kick.

At TA 837 the four-byte watch on `0x0c2005c0` records the exact terrain
value stored by `0x0c0c6820`. Its loop calls the terrain sampler
`0x0c068e0e` on 28 world-space points, passing X and negated actor-space Z.
The sample at `+0x15dc` is point 13. In the hit checkpoint, its world
position `(-0.5055354, 8.3524332, -0.5530688)` matches attachment 10.

The SDL contact path supplies the difference using the currently sampled
fight poses and its terrain lookup, and the playable port loads `0x1a3`
from the 88-frame MT record. The native replay checks both observed sides
of the threshold and the equality case. The pose and terrain samples are
taken together at native contact time. Retail caches the terrain result in
an earlier pass, and exact transform and sampling-time parity are open.
The front-contact selection still uses the playable slice's facing rule.

```powershell
$env:Path = 'C:\msys64\ucrt64\bin;' + $env:Path
$out = 'extract/analysis/normal-fight-akira-kick-ground-source'
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --arcade-trace --arcade-pad build/normal-fight-kick.pad `
    --reference-title --reference-ta-word 0xdeadbeef --reference-frame 838 `
    --reference-state-ta 837 --reference-state-pc 0x0c074a48 `
    --reference-write-range 0x0c2005c0 4 --timeout 55 --out $out
python tools/state_ram.py "$out/reference_state.bin" --registers
python tools/sh4_linear.py 0x0c0c6806 0x0c0c6832
python tools/sh4_linear.py 0x0c074a3a 0x0c074a52
python tools/standing_counter_audit.py `
    extract/analysis/normal-fight-akira-kick-damage-path/reference_state.bin.0c076934 `
    --height-cases extract/analysis/seventh_c12_cases/f_8c074afe.cases
```

#### Timing from life loss to reaction

In the ST09 punch counter, Pai loses 17 life at poll 1929 (TA 835) while
still on frame 5 of `0x968`. Pai then plays `0x0a3` at frame 1 on poll
1932 and at frame 2 on poll 1935. Akira's punch advances through frames
9, 10 and 11 on those samples. In the kick counter, Pai loses 30 life
at poll 1935 (TA 837) on frame 7 of `0x968`, then plays `0x60f` at frames
1 and 2 on polls 1938 and 1941. Akira advances through frames 14, 15
and 16. Neither observation has a paused attack or reaction frame.

The kick's write watch confirms the order. `0x0c0764ba` writes the queued
motion `0x0a00060f` at defender `+0x34` on TA 837. On TA 838,
`0x0c0aa190` publishes it at `+0x38` and `0x0c09efdc` writes frame 1 at
`+0x3e`. The `reaction-timing` audit samples at the same phase of each
three-poll group. The guest frame counter can advance one poll before
the actor motion and life fields change.

The playable standing counter now applies damage on contact and keeps the
interrupted pose visible for that tick. It installs the reaction before the
next action update, starting at the first authored frame. The isolated
native replay exercises an interruption on the last frame of the old clip
and checks that the attacker and reaction advance on consecutive ticks with
no repeated damage. Other branches and knockback still need equivalent
retail and SDL fixtures.

```powershell
$env:Path = 'C:\msys64\ucrt64\bin;' + $env:Path
$out = 'extract/analysis/normal-fight-akira-kick-reaction-timing'
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --arcade-trace --arcade-pad build/normal-fight-kick.pad `
    --reference-title --reference-ta-word 0xdeadbeef --reference-frame 841 `
    --reference-write-range 0x0c2013c0 12 --timeout 55 --out $out
python tools/physics_audit.py reaction-timing "$out/arcade_polls.csv" `
    --start 1932 --ticks 4 --reaction 0x60f
python tools/physics_audit.py reaction-timing `
    extract/analysis/normal-fight-akira-punch-reaction/arcade_polls.csv `
    --start 1926 --ticks 4 --reaction 0x0a3
.\build\vf3nativefight.exe
```

#### Root position at reaction entry

The ST09 punch and kick captures both change Pai's root from the previous
pose's origin to attachment 10 on the reaction tick. `0x0c0ad284` and
`0x0c0ad28c` copy X/Z from actor `+0x430/+0x438` to `+0x10/+0x18`.
The first writes match the attachment from the corresponding damage
checkpoint bit for bit.

| Counter | Reaction TA | Root X/Z before reaction | Attachment X/Z installed | Root X/Z at next poll |
| --- | ---: | --- | --- | --- |
| Punch | 836 | `(0.6656005, 0.6522714)` | `(0.1724698, 0.1430119)` | `(0.2348451, 0.2018662)` |
| Kick | 838 | `(0.6689519, 0.6872692)` | `(0.0758718, 0.0696249)` | `(0.0827403, 0.1072203)` |

The SDL counter path samples the defender's attachment with the collision
pose and installs its X/Z on the tick the reaction starts. The native
regression feeds both captured anchors through the contact callback and
checks that position stays put on the damage tick and reaches the anchor
on the reaction tick. Retail also changes the root later in that same
update at `0x0c0af7b0`, `0x0c0bf482`, and `0x0c074872`, with corresponding
Z writes. Those later corrections, the Y path, and the native pose's exact
world placement still need equivalent retail and SDL comparisons.

```powershell
$env:Path = 'C:\msys64\ucrt64\bin;' + $env:Path
$punch = 'extract/analysis/normal-fight-akira-punch-root-motion'
$kick = 'extract/analysis/normal-fight-akira-kick-root-motion'
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --arcade-trace --arcade-pad build/normal-fight-punch.pad `
    --reference-title --reference-ta-word 0xdeadbeef --reference-frame 840 `
    --reference-write-range 0x0c20139c 12 --timeout 55 --out $punch
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --arcade-trace --arcade-pad build/normal-fight-kick.pad `
    --reference-title --reference-ta-word 0xdeadbeef --reference-frame 842 `
    --reference-write-range 0x0c20139c 12 --timeout 55 --out $kick
foreach ($axis in 'x', 'z') {
    python tools/physics_audit.py root-writes "$punch/arcade_polls.csv" "$punch/run.log" `
        --after-poll 1929 --end 1932 --actor 1 --actor-address 0x0c20138c --axis $axis
    python tools/physics_audit.py root-writes "$kick/arcade_polls.csv" "$kick/run.log" `
        --after-poll 1935 --end 1938 --actor 1 --actor-address 0x0c20138c --axis $axis
}
python tools/state_ram.py `
    extract/analysis/normal-fight-akira-punch-reaction/reference_state.bin.0c076934 0x0c2017bc 12
python tools/state_ram.py `
    extract/analysis/normal-fight-akira-kick-damage-path/reference_state.bin.0c076934 0x0c2017bc 12
.\build\vf3nativefight.exe
```

## Drawing and displaying separate PVR banks

A cold boot of the previous SDL host drew 925,146 pixels from 186,904
TA words at field 426 with zero `STARTRENDER` writes in that field.
It consumed the TA list at VBlank and displayed the software rasterizer's
surface directly. The reference PVR checkpoint `.151` from
`extract/analysis/intro_e2e_flycast` has `FB_W_SOF1=0x200000` and
`FB_R_SOF1/2=0x600000/0x600500`. The SDK writes and displays different
banks at this point.

The SDL host now drains TA words in order and retains them across VBlank
until `STARTRENDER` consumes the list or a `TA_LIST_INIT` resets it.
The RGB565 rasterizer writes to the bank selected by `FB_W_SOF1`.
SDL presentation and PPM export read the bank selected by `FB_R_SOF1/2`.
The snapshot exporter also includes the rendered banks. This models the
opening's RGB565 layout. The rasterizer still approximates some PVR draw
operations, and the interrupt and audio clocks still need parity checks.

The corrected boot retains all 186,904 words at field 426 and draws the
756 primitives when `STARTRENDER` arrives, before the end of field 427.
The two SDL fields at the logo fade (268 and 269) still match Flycast TA
frame 24 in all 352 command bytes. The first demo intervals still have a
median of 3.45 million modeled cycles in SDL and 13.35 million SH-4 cycles
in Flycast.

A 490-field boot through SDL's dummy video and audio drivers rendered the
demo and wrote 360,522 stereo PCM frames. The PPM from the SDL host and
the independent decode of its VRAM snapshot at field 490 agree in all
304,640 pixels. The first 360,000 PCM frames agree with the previous SDL
build. The Flycast logo replay still differs from the software rasterizer
in 167 pixels.

```powershell
cmake --build build --target vf3sdl vf3pvr
.\build\vf3pvr.exe --self-test
$env:VF3_TALOG = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 490 --headless --fps 0 `
    --ta-out extract/analysis/intro_fixed_live.ta `
    --dump-pvr extract/analysis/intro_fixed_live.pvr `
    --dump-frame extract/analysis/intro_fixed_live.ppm `
    --wav-out extract/analysis/intro_fixed_live.wav `
    2> extract/analysis/intro_fixed_live.log
python tools/ta_split.py extract/analysis/intro_fixed_live.ta 268 269 `
    --sdl-field-log extract/analysis/intro_fixed_live.log `
    --out-dir extract/analysis/intro_fixed_live_frames
python tools/ta_split.py extract/analysis/vf3_intro_scanout_phase_ref/reference_ta.bin `
    24 --out-dir extract/analysis/intro_fixed_live_frames
python tools/ta_block_diff.py extract/analysis/intro_fixed_live_frames/ta_fr24.bin `
    extract/analysis/intro_fixed_live_frames/ta_field268.bin
python tools/pvr2_scanout.py extract/analysis/intro_fixed_live.pvr `
    extract/analysis/intro_fixed_live_vram.ppm
python tools/pvr2_frame_diff.py extract/analysis/intro_fixed_live.ppm `
    extract/analysis/intro_fixed_live_vram.ppm
```

## Cold boot and presentation

`vf3sdl --preview-pvr <capture>` opens the recorded scanout in an SDL
window without booting the guest. For example, use
`extract/analysis/vf3_intro_flycast_landmarks/reference_pvr.bin.85` to
inspect the fully visible logo.

### Repeat Flycast capture through the first attract fight

A cold MK-51001 boot with REIOS and neutral input reached scene 3,
sub-state 5 at TA 150. The TA 220 scanout shows Akira and the Press Start
overlay at 640×476. The AICA capture contains 619,084 stereo frames (44.1 kHz)
through TA 220. Local captures are under `extract/analysis/intro_e2e_flycast/`.

### Files used through the first 3D shots

The first-key-on capture logs both TA markers and REIOS requests on one
SH-4 clock. With `rom/track03.bin` providing the ISO9660 extent table, the
requests resolve to these files:

| Boundary | Disc reads and presentation |
| --- | --- |
| TA 21 | The 128-field logo fade begins. ST0C, Akira, Wolf, `MOTHEAD.BIN`, and `MTAKIWOL.BIN` have already been requested. |
| After TA 149 | The drive requests `BGM_VAN.BIN` at cycle 1,856,792,448. |
| Before TA 150 | The drive requests `CP_TITL.BIN` at cycle 2,026,831,296. |
| Between TA 151 and 152 | The first audible key-on is at PCM frame 451,122. |
| TA 220 | The Akira close-up and Press Start overlay are visible. The trace contains 44 drive requests through this marker, with no requests owned by `MOVIE.BIN` or either Sofdec stream. |

The early opening is rendered in 3D from the loaded stage and character
assets. This read ledger establishes the resources at the selected markers.
The shot order, camera transforms, and motion assignments remain unresolved.

```powershell
python tools/boot_reads.py extract/analysis/vf3_intro_keyon_aram_ref/run.log `
    --reference-format reios --through-ta 220 --limit 50
```

### Match loads and first active motion rows

`--reference-metadata` keeps the cold REIOS run log with TA markers and GD-ROM
requests. The reference build sends its raw TA stream to the null device. Use
the same log for both event sources so that each request can be placed after
the latest TA marker using SH-4 cycles. The TA index tracks list initialization.
Visual cuts still need scanout or camera evidence.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 5000 --timeout 255 `
    --out extract/analysis/intro_cycle_meta_b
python tools/boot_reads.py extract/analysis/intro_cycle_meta_b/run.log `
    --reference-format reios --title-timeline
```

The first cold run (`intro_cycle_meta_a`) records TA 0–3197. The second run
reaches TA 4480 in the 255-second window, short of the requested TA 5000.
Its retained log covers the sixth pair-pack request. The last column is the
load boundary and the call may complete between two TA markers.

| Characters in model loads | Motion pack | Last TA at DMA request |
|---|---|---:|
| Akira, Wolf | `MTAKIWOL.BIN` | 20 |
| Lau, Sarah | `MTLAUSAR.BIN` | 1030 |
| Aoi, Kage | `MTAIKKAG.BIN` | 1691 |
| Jacky, Shun | `MTJACSUI.BIN` | 2402 |
| Taka-Arashi, Pai | `MTRIKPAI.BIN` | 3093 |
| Lion, Jeffry | `MTJEFTOU.BIN` | 3814 |

The `CP_M_*` preloads precede each pair and the retail build manifest places
them in `SCROLL/CNVS/CPIC_MATCH_*`. Both runs agree on the first 3,198 title
markers and the first 102 DMA request parameters. At TA 3192 and 3195, both
runs read the Taka-Arashi and Jeffry canvases. Their model reads follow at TA
3805 and 3814 in the second run. Across these load requests the title stays
in scene 3, substate 5. This state therefore cannot identify individual shots.
The second run ends in that same substate without another pair-pack request.
It records neither a return to the initial pair nor a Dural model request.

The Akira and Wolf `CP_M_*` canvases decode as twiddled YUV422 at 512×512.
Each row stores luma with alternating U and V bytes. Flip the decoded atlas
vertically for offline inspection. Akira's page contains his portrait and
the `FIRST MATCH`, `NEXT`, `FINAL`, and `VS` labels. The file loads alone
do not establish when those cells reach the screen.

```powershell
python tools/hud_atlas.py extract/gamedata/CP_M_AKI.BIN `
    extract/analysis/intro_video_replay/inspect_CP_M_AKI_twiddled.png --format yuv422 --flip-y
```

### Portrait submissions between the first two pairings

The cold retail trace reads `CP_M_LAU.BIN` and `CP_M_SAR.BIN` at TA 248 and
254. Their complete 512 KiB pages match VRAM64 at `0x371800` and `0x772c80`
in the TA 265, 320, and 480 snapshots. The title is still showing the first
3D pair in the scanouts at TA 265 and 320.

In the `intro_e2e_flycast` TA stream, the first textured sprite submissions
to those addresses occur much later. These numbers identify the starting
TA markers, rather than the following marker used by `ta_split.py` when
exporting the same packet range.

| Page | TCW | First and last submitting marker | Submission counts per marker |
|---|---|---|---|
| Lau | `0x1806e300` | 993–1025 | 240 through 1007, then 1 through 1025 |
| Sarah | `0x180ee590` | 1021–1046 | 1 through 5 on 1021–1025, 1 on 1026–1031, then 240 through 1046 |

The TCWs select twiddled YUV422 and the TSP size bits select 512×512.
In a second cold capture, marker 993 changes the count of `0xa0000009`
headers at `PC=0x0c03fa88`, `PR=0x0c03f9ea`, from 3 to 243. This is the
sprite submission path already mirrored by `vf3_sprite_quad_entry` in
`src/fight/sprite_readable.c`. The original scanout at TA 1005 shows Lau
over the wall scene with horizontal strips. TA 1028 shows Sarah's portrait
over Lau's page, and TA 1049 shows the next 3D pair with the portrait
transition still visible at the edges.

The native host embeds the generated sprite track in `vf3port.exe` when
the capture below is available at build time. Builds without the capture
can use `<archive>.title-sprites` next to their chosen VFA. It draws the
captured rectangles in submission order over the 3D scene, then submits
the prompt and the two bottom-corner sprites. `tools/title_sprites.py`
matches the 512×512 pages against VRAM by their complete byte contents and
exports the texture names, positions and UVs. The sidecar holds sprite
commands only. The pixels are decoded from the asset archive's YUV422 pages
at runtime. Both seek and live playback index commands at `field / 3` from
TA 149, the same update clock used by the native pair tracks. At 60 fields
per second the first strip arrives 42.2 seconds after the 3D opening begins.
Rectangles outside the 640×480 title aperture are clipped and the title's
side margins stay black. Live playback uses the strip for the current field.
If rendering falls behind, the simulation catches up before the next draw.

The filtered cold capture covers TA 149 through 4584, all six 3D pairings.
It contains 36,147 portrait submissions. Akira and Wolf open the sequence
as 3D actors. The first photograph is Lau's, at the transition to the
second 3D pair. Across the captured opening the only submitted portrait
pages are:

| Pages, in submission order | First and last submitting markers |
|---|---|
| Lau, Sarah | 993–1046 |
| Kage, Aoi | 1664–1707 |
| Shun, Jacky | 2366–2418 |
| Taka-Arashi (`CP_M_RIK.BIN`), Pai | 3066–3109 |
| Lion (`CP_M_TOU.BIN`), Jeffry | 3787–3830 |

The capture filter in `tools/refemu/vf3dump.c` retains the TA markers and
the three blocks of each YUV sprite. Install that observer source in the
local reference Flycast build and rebuild it before capturing. With the
following local capture present, CMake generates the sprite commands when
building `vf3port` and retains the binary track for inspection.

```powershell
$ref = 'tools/emu/flycast-ref-build/flycast.exe'
$out = 'extract/analysis/intro_portraits_ref'
python tools/flycast_capture.py --emulator $ref --hle-bios --reference-frame 4590 `
    --pvr-checkpoint 265 --pvr-checkpoint 1150 --pvr-checkpoint 1810 `
    --pvr-checkpoint 2525 --pvr-checkpoint 3220 --reference-title `
    --reference-ta-yuv-only --timeout 400 --out $out
cmake -S . -B build
cmake --build build --target vf3port
.\build\vf3port.exe --title-field 2628 --capture build/portrait-ta1025.png
.\build\vf3port.exe --title --frames 2700 --camera-trace build/portrait-playback.csv
$shown = (Import-Csv build/portrait-playback.csv | ForEach-Object {
    149 + [math]::Floor([long]$_.tick / 3)
})
$missing = 993..1046 | Where-Object { $_ -notin $shown }
if ($missing) { throw "Skipped portrait submissions $missing" }
```

The PVR scanout timestamps follow display completion. For instance, the
interior of reference scanout 1005 matches the strip geometry submitted at
TA 1002. In a 640×480 resample of the native image, the mean absolute RGB
error is 2.55 across 850 samples in the portrait's solid center. Comparing
reference scanout 1028 to the native submission at TA 1025 gives 4.45 across
5,500 samples inside the Sarah panel. SDL and PVR filtering, pixel rounding,
and the 3D background can still differ.

```powershell
python tools/pvr2_scanout.py extract/analysis/vf3_intro_flycast_landmarks/reference_pvr.bin.265 `
    --locate-texture extract/gamedata/CP_M_LAU.BIN `
    --locate-texture extract/gamedata/CP_M_SAR.BIN
python tools/ta_split.py extract/analysis/intro_e2e_flycast/reference_ta.bin --sprite-texture 0x1806e300
python tools/ta_split.py extract/analysis/intro_e2e_flycast/reference_ta.bin --sprite-texture 0x180ee590
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 1049 --pvr-checkpoint 1005 --pvr-checkpoint 1028 `
    --reference-title --reference-ta-sprites --reference-ta-word 0xa0000009 `
    --timeout 95 --out extract/analysis/intro_portrait_draw_v2
python tools/pvr2_scanout.py extract/analysis/intro_portrait_draw_v2/reference_pvr.bin.1028 `
    extract/analysis/intro_portrait_draw_v2/scanout1028.ppm --png
```

### First 3D actor motions

The checkpoint `intro_substate5_pair/reference_state.bin.0c097042` records
the active actors at the entrance to the first 3D sequence. Both motion IDs
resolve to complete three-offset rows in the GD-ROM's `MTAKIWOL.BIN`.

| Actor slot | Pointer | Motion ID | Cycle field | Row offsets |
|---:|---|---|---:|---|
| 0 | `0x0c1fefe4` | `0x41a` | 60 | `0x09d724`, `0x09d740`, `0x09d750` |
| 1 | `0x0c20138c` | `0x5c8` | 48 | `0x0dadd0`, `0x0dadf2`, `0x0dae0c` |

```powershell
python tools/mt_motion_find.py `
    --title-state extract/analysis/intro_substate5_pair/reference_state.bin.0c097042 `
    --assets extract/gamedata/MTAKIWOL.BIN
```

The checkpoint in `vf3_intro_attract_irq_ref/reference_state.bin.0c063d8a`
returns the same IDs and cycle fields. The matrix at `0x0c2a5f60` is identity
at `0c097042` and has a nonidentity basis and translation at `0c063d8a`.
This gives a camera probe for the first 3D render. Per-shot camera, pose
changes, and subsequent motion assignments remain open.

### Return from the idle fight

The GD-ROM survey `intro_cycle_meta_jit` matches all 114 request tuples of
`intro_cycle_meta_b` through `MTJEFTOU.BIN` and continues through the next
opening. The recompiler run emits GD-ROM events without title TA markers.
Its SH-4 cycle counts differ from the interpreter capture and serve as
ordering evidence within that run.

| Request (zero-based) | Resource | Evidence |
|---:|---|---|
| 114 | `CP_ADV_E.BIN` | Canvas read after the sixth opening pair |
| 116–133 | `ST01.CLI`, stage assets, `ROB_LA2.POL`, `ROB_WOL.POL`, `MTLAUWOL.BIN` | Arena and pairing assets for the idle fight |
| 134–135 | `CP_LOGO.BIN` | Two logo requests, separated by 6,839,630,336 SH-4 cycles |
| 153–154 | `MTAKIWOL.BIN`, `CP_TITL.BIN` | Opening resources reload after the second logo request |
| 168, 182 | `MTLAUSAR.BIN`, `MTAIKKAG.BIN` | Same next two pair packs as the first pass |

Requests 44–73 and 155–184 match in FAD, length and destination. There
are no reads of the Sofdec streams or Dural's models across this trace.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-dynarec --timeout 145 `
    --out extract/analysis/intro_cycle_gd_survey
python tools/boot_reads.py extract/analysis/intro_cycle_gd_survey/run.log `
    --reference-format reios --limit 200
```

The saved checkpoints in `st01_oracle_view_v1` independently distinguish
the six ST0C pairs in substate 5, the intervening substate 7 on ST0C, and
the ST01 bout in substate 10. Identification of the active pack compares all
35,520 bytes of its offset table in RAM with the corresponding disc file.
The actor columns are sampled motion IDs in slot order.

| Save slot | Substate | Stage | Active pairing pack | Motion IDs |
|---:|---:|---|---|---|
| 5 | 5 | `ST0C` | `MTAKIWOL.BIN` | `0x840`, `0x4cc` |
| 10 | 5 | `ST0C` | `MTLAUSAR.BIN` | `0x956`, `0x14d` |
| 12 | 5 | `ST0C` | `MTAIKKAG.BIN` | `0x60f`, `0x605` |
| 15 | 5 | `ST0C` | `MTJACSUI.BIN` | `0x60f`, `0x544` |
| 18 | 5 | `ST0C` | `MTRIKPAI.BIN` | `0x36f`, `0x7d1` |
| 22 | 5 | `ST0C` | `MTJEFTOU.BIN` | `0x40c`, `0x955` |
| 24–25 | 7 | `ST0C` | `MTJEFTOU.BIN` | `0x40c`, `0x955` |
| 26 | 10 | `ST01` | `MTLAUWOL.BIN` | `0x6be`, `0x5c8` |

```powershell
python tools/mt_motion_find.py --title-state extract/analysis/st01_oracle_view_v1/data/vf3_26.state `
    --title-image extract/exe/1ST_READ.unsc.bin
```

### Measured camera changes in the first pairing

The `intro_view_first` capture keeps the interpreter's stores to the 64-byte
view matrix at `0x0c2a5f60`. At return PC `0x0c0a71c6`, each captured TA
index has two full matrix copies. At TA 149–177 the second copy matches the
3D matrix from `vf3_intro_attract_irq_ref/reference_state.bin.0c063d8a`
word for word. Its rotational basis remains orthonormal through TA 857,
with maximum unit-length or row-dot error of `3.14e-7`.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 420 `
    --reference-write-range 0x0c2a5f60 64 --timeout 38 `
    --out extract/analysis/intro_view_first
python tools/title_view_trace.py extract/analysis/intro_view_first/run.log --last-ta 420
```

| First TA with changed view | Relative rotation | Matrix translation delta |
|---:|---:|---:|
| 178 | 28.834° | 44.221 |
| 198 | 77.222° | 8.065 |
| 218 | 79.894° | 3.248 |
| 242 | 65.052° | 4.084 |
| 320 | 89.857° | 3.801 |
| 384 | 115.890° | 6.217 |

The table lists jumps of at least 15 degrees or 3 matrix translation units
through TA 420. These are matrix events. The close-up visible in the TA 220
scanout follows the rotation at TA 218. The same filter also detects two
consecutive steps during a fast turn at TA 657 and 658, so crossing a threshold
alone cannot establish a visual cut. The matrix translation column is the
distance between translation components, which can change when the basis
rotates. It does not measure the camera's travel through world space.

### Motion writes during Akira and Wolf's opening segment

Separate narrow traces of the two actors' motion fields (`actor+0x3c`)
have the same TA indices and SH-4 cycles as the view trace from TA 0 through
742. The two actors make 21 and 22 assignments in that interval, respectively.
Each actor uses 17 distinct IDs. All recorded IDs resolve to complete rows in
`MTAKIWOL.BIN`.

Both initial motions are assigned at TA 20 and assigned again at TA 149.
The first subsequent changes are the second actor's `0x7d0`, `0x754`, and
`0x4cc` at TA 242–244 and the first actor's `0x27` at TA 247. At TA 285,
both fields change (`0x0d`, `0x0e`). The store trace records the motion IDs and
their callers. It does not resolve the playback cursor, blending, pose, or
meaning of a repeated assignment.

The native opening now installs Wolf's paired `0x0e` clip when it reads
Akira's authored `0x0c00000d` command at TA 285. It also installs the
first-pair reactions recorded outside Wolf's authored cue list, at TA 284,
371, 417, 438, 449 and 511. The assignments at TA 438 and 449 both start
`0x60f` at frame 1. These observed events are scoped to the first pairing.

At TA 427, the reference is 11 frames into Wolf's `0x1a3` reaction.
The draw-entry capture has actor flag `0x20000000` set. The seven-point pass
subtracts the clip's first point in this mode, so the pelvis must coincide
with the recorded actor origin. With the flag wired, the SDL pelvis moves
from `(-0.116672, 10.617755, -1.802070)` to
`(-0.834840, 9.819771, -1.267195)`, matching the reference XYZ at this
checkpoint. The captured yaw track supplies `0xf738` for Wolf and
`0x7607` for Akira at TA 427, matching both words in the draw-entry
snapshot. Akira's pelvis now also matches that snapshot within a maximum
coordinate error of `9.54e-7` world units. These checks cover the two
headings and the pelvis positions at that draw, with separate validation
needed for the remaining attachment rows.

The next checked reaction at TA 445 uses Wolf's `0x60f`, frame 8, with
the same actor flag. Using the actor origin lowers the rendered pelvis
from Y `10.947405` to `9.730490`, matching the reference. Both actors'
animation IDs, frame counts and yaw words match at TA 427 and TA 445.

```powershell
$env:VF3_TITLE_POSE_TRACE = '1'
.\build\vf3port.exe --title-field 834 --capture build/intro-wolf-reaction-834.png
.\build\vf3port.exe --title-field 888 --capture build/intro-yaw-888.png
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 435 --reference-state-ta 427 `
    --reference-state-pc 0x0c06d138 --timeout 40 --out extract/analysis/intro_wolf_pose_427
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 455 --reference-state-ta 445 `
    --reference-state-pc 0x0c06d138 --timeout 35 --out extract/analysis/intro_wolf_pose_445
```

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 530 `
    --reference-write-range 0x0c1ff020 2 --timeout 33 `
    --out extract/analysis/intro_actor0_motion_trace
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 530 `
    --reference-write-range 0x0c2013c8 2 --timeout 35 `
    --out extract/analysis/intro_actor1_motion_trace
foreach ($actor in 0,1) {
    python tools/mt_motion_find.py `
        --title-motion-log "extract/analysis/intro_actor${actor}_motion_trace/run.log" `
        --last-ta 742 --assets extract/gamedata/MTAKIWOL.BIN
}
```

### Wolf's counterattack and throw

The first pair's captured SDL playback now drives both actors from TA 149
through TA 1029. At TA 617, Akira switches to reaction `0x0760` while Wolf
is in `0x05a9`. The TA 770 writes from `0x0c0ac938` and `0x0c0acb28`
install Wolf's `0x0b1c` and Akira's `0x0b1d` on the same update. At
TA 778 the two clips are on frame 9. Before this change the SDL path gave
Akira `0x0045` on frame 43 at that checkpoint, placing his pelvis more
than one world unit away from the reference.

The local `VF3TRVL4` sidecar appends a pose track after the V3 yaw block.
Each actor record holds the actor flags, MT ID and frame, 63 postprocessed
channels, 15 aim offsets at `+0x208c`, three correction halfwords
(`+0x22e4`, `+0x22e8`, `+0x22ea`) and 25 turns per hand. The renderer uses
the existing C pose solver with the recorded origin and yaw. The hands
use the angles written during the draw. The entry checkpoint precedes
that hand update and still has the last draw's angles. The sidecar
captures the outcomes of the retail scene's contact logic. Live Arcade
collision still runs through the playable fight model.

The aligned write captures were checked against separate retail draw-entry
states at TA 427, 445, 620 and 778. On the same four SDL draws, both actors'
motion, frame and yaw were identical to the reference. The largest error
on any measured axis across origins, hips and both wrists was below
`0.000002` world units. In TA 620 the aim inputs reduced the largest wrist
error from about `0.03192` to under `0.000002`.

```powershell
$bases = 0x0c1fefe4, 0x0c20138c
$ranges = @{ pose = @(0, 0x50); channels = @(0x1d04, 252); aim = @(0x208c, 0x260) }
foreach ($track in $ranges.Keys) {
    $offset, $length = $ranges[$track]
    foreach ($actor in 0, 1) {
        python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
            --hle-bios --reference-metadata --reference-frame 1032 `
            --reference-write-range ($bases[$actor] + $offset) $length --timeout 74 `
            --out "extract/analysis/intro_first_pair_${track}_actor$actor"
    }
}
foreach ($ta in 620, 778) {
    python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
        --hle-bios --reference-metadata --reference-frame ($ta + 8) --reference-state-ta $ta `
        --reference-state-pc 0x0c06d138 --timeout 66 --out "extract/analysis/intro_wolf_attack_$ta"
}
cmake --build build --target vf3port
$env:SDL_VIDEODRIVER = 'dummy'
$env:SDL_AUDIODRIVER = 'dummy'
$env:VF3_TITLE_POSE_TRACE = '1'
foreach ($ta in 620, 778) {
    build/vf3port.exe --title-field (($ta - 149) * 3) --capture "build/intro-wolf-$ta-after.png" `
        2> "build/intro-wolf-$ta-after.log"
}
python tools/physics_audit.py intro-check `
    --checkpoint 620 extract/analysis/intro_wolf_attack_620/reference_state.bin build/intro-wolf-620-after.log `
    --checkpoint 778 extract/analysis/intro_wolf_attack_778/reference_state.bin build/intro-wolf-778-after.log
```

### Body reactions across all six pairings

At TA 1193, nine updates into Lau's `0x05de`, the retail scene uses
`0x060f` frame 9 for Sarah. The SDL preview was still playing `0x01b8`
frame 45 and placed her pelvis 1.010393 world units too high. That error
persisted even with the original actor origin because the `0x060f` reaction
uses that origin as the pelvis itself.

The cold capture records both actors at the next TA boundary after each
draw. Its 4,436 updates cover TA 149 through TA 4584. The exporter checks
the SH-4 cycle at every boundary, all twelve position tracks and the
overlapping headings against independent traces. All 1,762 Akira and Wolf
pose records also match the earlier write traces byte for byte. `VF3TRVL5`
includes pose records for each captured pair. `VF3TRVL6` also stores the
support flags at `+0x48`, basis turns at `+0x22bc` and `+0x22be`, and the
heading and pitch produced by the facing pass at `+0x1fd4` and `+0x1fd8`.

The native solver uses the retail per-kind facing and basis tables at
`0x0c10dad0` and `0x0c10daea`. The second supplies the lower-body rotations
for Sarah, Kage and Pai. The support flags let `seven_pass` determine when
to apply the per-kind height correction, `0.055` world units for Aoi.
The replay then uses the settled facing angles in the existing matrix pass.
The opening uses the recorded results of each contact. The live Arcade
contact and juggle model still needs separate differential verification.

The seven independent savestates below cover all twelve actors. The
motion IDs, clip frames and headings match at every checkpoint. Across
all 18 matrices per actor, the largest translation error is `3.82e-6`
world units and the largest rotation coefficient error is `1.82e-5`.

```powershell
Copy-Item tools/refemu/vf3dump.c tools/emu/flycast/core/hw/sh4/vf3dump.cpp
cmake --build tools/emu/flycast-ref-build --target flycast
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 4590 --reference-title-poses `
    --timeout 350 --out extract/analysis/intro_all_body_poses
cmake -S . -B build
cmake --build build --target vf3port vf3titledata vf3nativemotionpose
$env:SDL_VIDEODRIVER = 'dummy'
$env:SDL_AUDIODRIVER = 'dummy'
$env:VF3_TITLE_POSE_TRACE = '1'
$audit = @('tools/physics_audit.py', 'intro-check', '--joints', '--epsilon', '0.0001')
$states = [ordered]@{ '250'=5; '1193'=9; '1462'=10; '1856'=12; '2521'=15; '3168'=18; '4104'=22 }
foreach ($entry in $states.GetEnumerator()) {
    $ta = [int]$entry.Key
    $log = "build/intro-pose-$ta.log"
    .\build\vf3port.exe --title-field (($ta - 149) * 3) --capture build/intro-pose.png 2> $log
    $audit += @('--savestate', $ta, "extract/analysis/st01_oracle_view_v1/data/vf3_$($entry.Value).state", $log)
}
python @audit
```

### Disc-backed actor command records

The opening's actor motion changes include commands authored in the disc's
`1ST_READ.BIN`. The interpreter checkpoint at `0x0c0aa4c0`, after TA 242,
shows Wolf's motion command `0x7d0` both at actor `+0x38` and in the stack
argument copied by the caller. The original `MOV.L` at `0x0c06704e` places
the current command in actor `+0x30`. That word then reaches `+0x38` through
the `0x0c0aa190` store and is dispatched to the motion setter. The memory
write hook prints the already advanced PC, so those stores appear in the log
as `0x0c067050` and `0x0c0aa192`, respectively.

The actor cursor at `+0x2020` points to the third word of the current
12-byte record. When the countdown at `+0x2030` expires, `0x0c067020` reads
the next command and two following words. The middle word's low half is
written back into the countdown. Keep the third word raw pending evidence
for its use, especially when the command contains flags. At TA 242 the
three adjacent executable records at `0x0c1147dc`, `0x0c1147e8` and
`0x0c1147f4` contain command IDs `0x7d0`, `0x754` and `0x4cc`. Their delay
words are `1`, `1` and `40`. RAM and the executable agree byte for byte.
The actors' motion logs show the three corresponding writes at TA 242,
243 and 244.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 275 --reference-state-ta 242 `
    --reference-state-pc 0x0c0aa4c0 --reference-write-range 0x0c31fa14 4 --timeout 21 `
    --out extract/analysis/intro_motion_command_writer
python tools/title_command_records.py extract/analysis/intro_motion_command_writer/reference_state.bin
```

The same record check matches both actor cursors against the executable in
all six opening pair samples (`st01_oracle_view_v1` slots 5, 10, 12, 15, 18
and 22). In the substate-10 fight (slot 26), the old cursors still reference
executable data, while the active motion IDs are `0x6be` and `0x5c8` and the
current sampled command words are zero. The live idle-fight action source
requires separate evidence. This probe also leaves the camera command
source and stream boundaries open.

### Disc-backed camera records

The draw callback at `0x0c06d138` selects camera mode 20 immediately before
and after the TA 178 cut. This mode returns without changing the camera
record. The upstream title task `0x0c068636` supplies its data. The camera
pointer at `0x0c29bba4` is `0x0c21b4b8` in both checkpoints. Its field
`+0x938` addresses a 28-byte record in the loaded `1ST_READ.BIN` image. Each
row contains three eye coordinates, three target coordinates, a 16-bit time,
a mode byte and a final byte retained raw. When the current time reaches
the timestamp in the next row, the reader advances by 28 bytes.

At TA 177 the cursor reads `0x0c113ac8`. At TA 178 it reads `0x0c113ae4`.
The live eye and target coordinates match each row exactly. The eye moves
from `(-23.184, 16.918, -45.410)` to `(0.763, 11.644, -7.065)`, a jump of
45.515 world units. The direct position stores for the first seven records
match the retail image bit for bit:

| TA | Camera record | Record time |
|---:|---|---:|
| 149 | `0x0c113ac8` | 1 |
| 178 | `0x0c113ae4` | 30 |
| 198 | `0x0c113b00` | 50 |
| 218 | `0x0c113b1c` | 70 |
| 242 | `0x0c113b38` | 94 |
| 320 | `0x0c113b54` | 172 |
| 384 | `0x0c113b70` | 236 |

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 189 --reference-state-ta 177 `
    --reference-state-pc 0x0c06d138 --reference-state-pc 0x0c06d16a --timeout 26 `
    --out extract/analysis/intro_camera_before_cut
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 390 `
    --reference-write-range 0x0c21b4c8 16 --timeout 24 `
    --out extract/analysis/intro_camera_record_writes
python tools/title_command_records.py extract/analysis/intro_camera_before_cut/reference_state.bin.0c06d13a `
    --camera --records 7 --camera-writes extract/analysis/intro_camera_record_writes/run.log
```

The camera records addressed by all six opening pair samples and the ST01
sample (`st01_oracle_view_v1` slots 5, 10, 12, 15, 18, 22 and 26) also match
the disc image. The ST01 camera points to `0x0c1145b8` in slot 26. Samples
with mode 2 have live coordinates that differ from the active record and
the executable routes them through a distinct interpolation path. The initial
direct stores establish mode 0. Full timing, the interpolation modes and
the active camera stream boundaries still require validation.

### Pair index and native record readers

The title descriptor table starts at `0x0c115b7c` and holds six 28-byte
records. The first byte at `0x0c115c24` is `0xff`, the list terminator read
by `0x0c066e38`. The current descriptor sits one record before the pointer
at camera `+0x9a0`. Across the six substate-5 samples, the descriptor in RAM
matches the disc image and both actor cursors and the camera cursor advance
by whole record strides from their respective stored addresses.

| Save slot | Descriptor | Actor 0 commands | Actor 1 commands | Camera records |
|---:|---|---|---|---|
| 5 | `0x0c115b7c` | `0x0c1146e8` | `0x0c1147c0` | `0x0c113ac8` |
| 10 | `0x0c115b98` | `0x0c1148b0` | `0x0c1149d0` | `0x0c113d30` |
| 12 | `0x0c115bb4` | `0x0c114a90` | `0x0c114b38` | `0x0c113ed4` |
| 15 | `0x0c115bd0` | `0x0c114c34` | `0x0c114d30` | `0x0c1140e8` |
| 18 | `0x0c115bec` | `0x0c114e44` | `0x0c114f1c` | `0x0c114254` |
| 22 | `0x0c115c08` | `0x0c114fe8` | `0x0c1150cc` | `0x0c114468` |

`src/media/title_records.c` decodes these descriptors and the actor and
camera records from bounded data spans. `vf3titledata` verifies all six
descriptor pointers and the terminator, Wolf's three observed commands,
Akira's flagged command, the camera coordinates across the TA 178 cut,
and rejection of truncated and invalid offsets. The verification executable
opens the local image offline. The decoder has no executable loader. The
SDL opening still stops at the existing logo and title preview.

```powershell
foreach ($slot in 5,10,12,15,18,22) {
    python tools/title_command_records.py "extract/analysis/st01_oracle_view_v1/data/vf3_$slot.state" `
        --savestate --pair
}
cmake --build build --target vf3titledata vf3port
.\build\vf3titledata.exe extract/exe/1ST_READ.unsc.bin
```

### Title data in the native asset archive

The normal asset build now recognizes the verified MK-51001 V1.002 image
in the extracted directory and adds `TITLE_RECORDS.BIN` to `vf3_assets.vfa`.
The 6,384-byte entry carries only the confirmed record sections. The image
and firmware remain excluded from the archive. Asset builds from other
revisions keep working and omit this entry.

| Source range | Contents |
|---|---|
| `0x0c113ac8` through `0x0c1146eb` | 111 camera records of 28 bytes |
| `0x0c1146ec` through `0x0c1152f7` | 257 actor command records of 12 bytes |
| `0x0c115b7c` through `0x0c115c23` | Six pair descriptors of 28 bytes |

The entry begins with eight bytes `VF3TITLE`, then four little-endian
32-bit words for the camera source origin and the three section counts.
The sections follow in table order with their original bytes. The C reader
returns bounded spans and translates each pair's source addresses to offsets
into those spans. Actor command cursors refer to the preceding word, so
the first usable command is at cursor plus four. The upper halfword of each
descriptor gives its duration in title fields.

```powershell
cmake --build build --target vf3port vf3titledata vf3assetcheck
.\build\vf3titledata.exe extract/exe/1ST_READ.unsc.bin build/vf3_assets.vfa
.\build\vf3assetcheck.exe build/vf3_assets.vfa
```

The regression checks open the generated archive, decode the first pair's
camera and actor commands and reject a cut-off archive entry and a descriptor
with an invalid address. The SDL opening still uses its existing preview.

`vf3_title_data_actor_at()` resolves the active raw command row and its
start time by accumulating each actor's delays within the current pair.
The test walks every field for both actors through the six durations
(880, 660, 710, 690, 720 and 770 fields), checks the exclusive end, and
compares eight first-pair cue boundaries against the observed command writes.
This covers the authored rows. Actor-state dispatch can publish a different
motion from the raw command, including when the authored command is zero.

### Native camera sampling and projection

The camera sampler consumes the authored position records from the asset
archive. Mode 0 holds the eye and target until the next time. Mode 2
interpolates both with a cubic Hermite segment. Its start tangent is zero
after a mode-0 row, and its end tangent is zero when the next row uses
mode 0. The target tangents use different endpoint differences than the eye
tangents. The checkpoint's elapsed counter has already been incremented
after the evaluation, so the sampled time is the counter value minus one.
The archive's original camera rows use modes 0 and 2.

`vf3titledata` samples the ST0C cameras from save slots 10, 12, 15, 18 and
22. The largest absolute difference across all six coordinates per sample
is `9.54e-7` world units. Its mode-0 boundary check verifies that the first
position holds through time 29 and changes at time 30. The sampled ST01
position in slot 26 differs from the authored track evaluation, leaving
the idle fight's active camera behavior unresolved.

`vf3_title_data_camera_at()` keeps each requested field inside its pair and
rejects fields before its first camera key. The test samples every active
field for all six pairs, including the end of the last track. The first
keys are at fields 1, 15, 0, 1, 10 and 14. The tests exercise the authored
cameras while the preceding view state and the idle fight camera still
need their own validation.

The SDL stage renderer can now construct a view from a supplied eye,
target, and lens. The `vf3nativeviewtest --title-camera` check reads the
first seven rows from the native archive and matches the seven reference
pitch and yaw words. The largest matrix element difference across the views
immediately before and after the first cut is `2.36e-6`. The test covers
the view matrix. The complete title composition still needs verification.

```powershell
cmake --build build --target vf3titledata vf3nativeviewtest vf3port
.\build\vf3titledata.exe extract/exe/1ST_READ.unsc.bin build/vf3_assets.vfa
.\build\vf3nativeviewtest.exe --title-camera
```

### Native MT sampling in the opening

At the sampler return, before the channel postprocessor, the active MT ID
and cycle are in the actor that `r14` points to and `r12` holds the Q8 phase.
The PC checkpoint stores the fetch PC, two bytes ahead of the instruction.
`mt_capture_eval_compare.py --raw-title-checkpoint` compares the C evaluator's
63 float32 channels directly with the actor's raw output at that boundary.

| TA marker | Actor | MT ID | Cycle | Phase | Identical float32 words | Maximum absolute error |
|---:|---|---:|---:|---:|---:|---:|
| 175 | Akira | `0x41a` | 60 | `0x1b00` | 58/63 | `3.05176e-5` |
| 243 | Akira | `0x41a` | 60 | `0x2300` | 58/63 | `6.10352e-5` |
| 243 | Wolf | `0x754` | 28 | `0x0100` | 63/63 | 0 |

Both of the active motion rows in each saved checkpoint for the six opening
pairs and the ST01 idle fight also load and sample at frame 1 through
the C evaluator. Their captured MT tables identify all seven source packs.
This checks asset lookup and stream decoding across the roster. Retail
channel equality was measured at the three raw checkpoints above. It
precedes joint transforms, model rendering and stage placement.

The sampler now follows the operation order at `0x8c09d762..0x8c09d7f0`,
including the fused multiply-adds and the captured `FPSCR.RM = 1`
rounding mode. The figures in the table above are the baseline before this
arithmetic change. The C sampler now matches all 63 float32 words in 22
comparisons covering both actor slots in all six opening pairs and in the
idle fight. The checkpoint tool identifies the pairing pack from the
resident MT table. The low 12 bits of the MT descriptor also match every
observed cycle, following the installer at `0x8c0ad422..0x8c0ad440`.

```powershell
foreach ($slot in 5,10,12,15,18,22,26) {
    $capture = "extract/analysis/title_mt_checkpoint_$slot"
    python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
        --state "extract/analysis/st01_oracle_view_v1/data/vf3_$slot.state" `
        --reference-frame 4 --reference-state-ta 1 --reference-state-pc 0x0c09ee62 `
        --reference-state-pc 0x0c09ef8a --timeout 12 --out $capture
    foreach ($state in Get-ChildItem -LiteralPath $capture -Filter 'reference_state.bin.*') {
        python tools/mt_capture_eval_compare.py $state.FullName --raw-title-checkpoint `
            --detect-assets extract/gamedata --vfa build/vf3_assets.vfa `
            --abs-tolerance 0 --rel-tolerance 0 --verify-source-cycle
    }
}
foreach ($slot in 5,10,15,18) {
    $capture = "extract/analysis/title_mt_active_$slot"
    python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
        --state "extract/analysis/st01_oracle_view_v1/data/vf3_$slot.state" `
        --reference-frame 2 --reference-state-ta 1 `
        --reference-state-pc-series 0x0c09ef8a:1:0 --timeout 12 --out $capture
    $returns = Get-ChildItem -LiteralPath $capture -Filter 'reference_state.bin.*' |
        Sort-Object Name | Select-Object -First 2
    foreach ($state in $returns) {
        python tools/mt_capture_eval_compare.py $state.FullName --raw-title-checkpoint `
            --detect-assets extract/gamedata --vfa build/vf3_assets.vfa `
            --abs-tolerance 0 --rel-tolerance 0 --verify-source-cycle
    }
}
```

```powershell
cmake --build build --target vf3titledata vf3mtmotiondump
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 190 --reference-state-ta 175 `
    --reference-state-pc 0x0c09ef8a --timeout 20 --out extract/analysis/intro_raw_motion_pose
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 254 --reference-state-ta 243 `
    --reference-state-pc 0x0c09ee62 --reference-state-pc 0x0c09ef8a --timeout 25 `
    --out extract/analysis/intro_raw_motion_pose_after_cue
python tools/mt_capture_eval_compare.py extract/analysis/intro_raw_motion_pose/reference_state.bin `
    --raw-title-checkpoint --asset MTAKIWOL.BIN --vfa build/vf3_assets.vfa --rel-tolerance 0
foreach ($pc in '0c09ee64','0c09ef8c') {
    python tools/mt_capture_eval_compare.py "extract/analysis/intro_raw_motion_pose_after_cue/reference_state.bin.$pc" `
        --raw-title-checkpoint --asset MTAKIWOL.BIN --vfa build/vf3_assets.vfa --rel-tolerance 0
}
foreach ($slot in 5,10,12,15,18,22,26) {
    python tools/mt_motion_find.py --title-state "extract/analysis/st01_oracle_view_v1/data/vf3_$slot.state" `
        --title-image extract/exe/1ST_READ.unsc.bin --assets extract/gamedata --native-vfa build/vf3_assets.vfa
}
```

### Indexed fighter bodies across the opening

The C POL reader walks the 13 indexed body nodes rooted at slot zero. Each
arm restores the vertex queue saved after the upper body. The second leg
restores the queue saved after the pelvis. A signed index can refer back to
a vertex registered under an earlier attachment. The native Wolf loader
now uses this reader for its offsets and queue operations.

The seven checkpoints contain 14 costume packages with distinct body
assets. All 182 native node offsets match the live addresses after applying
the file's relocation base. The command comparison verifies all 5,455
source vertex records and the index records for 6,369 strip triangles. The
native mesh decoder reads all 14 of those packages. Jacky's tagged
slot 42 contains four vertices whose normal triples are SH-4 default NaNs
(`0x7fbfffff`). The reader represents those undefined normals as zero vectors
while preserving their positions and UVs.

Kage's `ROB_KA2.POL` uses command `0x13` on rows 11, 12, 13, 15 and 16.
Its 116 strips contain 466 triangles with one signed halfword per corner.
The writer at `0x8c056ee0` reads packed UV16 from the separate buffer that
`0x8c057060` fills. For each normal, it applies the basis of the current
model-view matrix, adds the draw scale to X and Y, multiplies by `0.5/scale`,
and keeps the high halfword of each float. The row-11 checkpoint's matrix
matches the captured scene matrix times Kage's attachment 11 matrix within
`1.17e-7`. The native UV test matches all 75 packed words bit for bit. The
SDL attachment draw uses the vertex's source attachment to transform its
normal, including corner references to earlier rows. The current rigid
attachment path uses scale 1, as observed in this checkpoint.

The opening preview must compose the camera view with each source attachment
before projecting these normals. At TA 1853 the first Kage normal-UV call
uses attachment 11; the port's world-space basis differed from the captured
XF normal XY basis by up to 0.856269. `view * attachment` differs by at most
2.59e-7. The routine's 75 output UV words match the checkpoint bit for bit
when supplied the captured XF. In a 190x205 region around the pants, mean
absolute RGB errors against scanout 1856 changed from 28.98/26.91/27.01 to
26.40/24.31/23.82. Remaining differences include geometry and composition.
For 66 uniquely matched TA vertices from the same normal-UV call, the port's
world-space light predicts the retail intensity within 0.000053; this rules
out a large intensity error for those vertices but does not establish pixel
equivalence for the complete pants.

The same TA's material `0x48055e00` is texture 4 in `ROB_KA2.TEX`; its
3,072-byte VQ payload matches VRAM at `0x2af000` exactly. Across 872 matching
UV16 vertices, the projected position differs by at most 0.0006 pixels in the
640x480 aperture. An isolated replay of that TA material selects 9,925
interior pixels for a comparison with scanout 1856. The reference mean RGB is
157.83/131.19/138.14, and the port is 158.68/131.85/138.93: the difference
in red-minus-blue is 0.066 on a 0..255 scale. In the 30x30 crotch region
at x=245..274, y=260..289, the same difference is 0.478; per-channel mean
absolute errors are 5.72/4.59/5.36. These measurements show the remaining
raster differences rather than pixel-identical output. The scanout is 476
lines and is compared on the TA pixel grid without vertically stretching it.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 1856 --reference-state-ta 1853 `
    --reference-state-pc 0x0c057060 --reference-state-pc 0x0c05709e `
    --reference-draw-tas 1853 --timeout 300 --out extract/analysis/title_kage_uv_1853
$env:SDL_VIDEODRIVER = 'dummy'; $env:SDL_AUDIODRIVER = 'dummy'; $env:VF3_TITLE_POSE_TRACE = '1'
.\build\vf3port.exe --title-field 5112 --camera-trace extract/analysis/title_kage_uv_1853/port_camera.csv `
    --capture extract/analysis/title_kage_uv_1853/port.png 2> extract/analysis/title_kage_uv_1853/port_pose.log
python tools/flycast_fighter_links.py extract/analysis/title_kage_uv_1853/reference_state.bin.0c057062 `
    --normal-uv-exit extract/analysis/title_kage_uv_1853/reference_state.bin.0c0570a0
python tools/title_normal_matrix_check.py extract/analysis/title_kage_uv_1853/reference_state.bin.0c057062 `
    extract/analysis/title_kage_uv_1853/port_pose.log extract/analysis/title_kage_uv_1853/port_camera.csv `
    --actor 1 --attachment 11
python tools/title_normal_light_check.py extract/analysis/title_kage_uv_1853/reference_state.bin.0c057062 `
    extract/analysis/title_kage_uv_1853/reference_state.bin.0c0570a0 `
    extract/analysis/title_kage_uv_1853/reference_draws.txt.ta extract/analysis/title_kage_uv_1853/port_pose.log `
    --actor 1 --attachment 11 --light -0.1327 -0.005 0.9911
python tools/pvr_asset_match.py extract/analysis/title_kage_uv_1853/reference_pvr.bin.1856 `
    --pol extract/gamedata/ROB_KA2.POL --tex extract/gamedata/ROB_KA2.TEX --address 0x2af000
$env:VF3_NORMAL_UV_TRACE='1'
.\build\vf3port.exe --title-field 5112 --capture extract/analysis/title_kage_uv_1853/uv_trace.png `
    2> extract/analysis/title_kage_uv_1853/uv_trace.log
python tools/title_normal_geometry_check.py extract/analysis/title_kage_uv_1853/reference_draws.txt.ta `
    extract/analysis/title_kage_uv_1853/uv_trace.log
python tools/ta_material_frame.py extract/analysis/title_kage_uv_1853/reference_draws.txt.ta `
    1853 0x48055e00 extract/analysis/title_kage_uv_1853/pants.ta
cmake --build build --target vf3pvr
.\build\vf3pvr.exe extract/analysis/title_kage_uv_1853/pants.ta `
    extract/analysis/title_kage_uv_1853/reference_pvr.bin.1856 extract/analysis/title_kage_uv_1853/pants.ppm
python tools/title_material_compare.py extract/analysis/intro_head_frames/scan1856.png `
    extract/analysis/title_kage_uv_1853/pants.ppm extract/analysis/title_kage_uv_1853/uv_trace.png
```

The SDL software renderer loads the linked geometry and all referenced body
textures for the 14 packages. The loader handles row-major rectangles (`0x09`)
and twiddled rectangles (`0x0d`). Pai's body has a 128×64 ARGB4444 twiddled
rectangle referenced by slots 53 and 56. The loader only decodes texture
descriptors referenced by the decoded scene, leaving Lau's unused bump-map
descriptor untouched. Rigid part selection and complete SDL playback remain
outside the indexed body comparison.

```powershell
cmake --build build --target vf3nativeviewtest vf3port
$pairs = @{5=@('AKI','WO2'); 10=@('LAU','SA2'); 12=@('AIK','KA2'); 15=@('JAC','SU2');
           18=@('RIK','PA2'); 22=@('TOU','JE2'); 26=@('LA2','WOL')}
foreach ($slot in 5,10,12,15,18,22,26) {
    for ($i = 0; $i -lt 2; $i++) {
        $actor = @('0x0c1fefe4','0x0c20138c')[$i]
        $asset = "ROB_$($pairs[$slot][$i]).POL"
        python tools/flycast_fighter_links.py "extract/analysis/st01_oracle_view_v1/data/vf3_$slot.state" `
            --actor $actor --pol "extract/gamedata/$asset" --verify-native build/vf3_assets.vfa
    }
}
foreach ($name in 'AKI','WO2','LAU','SA2','AIK','KA2','JAC','SU2','RIK','PA2','TOU','JE2','LA2','WOL') {
    .\build\vf3nativeviewtest.exe --fighter-meshes "ROB_$name.POL"
}
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --state extract/analysis/st01_oracle_view_v1/data/vf3_12.state --reference-frame 3 `
    --reference-state-pc 0x0c057060 --reference-state-pc 0x0c05709e --timeout 4 `
    --out extract/analysis/intro_kage_tex_project
python tools/flycast_fighter_links.py extract/analysis/intro_kage_tex_project/reference_state.bin.0c057062 `
    --normal-uv-exit extract/analysis/intro_kage_tex_project/reference_state.bin.0c0570a0
```

### Rigid body and hand selectors

The title part queue resolves the 16 populated attachment selectors from
each of the 14 costume layouts. Thirteen layouts use body slots 50–62,
and `ROB_AIK.POL` uses slots 64–76. Attachment 1 uses head slot 3.
Attachments 14 and 17 use body slots 36 and 35, respectively. Attachments
5 and 9 have empty ordinary selectors and route through separate hand
chains at actor `+0x20c8` and `+0x217c`.

`--verify-title-parts` compares the native queue with the relocated live
slot pointers and counts the original meshes by reading each payload.
All 224 populated ordinary selectors match the captured pointers and the
payloads of all 554 queued meshes match the POL files byte for byte. The
two hand chains select slots 1–16 and 17–32 in the body POL across the
seven checkpoints. All 448 hand slot selections and their mesh payloads
match. Each hand's 100-byte geometry record also matches the retail image
at the address held by the actor.

Re-run the seven checkpoint pairs above with `--verify-title-parts
build/vf3_assets.vfa` in place of `--verify-native build/vf3_assets.vfa`.

### Head attachments: hair, hats, masks

The opening draws the scalp on attachment 1 and submits further head pieces
(braids, hats, masks, crowns, Jacky's 25 hair pieces) as separate draws.
The observer logs every call to `0x0c0a7662` from TA 150 on whose model lies
after an actor's head model. `tools/title_head_parts.py` keeps those that
resolve to a tagged slot of 17 or more in the costume's `MKAO_*.POL` and
writes `vf3_assets.vfa.title-head`. The SDL opening submits the pieces with
the captured world matrices and the current title camera. Without the local
reference track it previews the head models alone. The native hair and hat
simulation is still outside this opening playback path.

Body attachments live in the costume's `ROB_*.POL`, slots 63 and up, and
go through the same submitter. Each player's ROB file loads at a fixed
address (`0x0c350000`, `0x0c3d0800`) that can overlap the head file's window,
so the observer writes a second record with bit 31 set and the exporter keeps
only the ones that land on a tagged slot (track slot bit `0x8000`). The
opening uses them for AKI 63-65, WO2 63, SA2 63/64/66-69 and SU2 63-65.

Scanouts at TA 250, 277, 400, 1193, 1856, 2420, 3168, 3210, 4104 and 4150
show Wolf's hat (also in flight at TA 400), Kage's mask, Sarah's braid,
Pai's crown and braid, Akira's sash tails and Shun's gourd where the
Dreamcast draws them. The scanout lags the TA marker by about two updates.

### Cloth panels

The gi flaps, coat tails, skirt, apron and vest flap are not slot draws.
`0x8c072b50` walks the player's panel records, and for each one swaps the
vertex array of one or two linked-format `ROB_*.POL` nodes (node `+4` record,
record `+4`) for the simulated array, loads the panel matrix and submits them
through `0x0c0a76ec` (not `0x0c0a7662`, which is why the model log missed
them). Their polygons reach the TA from `0x0c055e3e`. The second node is the
first one's `+0x2c` successor and its strips reuse the first node's vertices.
The strips use record word `0x00100003` as well as `0x00100002`.

`--reference-title-hair` also writes `reference_title_cloth.bin` (TA, costume,
node, XF and the 24-byte position/normal vertices, read at `0x8c072ca0` and
`0x8c072caa`). `title_head_parts.py --cloth` turns it into
`vf3_assets.vfa.title-cloth`, and the SDL opening draws those nodes with the
captured vertices. Panels appear for AKI, LAU, AIK, RIK, PA2 and SU2.
The cloth simulation itself is not running: this is a replay for the opening.
Scanouts at TA 277, 1193, 1856, 2420 and 3210 show the panels where the
Dreamcast draws them (visual comparison, not a numeric audit).

To find which code emitted a polygon, `--reference-draw-tas` also writes
`reference_draws.txt.ta` (every TA block with its PC, PR and stack):

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-metadata --reference-frame 285 --timeout 120 `
    --reference-draw-tas 277 --out extract/analysis/intro_ta_geom
python tools/ta_draw_geom.py extract/analysis/intro_ta_geom/reference_draws.txt.ta 277 `
    --box 150 180 300 330
```

The same material uses texture 0 at VRAM `0x6c9080` in the captured fight.
Its TA texture word is `0x100d9210`, and all 8,192 bytes match
`MKAO_JAC.TEX`. For the scalp in the slot-14 replay, the vertex counts
and cull modes of all 46 submitted strips match the asset's 29 strip
records and 17 individual triangles. The translucent list uses the
material's bilinear filter and source-alpha blend, with the PVR region's
automatic back-to-front sort and the completed opaque depth buffer. The
independent SDL captures at TA 2418 and 2419 each submit all 25 pieces.
The maximum matrix element error measured from the trace text is below
`5e-8`.

```powershell
$ref = 'tools/emu/flycast-ref-build/flycast.exe'
python tools/flycast_capture.py --emulator $ref --hle-bios --reference-metadata `
    --reference-frame 4590 --reference-title-hair --timeout 275 `
    --out extract/analysis/intro_all_head_parts
cmake --build build --target vf3port
python tools/flycast_capture.py --emulator $ref `
    --state extract/analysis/st01_oracle_view_v1/data/vf3_14.state `
    --reference-frame 38 --reference-title --reference-state-ta 34 `
    --reference-state-pc-series 0x0c0a7662:1:0:1 --timeout 9 `
    --out extract/analysis/intro_jacky_hair_draw
$env:SDL_VIDEODRIVER = 'dummy'
$env:SDL_AUDIODRIVER = 'dummy'
$env:VF3_TITLE_POSE_TRACE = '1'
foreach ($ta in 2418,2419) {
    .\build\vf3port.exe --title-field (($ta - 149) * 3) `
        --capture "build/jacky-$ta-after.png" 2> "build/jacky-$ta-after.log"
}
python tools/title_hair_audit.py extract/analysis/intro_jacky_hair_draw `
    build/jacky-2418-after.log build/jacky-2419-after.log
```

### Articulated hand matrices

The plain C hand evaluator takes a wrist matrix, five finger origins, two
lengths per finger, and 25 signed turns. It builds one palm matrix and
three matrices per finger. Every finger starts from the same wrist.
Mirroring negates the local X and Y turns and changes the sign convention
for the Z component of the origin. The palm matrix matches the incoming
wrist on both sides. In the original draw path, the pop following the
temporary basis flip restores the incoming matrix before submission.

`--verify-hand-pose` checks all 64 matrices for Akira and Wolf at the draw
calls reached from save slot 5. It validates the selector and stack frame
at each call before comparing the XF bank. The largest matrix element
error is `2.86102e-6`. The verifier supplies the captured wrist and angle
inputs to the native evaluator. SDL playback still needs those inputs to
be produced for each field of the opening.

```powershell
cmake --build build --target vf3nativeviewtest vf3port
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --state extract/analysis/st01_oracle_view_v1/data/vf3_5.state --reference-frame 2 `
    --reference-state-pc-series 0x0c091c20:100000:0 --reference-state-pc-series 0x0c091c20:100000:1 `
    --reference-state-pc-series 0x0c091c20:100000:2 --reference-state-pc-series 0x0c091c20:100000:3 `
    --reference-state-pc-series 0x0c091c72:1:0:1 --reference-state-pc-series 0x0c091cf4:1:0:1 `
    --reference-state-pc-series 0x0c091d12:1:0:1 --reference-state-pc-series 0x0c091d30:1:0:1 `
    --timeout 3 --out extract/analysis/intro_hand_pose_four
python tools/flycast_fighter_links.py extract/analysis/intro_hand_pose_four --verify-hand-pose
```

### Hand pose interpolation during the opening

`vf3_native_hand_turns_step()` advances a hand pose from its current phase,
phase increment, and two 26-word angle rows. The float phase addition uses
round toward zero and stops at 1. The signed angle rows use a Q14 blend
weight and an arithmetic right shift. The first 25 results feed the finger
matrices. The final halfword remains in the angle record.

The first Akira hand in save slot 5 supplies an entry checkpoint at
`0x0c091de6`. The write log records the phase store and all 26 angle
stores for each of 72 complete periodic updates. The verifier maintains
the observed state of the source and target rows and checks the C result
against every phase and angle store. All 72 phase words and 1,872 signed
angle words match exactly, including after the endpoints change at TA 14.

The TA 14 checkpoint at `0x0c0aeb74` reads a seven-byte event beginning
`13 01 00 00 00 0f 00`. Its side and pose bytes are at offsets 3 and 4,
and the last two bytes give a 15-tick duration. In the write trace this
event copies the current angle row into the blend start, sets the phase
increment, clears the phase, and fills the target. The capture at TA 34
shows the same operation with a nine-tick duration and two different poses.

The native reader decodes these commands from `MOTHEAD.BIN`. Motion IDs
`0x503` and `0x00d` select rows 1282 and 12, respectively. The checkpoint
bytes locate the events inside these rows at offsets `0x610e`/`0x6115`
and `0x5ffc`/`0x6003`. `vf3_native_hand_pose_start()` copies the current
angles and builds a new target using the two actor endpoints for values
0–31. Values 32–35 select a fixed row from the four-entry preset table.
For both hands at TA 14 and 34, the native start and target angles, phase
increment and all 26 angles after the first update agree with the trace.
These four cases exercise endpoint interpolation. The native motion reader
verifies the event deadlines and cursor of the captured streams.
[MOTHEAD event clock](mothead.md#opening-event-clock)

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --state extract/analysis/st01_oracle_view_v1/data/vf3_5.state --reference-frame 3 `
    --reference-state-pc 0x0c091de6 --reference-write-range 0x0c2010ac 164 `
    --timeout 4 --out extract/analysis/intro_hand_turn_state
python tools/flycast_fighter_links.py extract/analysis/intro_hand_turn_state --verify-hand-turns
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --state extract/analysis/st01_oracle_view_v1/data/vf3_5.state --reference-frame 17 `
    --reference-state-ta 13 --reference-state-pc 0x0c0aeb74 --timeout 3 `
    --out extract/analysis/intro_hand_event
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --state extract/analysis/st01_oracle_view_v1/data/vf3_5.state --reference-frame 37 `
    --reference-write-range 0x0c2010ac 344 --timeout 4 --out extract/analysis/intro_hand_pair_events
python tools/flycast_fighter_links.py extract/analysis/intro_hand_event/reference_state.bin `
    --verify-hand-event extract/analysis/intro_hand_pair_events/run.log 14
```

Use the state guard 33 and a frame limit of 37 to capture the TA 34 event.
To capture the second event at either boundary, request `--reference-state-pc-series
0x0c0aeb74:100000:1` with `--reference-state-pc 0x0c091de6`, and pass the
resulting `reference_state.bin.0c0aeb76.000001` to the verifier.

### Retail title sprites in the SDL window

The three title overlays in TA frame 220 use these regions of the original
disc assets. Each complete texture matches the Flycast VRAM64 snapshot
byte for byte. `CP_TITL.BIN` supplies additional title resources. The three
overlay submissions use `CP_GM_J.BIN` and `CP_ASC.BIN`.

| Sprite area | Asset and offset | VRAM64 texture | Texture dimensions |
|---|---|---|---|
| Press Start | `CP_GM_J.BIN` at `0` | `0x1e4000` | 512×512 |
| Lower left | `CP_ASC.BIN` at `0x28000` | `0x589880` | 1024×64 |
| Lower right | `CP_ASC.BIN` at `0x48000` | `0x5a9880` | 256×256 |

```powershell
python tools/pvr2_scanout.py extract/analysis/intro_e2e_flycast/reference_pvr.bin.220 `
    --verify-texture extract/gamedata/CP_GM_J.BIN 0 0x1e4000 0x80000 `
    --verify-texture extract/gamedata/CP_ASC.BIN 0x28000 0x589880 0x20000 `
    --verify-texture extract/gamedata/CP_ASC.BIN 0x48000 0x5a9880 0x20000
.\build\vf3nativeviewtest.exe --title-overlay
```

The native title draws the three atlas regions using the captured positions
and UVs, scaled with its viewport. The captured prompt repeats over 32 TA
lists with 24 visible and 8 hidden. The native clock uses three fields per
TA list here, measured over the steady first shot. The software-renderer
test checks both blink boundaries and coverage of all three regions without
writing an image.

The opening preview's clock begins at TA 149. In the cold-boot capture the
prompt is absent at TA 149–151, present at 152–175 and 390–399, absent at
400–407, and present again at 408. The preview's blink phase is aligned to
those boundaries; in particular it draws the prompt at TA 397. Reproduce with:

```powershell
python tools/ta_split.py extract/analysis/intro_e2e_flycast/reference_ta.bin `
    --sprite-texture 0x0003c800 397 399 400 407 408
.\build\vf3nativeviewtest.exe --title-overlay
```

### Authored camera in the SDL opening preview

### Opening pose postprocessing

The source-level C postprocessor takes the evaluated MT channels, the
actor's frame and cycle, the two band boundaries and the cached turns.
It calls the native port of `0x0c09f432` before the later channel modifiers
and the 42-field conversion at `0x0c09d590`. The caller can reuse the pose
workspace for subsequent stages.

The sampler and postprocessor match all 63 float32 words at eight pairs
of Flycast checkpoints covering all six opening MT packs and the idle
pack. The postprocessor changes four to six channels in these comparisons.
All six cached halfwords match, including one that changes on the
first-frame return for slot 1 with `MTJEFTOU.BIN`. The native synthetic
replay also exercises the cache writes and the gate that bypasses wrapping.

```powershell
cmake --build build --target vf3mtmotiondump vf3nativeposepost
.\build\vf3nativeposepost.exe
foreach ($slot in 5,10,12,15,18,22,26) {
    $capture = "extract/analysis/title_pose_post_$slot"
    python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
        --state "extract/analysis/st01_oracle_view_v1/data/vf3_$slot.state" `
        --reference-frame 4 --reference-state-ta 1 --reference-state-pc 0x0c09ef8a `
        --reference-state-pc 0x0c09ef90 --timeout 12 --out $capture
    python tools/mt_capture_eval_compare.py "$capture/reference_state.bin.0c09ef8c" `
        --raw-title-checkpoint --detect-assets extract/gamedata --vfa build/vf3_assets.vfa `
        --abs-tolerance 0 --rel-tolerance 0 --verify-source-cycle `
        --postprocessed-checkpoint "$capture/reference_state.bin.0c09ef92"
}
$capture = "extract/analysis/title_pose_post_initial_22"
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --state extract/analysis/st01_oracle_view_v1/data/vf3_22.state `
    --reference-frame 4 --reference-state-ta 1 --reference-state-pc 0x0c09ee62 `
    --reference-state-pc 0x0c09ee68 --timeout 12 --out $capture
python tools/mt_capture_eval_compare.py "$capture/reference_state.bin.0c09ee64" `
    --raw-title-checkpoint --detect-assets extract/gamedata --vfa build/vf3_assets.vfa `
    --abs-tolerance 0 --rel-tolerance 0 --verify-source-cycle `
    --postprocessed-checkpoint "$capture/reference_state.bin.0c09ee6a"
```

### Motion blends and packed joint turns

The flags at the sampler return select reflection (`0x80`), the blend
from a cached pose (`0x01`), and the blend near the cycle's end (`0x02`).
The native finishing function runs them in that order, then packs the 42
joint turns. Both blends share the 63-channel fused interpolation helper.
The closing blend can consume an existing end pose or build one from a
terminal MT sample and the actor's cached seed pose.

Seven Flycast updates cover the full set of opening motion packs and the
idle fight pack. The previous-pose blend ran in save slots 5, 10 and 26.
The closing blend ran in slot 18. Slot 22 exercised the reflected path.
The composed result matches the 63 final channel words and all 42 joint
turns in each update.

```powershell
cmake --build build --target vf3nativeposepost
foreach ($slot in 5,10,12,15,18,26) {
    python tools/mt_capture_eval_compare.py "extract/analysis/title_pose_fields_$slot" --blend-checkpoints
}
python tools/mt_capture_eval_compare.py extract/analysis/title_pose_fields_mirrored_22 `
    --blend-checkpoints --pre-reflection-checkpoint extract/analysis/title_pose_post_22/reference_state.bin.0c09ef92
```

To reproduce those inputs, run `tools/flycast_capture.py` with the same
saved states and timing as the postprocessing checks. Capture PCs
`0x0c09ef92`, `0x0c09efaa`, `0x0c09efba` and `0x0c09efc0` for the
ordinary path. For mirrored slot 22, use `0x0c09efa4` instead of
`0x0c09ef92` to obtain the already reflected block for the isolated
blend check. The composed check reads the pre-reflection block from the
earlier postprocessing capture.

For the active closing blend in slot 18, the installer chose seed kind
`0`, so the copy at `0x0c09f81a` reads the resident motion record at
`actor[0x1d00] + 0x634`. The verification checks the copy against that
record before using its 63 words as input. The native worker samples the
terminal frame from the VFA's MT asset, aligns the seven horizontal point
triples at `0x0c09f890`, and unwraps the 42 cached turns at `0x0c09f6d0`.
At motion `0x36f`, cycle 40 and Q8 phase `0x2100`, the generated endpoint,
the final blended channels and the packed joint turns each match the
Flycast return bit for bit. This case leaves the seed's optional reflection
and rotation branches inactive.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --state extract/analysis/st01_oracle_view_v1/data/vf3_18.state `
    --reference-frame 4 --reference-state-ta 1 `
    --reference-state-pc 0x0c09fa56 --reference-state-pc 0x0c09fac4 `
    --reference-state-pc 0x0c09fb28 --reference-state-pc 0x0c09fb58 `
    --timeout 12 --out extract/analysis/title_pose_endpoint_18
python tools/mt_capture_eval_compare.py extract/analysis/title_pose_endpoint_18 `
    --loop-endpoint-checkpoints extract/analysis/title_pose_fields_18 `
    --vfa build/vf3_assets.vfa --detect-assets extract/gamedata
```

### Opening actor placements

The six pair descriptors route both actor placement streams through
`0x0c066e38`. The stream reader at `0x0c06705e` consumes 24-byte records
containing the actor slot, costume, yaw, delay word, XYZ and motion request.
The verified span `0x0c1152f8..0x0c115688` contains 38 records. Ten streams
have three rows each, and the second actor in each of the last two pairs
has four. The native asset archive preserves the original fields.

The ST0C placement transform is now available to native callers.
`0x0c06705e` negates the authored Z for the actor. Its terrain call at
`0x0c0670f6`, and the costume initialization call at `0x0c0c7e98`, use
the original Z for the height lookup. The ST0C descriptor supplies zero
X offset and rotation to the initializer. `vf3_stage_title_position`
applies this transform using `ST0C.CLI`. Against the first-pair checkpoint
`intro_substate5_pair/reference_state.bin.0c097042`, both X and Z and both
authored yaw words match exactly. The maximum height error is one float32
step (9.54e-7 stage units).

```powershell
cmake --build build --target vf3nativeviewtest
.\build\vf3nativeviewtest.exe --title-placements
python tools/state_ram.py extract/analysis/intro_substate5_pair/reference_state.bin.0c097042 0x0c1feff4 0x10
python tools/state_ram.py extract/analysis/intro_substate5_pair/reference_state.bin.0c097042 0x0c20139c 0x10
```

```powershell
python tools/title_command_records.py --placements
foreach ($slot in 5,10,12,15,18,22) {
    python tools/title_command_records.py --placements "extract/analysis/st01_oracle_view_v1/data/vf3_$slot.state" --savestate
}
.\build\vf3titledata.exe extract/exe/1ST_READ.unsc.bin build/vf3_assets.vfa
```

The tool compared all six descriptors and all 38 records byte for byte
against each of those six Flycast states. The C check covers archive
extraction, per-actor bounds, decoded position bits and initial costumes.

When the archive supplies `TITLE_RECORDS.BIN`, `vf3port` draws the opening
against `ST0C.POL`, `ST0C_E.POL` and `CP_SKY09.BIN`. The gameplay arena
still follows the `--stage` selection. The SDL title samples the six camera
tracks using time 1 at entry and one authored step every three fields.
It switches directly at a cut and holds the last camera while a new pair
has no active key. The preview uses the first shot's lens `0x2000` across
the tracks. Pair loading gaps, later shot lenses and the separate ST01
idle fight remain outside the preview clock.

With `--title --frames 86` the SDL camera reports eye `(-23.184, 16.918,
-45.410)`, yaw `-4833` and pitch `-1242`. The bounded run at field 87
reports `(0.763, 11.644, -7.065)`, yaw `416` and pitch `-1241`. These are
the two views at the reference TA 177–178 cut. The measurement compares
camera state at SDL presentation.

### Opening fighter playback in `vf3port`

The native title renderer applies the ST0C terrain placement, loads each
costume's body and head, and samples MT clips from its pairing package.
It draws the linked strips, the rigid attachment slots and both hand chains
against the stage depth buffer. The pose solver uses the 192-byte joint
dimensions copied to actor `+0xc0` and the 108-byte kind record at
`0x0c10d3c4 + kind * 0x6c`. The initial motion comes from halfword zero of
the descriptor at actor `+0x58`. The hand chains use the retail geometry
and the first authored hand angle row. Save slots 5, 10, 12, 15, 18 and 22
verify the sources for all 12 actors. Kind 12 selects aim record 2 from
`0x0c10dabc` even when the actor's aim byte is zero.

| Pair | Opening costumes in slot order | Sampled native field |
|---:|---|---:|
| 1 | Akira and Wolf | 87 |
| 2 | Lau and Sarah | 2742 |
| 3 | Aoi and Kage | 4662 |
| 4 | Jacky and Shun | 6780 |
| 5 | Riki and Pai | 8922 |
| 6 | Taka-Arashi and Jeffry | 11082 |

Each of those captures contains the assigned fighters. At field 87 the
960×540 render changes 9,168 pixels relative to the previous stage-only
build, all within the fighters' rectangle `[426,575) × [244,384)`. The
Akira close-ups at fields 147 and 207 also render. This comparison isolates
the impact of the new draw path on the same native camera and stage.
Continuous playback through field 13,290 exits normally and produces the
same final image as a direct capture of that field.

The preview requests the initial clip at each placement and samples valid
direct MT IDs from the authored cues. The motion clock follows the
MOTHEAD successor and restarts the event stream on a self-loop. Actor
commands use zero-based pair time.
At TA 243 Wolf installs `0x754` at frame 1, while the camera evaluates
time 95. Using camera time for the actors selected the following command
`0x4cc` one update early. The one-update offset also matches the active
clip and phase for Sarah in slot 10 (`0x14d`, frame 34), Kage in slot 12
(`0x605`, frame 9), Shun in slot 15 (`0x544`, frame 6), and Lion in slot
18 (`0x36f`, frame 31).

The SDL renderer now reads timed hand events from `MOTHEAD.BIN` for its
active clips and applies them before the hand blend update. The hand
endpoints at chain offsets `+0xac/+0xb0` match the executable for both
hands of all 12 fighters. The existing Flycast replays at TA 14 and 34
exercise the runtime's hand update function with the captured start
angles. Both hands match all 26 target angles and the first blended
angles, including phase and step. Seeking directly to SDL field 408
produces the same PNG as playing up to field 408.

Hand playback retains its blend across same-costume placements, including
when the left actor carries into the next pair. The
opening player feeds the current MT channels through `0x0c09f432` pose
postprocessing, reflection and the frame-band transition blend. It keeps the
previous body pose when a new clip is installed and uses the recovered
closing blend for seed kind zero. A direct field capture runs the same
actor ticks as sequential playback. The slot 5 replay matches 63 channel
words and 42 joint words through the active blend. The slot 18 replay also
matches 63 prepared endpoint words and all 42 joint words at the closing
blend. Those are isolated checks using the captured reference state. The
player still approximates special cue dispatch, transition seed foot and yaw
adjustments, and closing blends that need other descriptor rows.

### Opening eyes and gaze

The native opening submits both original eye meshes for each costume. In
`0x8c08dee6`, the game indexes the socket table at `0x0c0fa8c8` by actor byte
`+0x60` and negates the socket Y for the other eye. The opening uses the
selectors from `0x0c0faa34`. Both selector tables resolve to the same head
POL in the six Flycast savestates, with slots 0 and 16 for each of the 12
costumes. The renderer attaches slot 16 to the head joint, applies each
eye's Y turn followed by its negated Z turn, and shares depth with the
face. At TA list 218, the Akira eye texture matches texture 6 from
`MKAO_AKI.TEX` byte for byte at VRAM `0x2be400`. The two eye primitives
each contain 52 vertices. Their head-local origins measure approximately
`(0.06906, ±0.03139, 0.13699)`, matching the retail socket table.

The `VF3TRVL2` sidecar includes the four displayed turns from actor
`+0x2048..+0x204e` and a submission flag for each actor and camera tick.
The capture has 8,807 complete submissions over 8,872 actor ticks. The
remaining 65 ticks are cut tails where the draw routine makes no eye
submission for the left actor. The four displayed halfwords match both
actors in saves 5, 10, 12, 15, 18 and 22. The SDL build plays those recorded
turns, including differences between the two eyes. Archives with the
earlier track version use a fixed gaze preview. The
[facial animation notes](native_facial_animation.md) describe the separate
face mesh changes and the behaviors still pending.

```powershell
$ref = 'tools/emu/flycast-ref-build/flycast.exe'
$out = 'extract/analysis'
python tools/flycast_capture.py --emulator $ref --hle-bios --reference-metadata `
    --reference-frame 4900 --reference-write-range 0x0c201028 12 `
    --timeout 390 --out "$out/intro_eyes_left"
python tools/flycast_capture.py --emulator $ref --hle-bios --reference-metadata `
    --reference-frame 4900 --reference-write-range 0x0c2033d0 12 `
    --timeout 390 --out "$out/intro_eyes_right"
python tools/title_travel.py --clock "$out/intro_travel_clock/run.log" `
    --actor0 "$out/intro_travel_actor0/run.log" --actor1 "$out/intro_travel_actor1/run.log" `
    --eyes "$out/intro_eyes_left/run.log" "$out/intro_eyes_right/run.log" `
    --savestates "$out/st01_oracle_view_v1/data" --game-data extract/gamedata
.\build\vf3port.exe build/vf3_assets.vfa --title-field 147 --capture build/title-eyes-147.png
```

### Opening world-position playback

`vf3port` uses a local `vf3_assets.vfa.title-travel` sidecar when present.
The sidecar contains one XYZ origin per actor and camera update for all
six pairs. It supplies the world origin to the existing pose solver, so the
animation channels still describe the local joints. Pair duration follows
the captured clock while the camera and clip preview hold their final
authored time through the extra boundary updates. Archives without the
sidecar use the placement-only preview.

`tools/title_travel.py` derives the positions from the actor RAM writes of
three cold Flycast runs of MK-51001 V1.002. It aligns the runs on the TA
cycle markers and reads the pair pointer and camera counter stores at
`0x0c066e9c` and `0x0c06869c`. The first pair has 881 samples
(TA 149–1029), and each pair has one more camera update than its authored
duration word. The reader validates each pair's sample count and all
coordinates before rendering. Both actors' XYZ words match independent
draw-entry RAM checkpoints at TA 177 and 178. They also match both actors
in save slots 5, 10, 12, 15, 18 and 22 bit for bit at local camera times
102, 433, 166, 120, 76 and 291, respectively. SDL rendered all six pairs,
and seeking to field 408 produced the same PNG as playing to field 408.
Regenerate the sidecar alongside the archive you run. The sidecar stays
in the local build directory. When the three local travel logs are present,
building the `vf3port` target generates the track next to the archive and
adds gaze data if both eye logs are available. The optional yaw logs record
the two `actor + 0x1e` words and are aligned using the same TA markers.
Both actors' headings are available for 1,542 updates across the first
two pairs (TA 149–1690). The third pair was only partially captured,
so its heading still comes from the authored placement.
The V3 sidecar stores its yaw sample count after the per-pair counts,
with bit 31 marking whether the eye track is present. Each yaw update
appends two little-endian halfwords in actor slot order after the position
and gaze data. The loader accepts V1 and V2 for captures without yaw.

```powershell
$ref = 'tools/emu/flycast-ref-build/flycast.exe'
python tools/flycast_capture.py --emulator $ref --hle-bios --reference-metadata `
    --reference-frame 1040 --reference-write-range 0x0c1ff002 2 `
    --timeout 90 --out extract/analysis/intro_yaw_akira_pair1
python tools/flycast_capture.py --emulator $ref --hle-bios --reference-metadata `
    --reference-frame 1040 --reference-write-range 0x0c2013aa 2 `
    --timeout 90 --out extract/analysis/intro_yaw_wolf_pair1
cmake -S . -B build
cmake --build build --target vf3port
```

Both metadata runs reached at least TA 1950 before their timeout.
The exporter uses complete pairs covered by both logs. Use a longer
timeout when capturing additional pairs. The host reports when it falls
back to the placement preview because the travel track is absent.

```powershell
$ref = 'tools/emu/flycast-ref-build/flycast.exe'
$out = 'extract/analysis/intro_travel'
python tools/flycast_capture.py --emulator $ref --hle-bios --reference-metadata `
    --reference-frame 4900 --reference-write-range 0x0c21b4be 0x99e `
    --timeout 390 --out "${out}_clock"
python tools/flycast_capture.py --emulator $ref --hle-bios --reference-metadata `
    --reference-frame 4900 --reference-write-range 0x0c1feff4 12 `
    --timeout 390 --out "${out}_actor0"
python tools/flycast_capture.py --emulator $ref --hle-bios --reference-metadata `
    --reference-frame 4900 --reference-write-range 0x0c20139c 12 `
    --timeout 390 --out "${out}_actor1"
python tools/title_travel.py --clock "${out}_clock/run.log" `
    --actor0 "${out}_actor0/run.log" --actor1 "${out}_actor1/run.log" `
    --savestates extract/analysis/st01_oracle_view_v1/data
.\build\vf3port.exe --title-field 408 --capture build/intro_travel.png
```

The captured positions include terrain and the resulting contact
corrections. For example, at TA 0 of the separate slot 5 position trace,
Akira's origin changes from `(0.1193118, 8.989998, -3.226257)` to
`(0.1000890, 8.989998, -3.211941)` in the pair-contact path at
`0x0c074854`. The X and Z writes at `0x0c074874` and `0x0c074886`
follow the integration pass at `0x0c0bf484`. The preview replays the
recorded result. Recomputing it from live contact points, along with
runtime yaw, still requires the native motion and contact paths.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --state extract/analysis/st01_oracle_view_v1/data/vf3_5.state `
    --reference-frame 4 --reference-write-range 0x0c1feff4 12 `
    --timeout 12 --out extract/analysis/intro_akira_position_writes
rg -n '0c0bf484|0c074874|0c074886' extract/analysis/intro_akira_position_writes/run.log
```

```powershell
foreach ($slot in 5,10,12,15,18,22) {
    python tools/title_command_records.py --savestate --cast "extract/analysis/st01_oracle_view_v1/data/vf3_$slot.state"
}
$env:SDL_VIDEODRIVER = "dummy"
$env:SDL_AUDIODRIVER = "dummy"
foreach ($field in 87,147,207,2742,4662,6780,8922,11082) {
    .\build\vf3port.exe --title-field $field --capture "build/title-cast-$field.png"
}
.\build\vf3port.exe --title --frames 13290 --capture build/title-after-full.png
```

```powershell
cmake --build build --target vf3port vf3nativeviewtest
foreach ($entry in 'intro_hand_event','intro_hand_event_right','intro_hand_close_event','intro_hand_close_event_right') {
    $ta = if ($entry -like '*close*') { 34 } else { 14 }
    $state = Get-ChildItem "extract/analysis/$entry" -Filter 'reference_state.bin*' |
        Where-Object { $_.Name -eq 'reference_state.bin' -or $_.Name -like '*0c0aeb76*' } |
        Select-Object -First 1
    python tools/flycast_fighter_links.py $state.FullName `
        --verify-hand-event extract/analysis/intro_hand_pair_events/run.log $ta
}
.\build\vf3port.exe --title-field 408 --capture build/title-hand-408.png
.\build\vf3port.exe --title --frames 408 --capture build/title-hand-continuous-408.png
Get-FileHash build/title-hand-408.png,build/title-hand-continuous-408.png
.\build\vf3port.exe --title-field 2742 --capture build/title-motion-2742.png
.\build\vf3port.exe --title --frames 2742 --capture build/title-motion-continuous-2742.png
Get-FileHash build/title-motion-2742.png,build/title-motion-continuous-2742.png
```

```powershell
foreach ($field in 86,87) {
    $trace = Join-Path ([IO.Path]::GetTempPath()) "vf3-opening-$field.csv"
    .\build\vf3port.exe --title --frames $field --camera-trace $trace
    (Import-Csv -LiteralPath $trace)[-1]
    Remove-Item -LiteralPath $trace
}
```

### Timing of the first 3D shots

With the existing `vf3_intro_default_full.log` SDL baseline, the first
measured timing difference in the aligned title states is already visible
before the logo. From the last TA marker in sub-state 2 to the first marker
in sub-state 3 (countdown 128), Flycast takes 520,474,304 SH-4 cycles (TA 20
to 21). The SDL baseline takes 563,705,344 model cycles (fields 96 to 265),
about 216 ms more at 200 MHz. This measures the whole interval between the
two markers; it does not attribute the difference to one device or function.

The fresh SDL run (`extract/analysis/intro_e2e_sdl.log`) reproduced the
same 563,705,344-cycle interval, from field 97 to 266, and reached scene 3,
sub-state 5 at field 426. Its verbose GD log shows the request for
`MTAKIWOL.BIN` between fields 216 and 217. For per-request cycle stamps,
the clocked SDL baseline and the REIOS GD capture agree on the first 45
requests (FAD, sector count and RAM destination). Relative to the
`CP_LOGO.BIN` request, the SDL baseline has already accumulated
45,307,360 extra cycles by the time it requests `MTAKIWOL.BIN`. From that
request to the logo marker the SDL baseline instead takes 1,867,552 fewer
cycles. These request timestamps are from the clocked baseline, not the
fresh verbose run, and do not measure DMA completion directly.

| Successive DMA requests | Extra cycles in the SDL baseline |
|---|---:|
| `ST0C_E.TEX` → `ST0C.POL` | 7,892,208 |
| `ST0C.TEX` → `ST_ETC.BIN` | 12,925,096 |
| `ROB_AKI.TEX` → `MKAO_AKI.POL` | 8,461,056 |
| `ROB_WO2.TEX` → `MKAO_WO2.POL` | 10,252,032 |

The largest individual gap is `ST0C.TEX` → `ST_ETC.BIN`. In the fresh SDL
trace, the poll for request `0x1f` returns COMPLETE before field 144 and the
drive then reports idle. The guest does not request `ST_ETC.BIN` until after
field 147. A second cold REIOS capture logs the matching 75-sector DMA at
cycle 1,041,046,272, completion at 1,055,066,880 and the `ST_ETC.BIN` DMA
at 1,056,076,672. The transfer takes just over 70 ms and the wait from
completion to the next request is 1,009,792 cycles (5.05 ms at 200 MHz).
The follow-up REIOS capture logs `GET_CMD_STAT` returning `COMPLETE` for
request `0x1f` in the same scheduler cycle as the DMA completion. It
reports 153,600 bytes to return address `0x0c0432ec`, the same request
and return address seen in the SDL log. The observations around that
request are:

| Event | Flycast (SH-4 cycle) | SDL (fresh boot, field bounds) |
|---|---:|---|
| `ST0C.TEX` DMA armed | 1,041,046,272 | between 139 and 140 |
| `ST0C.TEX` DMA complete | 1,055,066,880 | complete by the status poll below |
| Game receives `COMPLETE` | 1,055,066,880 | between 143 and 144 |
| `ST_ETC.BIN` DMA armed | 1,056,076,672 | between 147 and 148 |

On SDL the drive is already idle at the four field boundaries 144–147.
The first confirmed long wait is after the game has received `COMPLETE`.
The short SDL run with `VF3_HOST_TRACE=1` sampled PC `0x0c063372` at 36
consecutive slice boundaries, from 248,800,000 to 255,800,000 guest
instructions. The SH-4 code at that PC repeats the check at `0x0c0632d2`
until it returns 1. That check scans the channel 2 DMA queue in RAM at
`0x0c197f6c`; see [the queue and interrupt path](reios_exec_server.md#the-render-loop-after-the-wait-state-21).
The changing texture-buffer addresses in the trace show the queue doing
work. In SDL, `vf3_frame_events_slice` delivers the ASIC interrupt handler
at a slice boundary. Flycast raises the ASIC interrupt in the DMA transfer
itself. The follow-up SDL control halves `--slice` from 200,000 to 100,000
instructions. The first 31 DMA requests match the 31 from the default
run by FAD, sector count and destination. The control gets two requests
farther within the same 150-field limit. The
`ST0C.TEX` → `ST_ETC.BIN` interval falls from 27,955,496 to 21,062,360
cycles; Flycast takes 15,030,400. The decrease of 6,893,136 cycles
(34.47 ms at 200 MHz) is exactly 36 times the 191,476-cycle reduction
per slice. This quantifies the slice-dependent part and leaves 6,031,960
cycles (30.16 ms) above the Flycast interval in the control. The smaller
slice is a diagnostic control; the default and event delivery are unchanged.

The Flycast IRQ trace records 36 channel 2 DMA signals and 36 IRQ entries
between the `ST0C.TEX` completion and the `ST_ETC.BIN` DMA start. At every
signal SR is `0x600000e0` (`IMASK=14`), and the DMA bit is enabled in
`SB_IML6NRM=0x002807ec`. All 36 entries are event `0x320` at guest PC
`0x0c063180`, with SR `0x60000000` (`IMASK=0`). The retail instruction at
`0x0c06317e` is `ldc r0,sr`: delivery follows the unmask instruction.
Dispatch from inside the DMA write would run the handler while the guest
still masks its interrupt. Early delivery therefore needs the SH-4
instruction boundary after the mask changes, with the normal ASIC mask
registers and the usual interrupt entry state. The SDL event pump still
uses its slice boundary.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --rom rom/vf3.gdi --hle-bios --reference-frame 220 `
    --pvr-checkpoint 40 --pvr-checkpoint 151 --pvr-checkpoint 220 `
    --reference-rgb --reference-pcm --reference-title --timeout 75 `
    --out extract/analysis/intro_e2e_flycast
python tools/ta_split.py extract/analysis/intro_e2e_flycast/reference_ta.bin 20 21 150 220 --list
python tools/pvr2_scanout.py extract/analysis/intro_e2e_flycast/reference_pvr.bin.220 `
    extract/analysis/intro_e2e_flycast/scanout220.ppm --png
python tools/boot_reads.py extract/analysis/vf3_intro_gd_ref/run.log `
    extract/analysis/vf3_intro_default_full.log --reference-format reios `
    --port-format clocked --limit 0 --intervals

# Apply once to the instrumented Flycast source tree, then rebuild.
git -C tools/emu/flycast apply ../../../docs/re/patches/refemu_gd_dma_complete.patch
git -C tools/emu/flycast apply ../../../docs/re/patches/refemu_gd_dma_status.patch
git -C tools/emu/flycast apply ../../../docs/re/patches/refemu_dma2_irq_trace.patch
cmake --build tools/emu/flycast-ref-build --target flycast --parallel 4
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --rom rom/vf3.gdi --hle-bios --reference-frame 22 --reference-gd --reference-title `
    --timeout 22 --out extract/analysis/intro_gd_status_flycast
rg 'fad 0*(81adb|8533a)' extract/analysis/intro_gd_status_flycast/run.log
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --rom rom/vf3.gdi --hle-bios --reference-frame 22 --reference-gd --reference-title `
    --reference-dma2-irq --timeout 22 --out extract/analysis/intro_dma2_irq_ref
rg '\[vf3dma2\].*1055' extract/analysis/intro_dma2_irq_ref/run.log
python tools/sh4_linear.py 0x0c06316e 0x0c063184

$env:VF3_GDTRACE = 'dma'
$env:VF3_HOST_TRACE = '1'
$env:VF3_TALOG = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 150 --headless --fps 0 `
    *> extract/analysis/intro_gd_status_sdl.log
rg 'pc 0c063372|fad 08(1adb|533a)' extract/analysis/intro_gd_status_sdl.log
python tools/sh4_linear.py 0x0c063368 0x0c06337c
.\build\vf3sdl.exe --assets build/vf3_assets --frames 150 --headless --fps 0 --slice 100000 `
    *> extract/analysis/intro_gd_status_sdl_slice100k.log
python tools/boot_reads.py extract/analysis/intro_gd_status_sdl.log `
    extract/analysis/intro_gd_status_sdl_slice100k.log --reference-format reios `
    --port-format clocked --limit 0 --intervals
Remove-Item Env:VF3_GDTRACE,Env:VF3_HOST_TRACE,Env:VF3_TALOG
```

The SDL event pump and presentation now run inside the guest's slice
and field callbacks. A boot can enter the scheduler and stay inside a
single call to `vf3_native_tick_run` while many VBlanks pass. Presenting
only after that call returned discarded the intermediate pictures.
The window stays open by default. A bounded four-field window run with
SDL's dummy video and audio drivers produced four field callbacks and
2,940 stereo sample frames at 44.1 kHz.

The readable GDFS layer had drifted from the retail instructions.

| Entry | Retail behavior restored |
|---|---|
| `0x0c034a20` | Increment the counter via the literal at `0x0c034a5c`, load the object separately via `0x0c034a48`, and preserve PR across `bra 0x0c035238`. |
| `0x0c0357bc` | `bf 0x0c0357dc` continues when the halfword at record `+0x48` is nonzero. A zero halfword returns `-10`. |
| `0x0c0355a0` | `bt 0x0c0355c4` returns when the halfword at `+0x48` is zero. The nonzero path clears the halfword and calls `0x0c035a4e` first if the state is 2. |

`tools/sh4_linear.py` disassembles these ranges from the game's identity
image. The stalled build issued command 24 repeatedly with no DMA reads
through field 160. The corrected build issued the first DMA read by field
23 (FAD `0xb06e`, one sector, destination `0x0c2a6300`), followed by the
root directory, `/SNDDRV.BIN`, and the opening's early resource set through
`/ROB_ALP.TEX` at FAD `0x6c1d3`.
`tools/boot_reads.py --reference-format sdl` matches the first 22 reads
against `build/gdtrace260.log` on FAD, sector count, byte count and RAM
destination. This checks the restored disc-read sequence against an earlier
SDL run. The 480-field neutral boot still has a black framebuffer at that
checkpoint and emits 352,800 stereo sample frames.

A separate neutral boot using `--assets build/vf3_assets` ended normally at
field 1,450. It requested `CP_LOGO.BIN` at FAD `0x68ec9` and reached the
attract render stream by field 991. The bounded run wrote 1,065,750 stereo
sample frames, all zero. The Flycast AICA capture through TA index 220 holds
619,084 stereo sample frames and peaks at 25,719. Over the same number of
samples at the start of each WAV, 167,962 frames differ. The port remains
silent even after reaching the attract scene.

The cold boot ARM7 trace publishes `INIT` and reports zero keyed channels
at field 120. The `VF3_REAL_IO=1` control loads the first `COIN.BIN` request
after the same firmware startup but follows a different disc-read sequence.
It is a diagnostic control. See `docs/re/arm7_audio_conclusion.md` for the
earlier firmware, voice FIFO and mixer investigation.

### Table fog and fighter shadows

The pink sky and red mountains are PVR table fog. FOG_COL_RAM is `0xffc00040`,
FOG_DENSITY `0x890d`, and the 128-entry table is the same in every captured
opening checkpoint (TA 150 to 4150). The formula is the one in
`src/render/pvr2.c`. SDL's view depth is retail W (of eight TA 277 ground
vertices, five match 1/invW within 0.4%; in the other three SDL's pixel holds a
nearer surface), so the raster applies the coefficient per fragment; the
sky sprites, drawn at 1/w 0.003322, blend toward the fog colour by one factor.

The fighters' shadows are opaque PVR modifier volumes (TA list 1) with
FPU_SHAD_SCALE `0x180`: the area inside is scaled by 128/256. The game builds
them at `0x8C040010` from a model's shadow mesh (node +24). The SDL port does
not run that routine: it replays the retail volume triangles, captured with
`VF3_TITLE_SHADOW` and packed by `tools/title_head_parts.py --shadow`, and
runs the parity test against its own stage depth. They are darkened before the
fighters are drawn, so fighters never receive a shadow.

Retail marks receivers with PCW bit 7. In the TA 277, 2418 and 2420 logs only
the floor models of `ST0C.POL` carry it (slots 0, 1, 3, 6, 7); the fighters,
the other `ST0C` slots and the `ST0C_E` walls and flags never do
(`tools/ta_shadow_receivers.py`). Slots 4 and 5 did not appear in those
frames and are treated as non-receivers. The port keeps one receiver flag per
opaque pixel (`VF3_ST0C_SHADOW_RECEIVERS`).

### Stage flags and walls, vertex light, culling and filtering

- `ST0C_E` slots 2..33 are 32 animation frames of one flag pole. `0x0C085C28`
  draws eight poles; the frame table is `s16[128]` at `0x0C0F5850`
  (slot = value - 3872), the positions `float3[8]` at `0x0C0F5974`. Counters
  start random (`0x0C085BD4`) and add one per update mod 128; the captured
  phases at TA 277 are `72,0,3,109,77,125,100,125`. Slots 0 and 1 are walls
  (`0x0C08B1EA`), and retail fades them by camera side (`0x0C08B168`, alpha
  array `0x0C0F71C8`). The opening preview now keeps the two alpha values and
  queues faded walls after opaque geometry. At TA 150, with camera X -23.184,
  the retail checkpoint shows wall 1 moving from 0.8 to 0.64, then 0.512;
  wall 0 stays at 1. The exact update uses the float constants at
  `0x0C08B31C..0x0C08B330` and the SH-4's round-toward-zero mode. At TA 173,
  both the port and the reference hold wall 1 at `0x3e2bcc6e` (0.167772025).
  A seek through `--title-field` replays prior
  camera updates. The interactive fight uses the same rule on its preview
  camera ticks; its timing has not yet been compared against a retail fight.
  With the TA 173 camera and scanout 175, 2,271 pixels change when the wall
  is allowed to fade. Their RGB mean absolute errors against the reference
  decrease from 41.61/37.58/26.48 (forced opaque) to 22.82/22.78/20.60.
  This is a same-shot comparison, not a pixel-exact result.

  ```powershell
  python tools/title_wall_probe.py extract/analysis/title_wall_probe_150
  python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
      --hle-bios --reference-frame 177 --reference-state-ta 173 `
      --reference-state-pc 0x0c08b24e --timeout 120 --out extract/analysis/title_wall_probe_173
  python tools/state_ram.py extract/analysis/title_wall_probe_173/reference_state.bin 0x0c0f71c8 8
  $env:SDL_VIDEODRIVER='dummy'; $env:SDL_AUDIODRIVER='dummy'; $env:VF3_TITLE_WALL_TRACE='1'
  .\build\vf3port.exe --title-field 72 --capture extract/analysis/title_wall_probe_173/port.png
  $env:VF3_TITLE_OPAQUE_WALLS='1'
  .\build\vf3port.exe --title-field 72 --capture extract/analysis/title_wall_ta150/opaque173.png
  Remove-Item Env:\VF3_TITLE_OPAQUE_WALLS
  .\build\vf3port.exe --title-field 72 --capture extract/analysis/title_wall_ta150/fade173.png
  python tools/pvr2_scanout.py extract/analysis/vf3_intro_flycast_landmarks/reference_pvr.bin.175 `
      extract/analysis/title_wall_ta150/scan175.ppm --png
  python tools/title_wall_compare.py extract/analysis/title_wall_ta150/scan175.png `
      extract/analysis/title_wall_ta150/fade173.png extract/analysis/title_wall_ta150/opaque173.png
  .\build\vf3nativeviewtest.exe --wall-alpha
  ```
- Vertex intensity (`0x0C0487A0`) is `0.5 + max(0, dot(normal, light))`, clamped
  to 1 by the PVR. The stage light is `(-0.3369, 0.9415, 0)` (light object
  `0x0C110E88`). The fighter light is a horizontal vector per opening shot,
  read from the writes to `0x0C2A5F0C` (`vf3_opening_key_light`).
  `tools/ta_light_check.py` matched 3552 of 3742 vertices of TA 277 within
  0.002.
- Every 3D polygon reaches the TA with ISP cull mode 2 or 3, chosen by polygon
  bit 0. Linked strips carry no such bit; retail culls them on the CPU
  (`0x0C056962..0x0C056A0C`), and mode 3 matches the captured winding.
- The captured TSP words select bilinear filtering for nearly all polygons; the
  port now samples every raster triangle bilinearly.
- The film-strip side bars around TA 2412 to 2418 are the end of the portrait
  transition, already drawn by the sprite track. A scanout numbered N shows TA
  N-3, so comparing it against a later update hides or thins them.

## Reproduction

```powershell
cmake --build build --target vf3sdl vf3loadercheckdispatch vf3nativemotionstate vf3nativestatechecker

$env:VF3_GDTRACE = '1'
$env:VF3_TALOG = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 480 --headless --fps 0 `
    --dump-frame extract/analysis/intro_sdl480.ppm --wav-out extract/analysis/intro_sdl480.wav `
    2> extract/analysis/intro_sdl480.log

python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 480 --pvr-checkpoint 130 --pvr-checkpoint 220 `
    --reference-rgb --reference-pcm --timeout 35 `
    --out extract/analysis/intro_flycast480
```

REIOS skips the real BIOS swirl in the reference executable. TA capture
index 480 from this cold boot contains 10,362 blocks and 342 primitives. Replaying
those commands with the captured PVR state identifies the attract shot with
Akira and the Press Start overlay. `--reference-rgb` records actual OpenGL
output independently of the port's rasterizer. Raw OpenGL images are
bottom-up. The raw video advances on swaps and the instrument marks the
TA stream on `TA_LIST_INIT`. The SDL field count advances on VBlank.
Matching images with `tools/port_frame_match.py --flip-ref`
does not establish timing parity. An exact comparison needs matching scene
state, field indices, scanout pixels, and PCM for the opening.

The reference hook in `tools/refemu/vf3dump.c` now records SH-4 cycles in
the marker's unused words. Inspect them with `python tools/ta_split.py
<reference_ta.bin> 0 20 100 300 480 --list`. For example, reference index
100 is at cycle 1,693,196,736, so index 100 cannot stand in for the 100th
VBlank. Index 480 is at cycle 5,433,273,216. Decode the actual scanout from
that checkpoint with `python tools/pvr2_scanout.py <reference_pvr.bin.480>
<scanout.ppm> --png`. The read registers select a 640x476 scanout showing
Akira and the Press Start overlay. The port's TA rasterizer uses a 640x480
target. The reference scanout selected by the read registers has 476 lines.

In the logo, pixel `(320, 80)` is RGB `(248, 252, 248)` in the actual Flycast
scanout and `(255, 255, 255)` in the original SDL export. The port now uses
the RGB565 `FB_R_CTRL` concatenation bits to expand 16-bit colors for both
SDL and PPM. Replaying the reference's index 85 TA stream through this
conversion yields `(248, 252, 248)` at that point. The SDL neutral boot
shows the logo at field 880 with a list-init cycle of 2,933,495,949. The
Flycast logo is visible at index 85 with cycle 1,643,150,656. Neither picture
alone identifies the first frame of the matching logo phase.

`VF3_TALOG=1` logs each SDL `TA_LIST_INIT` with the latest modeled slice
clock and SDL field index. The SDL samples have slice resolution.

The cold REIOS scanouts give these visual checkpoints for matching scene
state. Indices refer to `TA_LIST_INIT`, and cycles come from the SH-4 scheduler.

| Index | SH-4 cycles | Captured scanout |
|---|---:|---|
| 40 | 1,493,014,208 | SEGA Presents fading in |
| 85 | 1,643,150,656 | SEGA Presents fully visible |
| 130 | 1,793,288,000 | SEGA Presents, identical to index 85 |
| 175 | 2,327,108,224 | Wide shot of the wall arena with Press Start |
| 220 | 2,807,546,112 | Akira close-up with Press Start |

`tools/pcm_wave_diff.py` compares windows from the SDL and Flycast WAVs.
Its separate sample offsets allow matching an established common event
when the two output clocks have different origins.

## Opening timer and GD-ROM clock

The SDL poll-clock baseline and the cold Flycast REIOS run issue the same
first 46 DMA requests by FAD, sector count, byte count and RAM destination.
Between `ROB_ALP.TEX` (`0x6c1d3`) and `CP_LOGO.BIN` (`0x68ec9`), Flycast
advances from cycle 878,638,656 to 909,357,568 (about nine NTSC fields).
The SDL poll-clock baseline advances by about 786 fields. Both scene traces
show the title dispatcher starting with a countdown of 3. SDL then writes
`0x300` at the retail instruction `0x0c07c3b2`. The VMU status gate
`0x0c07c334` returns `0x80` because `0x0c0a1f50` reports `4` on the first
check, when the VMU read chain is still in flight. After the VMU probe,
later polls of the same gate return zero. Flycast keeps the countdown on
the 3, 2, 1, 0 path and has `1, 1` in the status halfwords at `0x0c19c6a0`
at the first check. Its captured `r0` is zero at `0x0c07c3aa`, just after
the status gate returns.

Flycast REIOS schedules the DMA in batches of at most five sectors. It
uses 1,000,000 SH-4 cycles while more than five sectors remain and two
cycles per byte for the final batch. The SDL host now advances this schedule
from its frame-event clock. Repeated BIOS status polls observe the current
state. `vf3gdrom` checks deadlines and bytes for both transfer batches. The
SDL clock is still quantized to the host's instruction slices, whose cycle
cost uses `VF3_CYCLES_PER_INSN_Q16`.

The run with the cycle clock returns zero at the first VMU gate and
reaches `CP_LOGO.BIN` at field 89. The write of `0x300` disappears. The
first 23 DMA requests through `CP_LOGO.BIN` still match the reference.
`ROB_ALP.TEX` to `CP_LOGO.BIN` takes 29,104,352 modeled cycles versus
30,718,912 reference cycles, a difference of about half an NTSC field.
The completed 260-field run matches all 42 DMA requests through
`/MTAKIWOL.BIN` and reaches scene 3, sub-state 3, countdown 128 at field
258. Flycast reaches that state at TA index 21.

For the earlier SDL color capture at field 880, `pvr2_frame_diff.py
--overlap` reports 18,753 differing pixels (6.1558%) on the 640×476 region
shared with Flycast index 85. This spatial comparison still shows a
difference after RGB565 concatenation was corrected. Flycast indices 85
and 130 have identical scanouts.

At the start of the fade, SDL field 260 and Flycast TA index 23 capture
the result around countdown 126. The SDL baseline is darker. To isolate
the PVR2 renderer, replay the recorded Flycast index 22 command stream
and register/VRAM snapshot directly. The ISP background tag `0x01000000`
names an untextured surface at VRAM parameters `0x000000`. Its three
packed vertex colors are each `0x00ffffff`; the prior marker selects
black vertices. The renderer now draws a constant-color opaque ISP
background plane before the TA primitives. On the shared 640×476 region,
the replay of index 22 against scanout 23 changes from 304,640 to 5,833
differing pixels. The remaining maximum channel difference drops from
252 to 8. This check holds the inputs constant and leaves the scanout
dimensions and the live SDL presentation to verify separately.

```powershell
python tools/pvr2_scanout.py `
    extract/analysis/vf3_intro_keyon_aram_ref/reference_pvr.bin.22 `
    extract/analysis/vf3_intro_keyon_aram_ref/scanout22.ppm --background
python tools/pvr2_render_frame.py `
    extract/analysis/vf3_intro_keyon_aram_ref/reference_ta.bin 22 `
    extract/analysis/vf3_intro_keyon_aram_ref/reference_pvr.bin.22 `
    --out extract/analysis/vf3_intro_keyon_aram_ref/bg22
python tools/pvr2_frame_diff.py extract/analysis/vf3_intro_keyon_aram_ref/bg22.ppm `
    extract/analysis/vf3_intro_keyon_aram_ref/scanout23.ppm --overlap
```

```powershell
$env:VF3_GDTRACE = 'dma'
$env:VF3_TALOG = '1'
$env:VF3_WATCHW = '0c29b870'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 260 --headless --fps 0 `
    --wav-out extract/analysis/vf3_intro_timed_sdl.wav `
    2> extract/analysis/vf3_intro_timed_sdl.log

python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 40 --reference-gd --reference-title `
    --reference-state-pc 0x0c07c3a2 --reference-state-pc 0x0c07c3aa --timeout 16 `
    --out extract/analysis/vf3_intro_vmu_timing_ref

python tools/state_ram.py `
    extract/analysis/vf3_intro_vmu_timing_ref/reference_state.bin.0c07c3ac --registers

python tools/boot_reads.py --reference-format reios --port-format clocked `
    extract/analysis/vf3_intro_vmu_timing_ref/run.log extract/analysis/vf3_intro_timed_sdl.log
```

The cold Flycast PCM capture reports the first channel key-on at sample
451,122, channel 0, AICA address `0x16d95e`, format 2 and loop end 13,774.
This is also the first nonzero PCM frame. The SDL poll-clock trace reaches
field 1,080 with 1,152 total channel-register writes (the same count as at
field 120) and zero active channels. The missing event is upstream of the
mixer in this run. `tools/aica_queue_compare.py --before-key-on` matches all
24 nonzero ring writes before the reference key-on by offset, value and
size. The last is `0x000000a8` at offset `0x45c`, reference sample 444,961.
This establishes identical SH-4 command payloads for this window. It
leaves the driver's inputs and the timing of command handling open.

The first-key-on ARAM capture contains seven complete retail DTPK banks.
The key-on address `0x16d95e` lies within `BGM_VAN.BIN`, which starts at
`0x86e50`. The reference context records at `0xc300` contain pointers,
flags and per-bank metadata. The first three reference mailbox pulses at
`0xb0` last 49, 34 and 29 audio sample periods. In the SDL trace the same
three set/clear pairs each occur within a single host field. The ARM7
currently advances when the host mixes audio at the field boundary while
SH-4 polls can complete the modeled mailbox within a slice.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 220 --pvr-checkpoint 22 --pvr-checkpoint 23 `
    --reference-pcm --reference-keyon-aram --reference-title --reference-gd --timeout 22 `
    --out extract/analysis/vf3_intro_keyon_aram_ref
python tools/aica_queue_compare.py --before-key-on `
    extract/analysis/vf3_intro_keyon_aram_ref/run.log extract/analysis/vf3_intro_aica_trace/boot.log
python tools/oracle/audio_bank_map.py --raw-aram `
    extract/analysis/vf3_intro_keyon_aram_ref/reference_keyon.aram `
    --out extract/analysis/vf3_intro_keyon_aram_ref/banks.json
python tools/aica_state.py extract/analysis/vf3_intro_keyon_aram_ref/reference_keyon.aram `
    --raw --range 0xc300:0xc400
```

## Live host and sound-bus follow-up

The earlier SDL run with field-boundary audio loads the same seven complete retail
DTPK banks at the same offsets as the cold Flycast first-key-on snapshot.
It posts the same 24 command words up to `0xa8` and its 367,500 output
sample frames are silent. The sound RAM data exists, but the driver
context tables differ. The reference registers `0x10000`, `0x1a5b8`, and
`0x4534c` through ARM instructions `0x1118` and `0x112c`, which write both
the bank pointer and its per-slot pointer. The native fallback places some
incorrect bases into the table and leaves the corresponding second
pointers zero.

The clocked path advances the chip every 4535
modeled SH-4 cycles and synchronizes it at sound-bus accesses. ARM reset,
the upload length and mailbox acknowledgments use the live firmware. The
four-field smoke case writes 2943 PCM frames, as derived from the device
clock. Before the ARM bus fix below, this mode diverged after `COIN.BIN`, before
`ANAUNCE.BIN`, and parked during a later render at field 209. In that run
the first mailbox request never reaches the SH-4's `0xb0 = 1` write. The
reference reads `0x18a0` from slot `0x400` at ARM instructions `0x668`
and `0x674`, clears the slot, raises `0xb4` at `0x7f8`, and registers the
bank.

In the 78-field synchronized run, the SH-4 posts the first command at
ARM sample 3,462. The ARM7 first reads it at sample 31,024, after the
SH-4 has already timed out and posted a second command. The dump has two
copies of `COIN.BIN` and leaves the first bank location empty. The isolated
`vf3aicaarm --mailbox` probe reproduces that slow acknowledgment with no
SH-4 host, at sample 30,991. When the probe waits and supplies the bank,
the firmware writes both correct context pointers (`0x10000` and
`0xc000`). The equivalent reference acknowledgment happens about 3,490
sample periods after the firmware publishes `INIT`.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 40 --reference-arm --reference-pcm --timeout 15 `
    --out extract/analysis/vf3_intro_arm_bus_ref
python tools/oracle/arm_trace.py extract/analysis/vf3_intro_arm_bus_ref/reference_arm.bin `
    --address 0xb4 --address 0xc300 --address 0xc320 --address 0xc340 --stores-only

$env:VF3_AICA_CLOCK = '1'
$env:VF3_AICALOG = '1'
$env:VF3_ARMRING = '1'
$env:VF3_GDTRACE = 'dma'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 78 --headless --fps 0 `
    --dump-aram extract/analysis/vf3_intro_arm_first_sdl.aram `
    2> extract/analysis/vf3_intro_arm_first_sdl.log
.\build\vf3aicaarm.exe extract/gamedata/SNDDRV.BIN --mailbox
```

The live field-260 SDL capture with the background-plane port shows
16,902 differing pixels on the 640×476 overlap with Flycast scanout 23
(5.5482%, maximum channel error 32). Its field has 176 TA words, twice the
88-word span for Flycast marker 22. The native run accumulates nested
handler TA writes in the outer run's buffer. The SDL host now reads that
buffer once after the event handlers finish, and copies a standalone
slice's output before an interrupt can reuse it. The new cold capture
delivers 88 words and renders one sprite. Eight of its eleven TA blocks
are byte-for-byte equal to the corresponding Flycast index-23 command
stream, including the fade alpha in the sprite header. Differences remain
in three sprite blocks, including texture address and bottom-edge Y. The
same live SDL capture at field 260 differs in 16,859 pixels (5.5341%),
and the maximum channel error drops from 32 to 16.

```powershell
python tools/ta_split.py extract/analysis/vf3_intro_ta_once_sdl.ta 260 `
    --sdl-field-log extract/analysis/vf3_intro_ta_once_sdl.log `
    --out-dir extract/analysis/vf3_intro_ta_once_diff
python tools/ta_split.py extract/analysis/vf3_intro_keyon_aram_ref/reference_ta.bin 23 `
    --out-dir extract/analysis/vf3_intro_ta_diff
python tools/ta_block_diff.py extract/analysis/vf3_intro_ta_diff/ta_fr23.bin `
    extract/analysis/vf3_intro_ta_once_diff/ta_field260.bin --words
```

## ARM RAM mirrors and the first attract sequence

Flycast's ARM bus masks the address to 24 bits and maps accesses below
`0x800000` into the 2 MiB sound RAM. At firmware PC `0x0988`, the boot
scan reads `0x42`, `0x00`, and `0x80` from `0x200000`, `0x200040`, and
`0x200080`. The port had decoded those mirrored addresses as MMIO. It now
uses the same RAM aperture, aligned halfword access and rotated word
loads as the reference bus.

| Event relative to firmware `INIT` | Flycast audio samples | Native audio samples |
| --- | ---: | ---: |
| First ring cursor advance, PC `0x0698` | 3471.09 | 3471 |
| First mailbox readiness, PC `0x07f8` | 3490.05 | 3490 |

Both traces contain 3,154 ARM stores from `INIT` through readiness. The
previous native interval was 28,465 sample periods. In the corrected SDL
boot, the firmware fills the context table itself, and all seven DTPK
banks match the reference first-key-on ARAM capture in content and address.
The first 45 GD requests also agree in FAD, count and destination. The
elapsed clocks from the first through the last matching request still
differ (2,432,200,064 in Flycast and 1,725,058,390 in SDL).

`tools/title_timing_compare.py` uses the first occurrence of each common
sub-state with a matching entry countdown. Measured between those scene
transitions, the logo fade itself is within 139,633 SH-4 cycles of Flycast.
The surrounding resource-loading phases account for larger offsets.

| Title sub-state transition | Flycast cycles | SDL cycles |
| --- | ---: | ---: |
| 2 → 3, first logo fade frame | 523,811,008 | 567,151,912 |
| 3 → 4, fade countdown ends | 427,055,552 | 427,195,185 |
| 4 → 5, attract scene begins | 170,157,120 | 157,010,320 |

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 40 --reference-arm --reference-arm-read-pc 0x988 `
    --timeout 15 --out extract/analysis/vf3_intro_arm_mirrors_ref
python tools/oracle/arm_trace.py extract/analysis/vf3_intro_arm_mirrors_ref/reference_arm.bin `
    --pc 0x988 --limit 7
.\build\vf3aicaarm.exe extract/gamedata/SNDDRV.BIN --mailbox `
    extract/analysis/vf3_intro_arm_probe_mirrors.bin
python tools/oracle/arm_boot_mailbox.py `
    extract/analysis/vf3_intro_arm_bus_ref/reference_arm.bin `
    extract/analysis/vf3_intro_arm_probe_mirrors.bin --pc 0x698 --pc 0x7f8
```

The 540-field clocked SDL run reached title sub-state 5 and emitted
397,310 PCM frames. Flycast consumes command `0x000000a8` and later
starts channel 0 at bank address `0x16d95e` on PCM frame 451,122.
SDL consumes the same command and clears the voices. Its first nonzero
PCM is at frame 395,956 after a later command. Each PCM index measures
onset from that recording's own starting point on the SH-4 clock.
The reference reply to `0xa8` stores `0x885dc` at `0xcc60` (ARM PC
`0x69c8`). At `0x6004` it loads the duration `0x008a0000` into `0xcc64`
and `0x5dec` decrements that word. The first channel is configured by
`0x3304` and started by byte writes from `0x1ee0` and `0x1f04`. These
stores provide checkpoints for the native sequencer before it reaches
the mixer.
The clocked path is the SDL default for a cold boot, with
`VF3_AICA_CLOCK=0` available to reproduce the earlier output. Booting from
a RAM snapshot defaults to the earlier behavior because the snapshot
format carries SH-4 registers and main RAM.

```powershell
$env:VF3_AICA_CLOCK = '1'
$env:VF3_GDTRACE = 'dma'
$env:VF3_TALOG = '1'
$env:VF3_AICALOG = '1'
$env:VF3_ARMRING = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 540 --headless --fps 0 `
    --wav-out extract/analysis/vf3_intro_mirrors_sdl.wav `
    --dump-aram extract/analysis/vf3_intro_mirrors_sdl.aram `
    2> extract/analysis/vf3_intro_mirrors_sdl.log
python tools/pcm_wave_diff.py --first-active `
    extract/analysis/vf3_intro_keyon_aram_ref/reference_aica.wav `
    extract/analysis/vf3_intro_mirrors_sdl.wav
python tools/title_timing_compare.py extract/analysis/vf3_intro_keyon_aram_ref/run.log `
    extract/analysis/vf3_intro_mirrors_sdl.log
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 155 --reference-title --reference-arm `
    --reference-arm-window 2017700000 2054000000 --timeout 18 `
    --out extract/analysis/vf3_intro_arm_bgm_window_ref
```

## First logo sprite inputs

At the common title countdown of 126, Flycast TA index 23 and clocked
SDL field 268 both contain eleven 32-byte blocks. Eight are identical.
The overlap against Flycast scanout 23 is 640×476, with 16,859 differing
pixels and a maximum channel difference of 16. The SDL field uses texture
control word `0x000aa810`, top Y `0.0`, and bottom Y `494.07`. The Flycast
field uses `0x000be010`, top Y `8.0`, and bottom Y `486.75`.

The Flycast snapshot at DMA start (`0x0c063158`) contains the retail
sprite in RAM at `0x0cc5e800`. A store-queue trace attributes its three
32-byte bursts to `0x0c03fa86`, `0x0c03fad4`, and `0x0c03fad8` inside
`0x0c03f830`. The observer logs the post-fetch PCs. When the port runs
`0x0c03f830` from the reference entry registers and RAM, it produces the
same texture word and Y coordinates as the reference. The three unused
trailing header words reflect earlier store-queue contents.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 27 --reference-title --reference-state-ta 23 `
    --reference-state-pc 0x0c03f830 --reference-state-pc 0x0c03fad8 `
    --timeout 20 --out extract/analysis/vf3_intro_sprite_inputs_ref
$env:VF3_WATCHW = '0cc5e800,60'
.\build\vf3.exe extract/analysis/vf3_intro_sprite_inputs_ref/reference_state.bin.0c03f832 `
    --entry 0x0c03f830 --gbr 0x0c16b880 `
    --peek 0x0cc5e80c --peek 0x0cc5e828 --peek 0x0cc5e840
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 26 --reference-title --reference-write-range 0x0cc5e800 0x60 `
    --timeout 20 --out extract/analysis/vf3_intro_sprite_sq_ref
```

## Composite video input

The SDL RAM dump at field 268 and the Flycast state at the corresponding
logo both use sprite header table entry `0x0c2e2320`. Their logo object at
`0x0c22b864` differs at `+0x18` (zero in SDL, 8.0 in Flycast) and at
`+0x24` (the vertical extent). The writer is the retail helper
`0x0c07b35c`, which reads the display scale and offset.

In the Flycast boot, the game writes a vertical scale of 1.25 and an
offset of 8.0 at `0x0c09589e` and `0x0c0958a4`. Its initialization at
`0x0c09576c` calls `0x0c0a1294` and stores the result at `0x0c29b96c`.
The cable detect routine `0x0c037882` reads bits 8–9 of BSC PDTRA
(`0xff800030`). Flycast defaults to cable value 3 for composite. The
SDL model had returned only the port's stored output bits, selecting the
VGA branch and leaving vertical scale 1.29 and offset zero. The model
now supplies the composite input pins and lets the retail initializer
choose the transform. Running the captured `0x0c0a1294` entry through
the native bus produces `0x0300` for cable detection and `9` as the
retail video mode result, matching the Flycast capture.

The second cold capture confirms the assembled sprite's top and bottom
Y words are now `0x40ffffff` and `0x43f35fff` at countdown 126, the same
bits as Flycast. Ten of eleven TA blocks match. The remaining block
contains the texture control word and the unused header words.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 7 --reference-title `
    --reference-state-pc 0x0c0a1294 --reference-state-pc 0x0c0a12be `
    --reference-state-pc 0x0c09588e --reference-state-pc 0x0c0958aa `
    --timeout 16 --out extract/analysis/vf3_intro_cable_ref
python tools/boot_video_probe.py extract/analysis/vf3_intro_cable_ref
$env:VF3_TALOG = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 272 --headless --fps 0 `
    --ta-out extract/analysis/vf3_intro_composite_sdl.ta `
    --dump-ram extract/analysis/vf3_intro_composite_sdl.ram `
    --dump-frame extract/analysis/vf3_intro_composite_sdl.ppm `
    2> extract/analysis/vf3_intro_composite_sdl.log
```

## Holly system-bus revision and texture placement

The composite-mode run still wrote logo TCW `0x000aa810`. The reference
copy at `0x0c038a40` reads `0x000be010` from its texture table. The
allocation diverges during video initialization. Retail code checks
`SB_SBREV` (`0xa05f689c`) at `0x0c0390fc`, and the value `0x0b` from the
Flycast reset model selects the configuration at `0x0c03992a`. The SDL
device returned zero for this register. The model now returns the
Dreamcast revision and lets the retail allocator choose its layout.

That configuration also polls `SPG_STATUS` at `0x0c060710`–`0x0c06071c`
until the beam crosses line zero. The cold SDL path supplies a moving
beam position from the slice clock and the PVR timing registers. The PVR
reset values for `SPG_VBLANK_INT`, `SPG_LOAD`, and `SPG_VBLANK` are
`0x00150104`, `0x01060359`, and `0x01500104`, respectively, from Flycast's
reset model. The first 28 SDL fields now reach the retail allocations
`0x000ea000`, `0x000af800`, and `0x004e67c0` at `0x0c16ced8`,
`0x0c16cecc`, and `0x0c16cef0`, matching the reference.

At logo countdowns 127, 126 and 64, SDL fields 267, 268 and 330 match
Flycast TA frames 23, 24 and 86 in all eleven 32-byte blocks. Frame N
from `ta_split.py` contains the commands sent after marker N−1. The
title log records the game state at that starting marker. The scanout
snapshot with suffix `.23` was taken as another list began and shows
the earlier fade level (`0x05ffffff`, TA frames 21–22). Snapshot `.25`
shows the fade level for TA frames 23–24 (`0x0dffffff`). Comparing to
snapshot `.23` overstated the remaining raster differences.

The reference sets `FB_W_CTRL=0x00000009` for RGB565 with 4×4 dithering.
Matching that mode, keeping the full bilinear result through shading, and
rounding to the 8-bit color target before RGB565 writeback reduce the
error against scanout `.25` from 8,198 to 167 pixels. The maximum channel
error is 8. The earlier fade level differs at 78 pixels with a maximum
error of 4. The fully visible logo differs at 454 pixels with a maximum
error of 8 at reference snapshots `.85` and `.130`. These measurements
replay the matching TA commands with the
reference VRAM and PVR registers. The SDL presentation and PPM export
take the active scanout dimensions from `FB_R_SIZE` and the field layout
instead of using the full 640×480 raster target. The logo is 640×476.

```powershell
python tools/ta_split.py extract/analysis/vf3_intro_holly_full_sdl.ta 268 `
    --sdl-field-log extract/analysis/vf3_intro_holly_full_sdl.log `
    --out-dir extract/analysis/vf3_intro_holly_diff
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 27 --pvr-checkpoint 23 --pvr-checkpoint 25 `
    --reference-title --timeout 19 --out extract/analysis/vf3_intro_scanout_phase_ref
$ref = 'extract/analysis/vf3_intro_scanout_phase_ref'
python tools/ta_split.py "$ref/reference_ta.bin" 24 --out-dir "$ref"
python tools/ta_block_diff.py "$ref/ta_fr24.bin" `
    extract/analysis/vf3_intro_holly_diff/ta_field268.bin --words
python tools/pvr2_scanout.py "$ref/reference_pvr.bin.25" "$ref/scanout25.ppm"
.\build\vf3pvr.exe extract/analysis/vf3_intro_holly_diff/ta_field268.bin `
    "$ref/reference_pvr.bin.25" extract/analysis/vf3_intro_holly_diff/raster23.ppm --scanout
python tools/pvr2_frame_diff.py extract/analysis/vf3_intro_holly_diff/raster23.ppm `
    "$ref/scanout25.ppm" --period 4
```

### Cold SDL scanout at countdown 126

Before correcting `TA_ITP_CURRENT`, the cold boot's field 268 had the
same 352 TA bytes as Flycast frame 24 and the same 524,288 bytes of logo
texture at VRAM64 `0x5f0080`. The direct SDL output still differed from
Flycast scanout `.25` at 13,658 of 304,640 pixels, with a maximum channel
error of 20.

Flycast checkpoints `.25` and `.26` select different parameter banks.
The SDL VRAM, replayed with `.26` registers and the same TA words,
produces the same raster as the offline comparison using `.25` with
Flycast VRAM. This checks the contents used by the draw in isolation
from the SDL host's per-field register state and presentation. An SDL
checkpoint then showed `PARAM_BASE=0x00400000` with a zero-filled
background parameter in that bank. The program blends over the
previous image when the model cannot decode that parameter.

The SDK reads `TA_ITP_CURRENT` at `0x0c063fc0` and copies 48 words
starting at `0x0c064016` to the selected 32-bit VRAM address. At the
Flycast write-loop checkpoint, `r4=0x00400000` and `r2=0xa5000000`,
so the loop writes the white background to `0xa5400000`. The SDL
device bus had returned zero at `0xa05f8138` and the 48 words were
written to `0xa5000000` instead. The PVR model now latches
`TA_ISP_BASE` into `TA_ITP_CURRENT` on a `TA_LIST_INIT` strobe, as
Flycast does, and the SDL guest bus exposes the latched value.

The fixed cold boot reaches field 268 with the same `PARAM_BASE` and
`TA_ITP_CURRENT` (`0x00400000`), the same first 128 VRAM64 bytes
covering the interleaved background records, and the full logo texture
still byte-exact. The direct SDL output now differs at 167 of 304,640
pixels, with a maximum channel error of 8.

```powershell
$ref = 'extract/analysis/vf3_intro_scanout_phase_ref'
$sdl = 'extract/analysis/intro_itp268'
$ta = 'extract/analysis/intro_itp268_diff'
$env:VF3_TALOG = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 268 --headless --fps 0 `
    --dump-pvr "$sdl.pvr" --dump-vram "$sdl.vram" --dump-frame "$sdl.ppm" `
    --ta-out "$sdl.ta" 2> "$sdl.log"
python tools/ta_split.py "$sdl.ta" 268 --sdl-field-log "$sdl.log" --out-dir $ta
python tools/pvr2_vram_diff.py "$ref/reference_pvr.bin.25" "$sdl.pvr" `
    --register 0x20 --register 0x138 --range 0 0x80 --range 0x5f0080 0x80000
python tools/pvr2_frame_diff.py "$sdl.ppm" "$ref/scanout25.ppm" --period 4
.\build\vf3pvr.exe "$ta/ta_field268.bin" "$ref/reference_pvr.bin.26" `
    "$sdl.mixed.ppm" --scanout --vram "$sdl.vram"
python tools/pvr2_frame_diff.py "$sdl.mixed.ppm" "$ref/scanout25.ppm" --period 4
.\build\vf3pvr.exe --self-test
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 26 --reference-state-ta 23 `
    --reference-state-pc 0x0c064014 --reference-state-pc 0x0c064022 `
    --reference-title --timeout 17 --out extract/analysis/vf3_intro_bg_param_ref
python tools/state_ram.py `
    extract/analysis/vf3_intro_bg_param_ref/reference_state.bin.0c064016 --registers
```

## First music command

The command `0xa8` enters the AICA mailbox at `0x45c`. From the Flycast
state before this write, the ARM7 firmware reads track word `0x00000034`.
At `0x6020` it sets Z by shifting the high byte, then at `0x6024` uses
`BIC` with S clear. The prior interpreter incorrectly changed NZCV on
that `BIC`, taking the branch at `0x6028` and reaching the stop sentinel
instead of advancing the track. The exact three-instruction firmware
sequence is covered by `vf3arm7`.

Starting from that same captured command and device state, the corrected
firmware keys ten AICA channels in the first 7,500 PCM frames. The first
audible frame is 6,161 frames after the command in both implementations.
The first 6,229 PCM frames are identical, including 68 audible frames.
The fourth, eighth, and tenth channel key-ons arrive one sample earlier
in the SDL model in this replay. A separate cold SDL boot without a clock
override reached the title and produced the first audible stereo frame
at WAV offset 329,664. The reference WAV starts from a different clock
origin. Match the command and scene transitions to compare timing.

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 166 --reference-title --reference-pcm `
    --reference-aica-command 0xa8 --timeout 22 `
    --out extract/analysis/vf3_intro_a8_reference
python tools/aica_command_fixture.py extract/analysis/vf3_intro_a8_reference
$ref = 'extract/analysis/vf3_intro_a8_reference'
.\build\vf3aicalive.exe "$ref/command_mixer_fixture.bin" "$ref/command_arm_seed.bin"
python tools/pcm_wave_diff.py --start-a 444961 --frames 6229 --swap-b `
    "$ref/reference_aica.wav" build/native_live.wav
```

Flycast's instrumented WAV and SDL's host WAV both store left then right.
The older mixer-replay fixture and `vf3aicalive` diagnostic WAV use right
then left, so the comparison above swaps the diagnostic channels.

## Transition to the attract scene

The first matching title transition into substate 5 has countdown 1920.
Its TA stream is SDL field 441 and Flycast frame 151. They contain
22,858 and 23,369 blocks respectively. `ta_block_diff.py` aligns 5,781
identical blocks in order. The first omitted reference blocks (12–13)
are vertices of the same strip, with the same `0xe0000160` control word.
The same-position frame pairs 441/151, 442/152, 456/166 and 466/176 each
match their counterpart's primitive count (756, 992, 993 and 753).
Their command streams still differ.

Over the first 16 TA intervals in substate 5, the median Flycast
interval is 13,345,472 SH-4 cycles and the median SDL interval is
3,446,568 modeled cycles. Flycast's VBlank handler at `0x0c063d8a`
and end-of-render handler at `0x0c064324` both see zero at
`0x0c16cc68` and `0x0c16cc6c` in captures after marker 151.
The VBlank handler decrements the first word and reloads it from the
second before each release. These observations rule out a preset
four-field divider in those words during the measured interval.

The capture also exercises 155 modifier-volume parameters in each
of frames 441/151. A modifier-volume list uses 32-byte headers,
regardless of their resemblance to polygon object controls. Each
64-byte vertex parameter carries a triangle, with six ignored words
after its third vertex. The TA decoder now stores the three vertices
together and reports the actual vertex count. The software rasterizer
still skips those triangles during drawing.

The reference trace of word `0xe0000160` locates the first matching
vertex at PC `0x0c056ae4` and the two missing bursts at `0x0c056b22`.
The first call to the strip
builder at `0x0c0568a0` starts with queue cursor `0xe0000160`. From
that same captured register and RAM state, the old port emits 16 of
the 34 reference blocks. The third vertex writer at `0x0c056b20`
starts with `pref @r12`. Restoring that instruction flushes the previous
slot before preparing the next one. The captured strip now emits all
34 blocks byte for byte. The flat-RAM and store-queue variants of the
helper are tested in `vf3nativepushoffset`. Its mutation gate catches
11 of 11 changes, including removal of the queue flush.

The cold boot with both fixes produces 23,360 blocks in field 441,
502 more than before and nine fewer than Flycast's matching-position
frame 151. The byte-identical prefix grows from 12 to 68 blocks. Field
442 produces 23,263 blocks against 23,342 in Flycast frame 152. Both SDL
fields now have four completed lists and zero invalid TA blocks.

The field-442 SDL image exactly matches the software rasterizer's image
when it replays Flycast frame 152 with reference PVR checkpoint `.154`.
Both differ from the Flycast scanout at that checkpoint in 21,713 of
304,640 pixels. With an eight-level per-channel tolerance there are
1,814 differences. The measured pixel gap in this sample persists with
Flycast commands and VRAM supplied directly to the rasterizer.

```powershell
$ref = 'extract/analysis/vf3_intro_keyon_aram_ref'
$ta = 'extract/analysis/vf3_intro_holly_diff'
python tools/title_timing_compare.py "$ref/run.log" `
    extract/analysis/vf3_intro_fixed_arm_sdl.log --cadence 5
python tools/ta_block_diff.py "$ta/ta_fr151.bin" "$ta/ta_field441.bin" --limit 8 --words
.\build\vf3ta.exe --self-test
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 158 --reference-title --reference-state-ta 151 `
    --reference-state-pc 0x0c063d88 --reference-state-pc 0x0c064322 `
    --reference-write-range 0x0c16cc68 8 --timeout 28 `
    --out extract/analysis/vf3_intro_attract_irq_ref
python tools/state_ram.py `
    extract/analysis/vf3_intro_attract_irq_ref/reference_state.bin.0c063d8a 0x0c16cc68 8
$strip = 'extract/analysis/vf3_intro_first_strip_ref'
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 152 --reference-title --reference-state-ta 150 `
    --reference-state-pc 0x0c0568a0 --reference-state-pc 0x0c056aa0 `
    --reference-ta-word 0xe0000160 --timeout 18 --out $strip
python tools/ta_split.py "$strip/reference_ta.bin" 151 --out-dir $strip
$env:TICK_QACR0 = '0x10'
$env:TICK_QACR1 = '0x10'
.\build\vf3.exe "$strip/reference_state.bin.0c0568a2" --entry 0x0c0568a0 `
    --ta-out "$strip/tri_strip_fixed.bin"
python tools/ta_block_diff.py "$strip/ta_fr151.bin" "$strip/tri_strip_fixed.bin" --reference-span 11 45
```

```powershell
$ref = 'extract/analysis/vf3_intro_attract_scanout_ref'
$sdl = 'extract/analysis/intro_attract_sq442'
$ta = 'extract/analysis/intro_attract_sq_diff'
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 155 --pvr-checkpoint 154 `
    --reference-title --timeout 25 --out $ref
$env:VF3_TALOG = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 442 --headless --fps 0 `
    --dump-pvr "$sdl.pvr" --dump-frame "$sdl.ppm" --ta-out "$sdl.ta" 2> "$sdl.log"
python tools/ta_split.py "$sdl.ta" 441 442 --sdl-field-log "$sdl.log" --out-dir $ta
python tools/ta_split.py "$ref/reference_ta.bin" 151 152 --out-dir $ref
python tools/ta_block_diff.py "$ref/ta_fr151.bin" "$ta/ta_field441.bin" --limit 4
python tools/pvr2_scanout.py "$ref/reference_pvr.bin.154" "$ref/scanout154.ppm"
.\build\vf3pvr.exe "$ref/ta_fr152.bin" "$ref/reference_pvr.bin.154" "$ref/raster152_154.ppm" --scanout
python tools/pvr2_frame_diff.py "$sdl.ppm" "$ref/raster152_154.ppm"
python tools/pvr2_frame_diff.py "$sdl.ppm" "$ref/scanout154.ppm" --tolerance 8
```

## Pairing repeated callback states

`flycast_capture.py --reference-state-pc` records the first hit of each target.
That can pair unrelated calls when a caller return PC is reused. For the intro
selector at `0x0c0c61a8` and its return at `0x0c096fe0`, capture both PCs in one
run and pair their register snapshots by PR and stack pointer:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0c61a8:1:0:1 `
    --reference-state-pc-series 0x0c096fe0:1:0:1 `
    --reference-title --timeout 60 --out extract/analysis/intro_service_pair_series
```

`EVERY:SKIP:NORAM` controls the repeated-PC capture; `NORAM=1` keeps these
pairing snapshots small. Omit the final `:1` to retain full RAM at each hit.
The selector's `0x0c0406b2` dependency polls the AICA ARM7 mailbox. A SH-4
snapshot alone starts the native model with the wrong sound-chip state, so a
replay from it cannot establish the helper's return value. Capture and seed
the serialized AICA state at the helper entry as well:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc 0x0c0406b2 --reference-aica-state-pc 0x0c0406b2 `
    --reference-title --timeout 60 --out extract/analysis/intro_aica_service_state
python tools/aica_state_seed.py `
    extract/analysis/intro_aica_service_state/reference_aica_state.bin `
    --out extract/analysis/intro_aica_service_state/aica_seed.bin
```

The paired capture has entry `0x0c0406b4` and return `0x0c0c621e`, with the
same `PR=0x0c0c621c`; the absolute cycles are 1,955,801,792 and 2,017,898,176
(62,096,384 cycles elapsed). `aica_state_seed.py` extracts the live AICA
registers, ARAM, channels and ARM7 state into a native-tick seed. A SH-4-only
replay still uses the native model's mailbox fallback, so its matching return
registers are not a valid hardware comparison. With the AICA clocked, the
native helper times out with `r0=0xffffff00`; after correcting the ARM seed's
fetch PC and NZCV source, its ARM7 begins at Flycast's saved fetch PC
`0x0988`. The saved `CYCL_CNT` is `0xfffffffc`; the native ARM timeslice phase
is seeded from its negation because Flycast adds the sample budget and
dispatches while positive, while the native interpreter subtracts the budget
and dispatches while negative. The paired replay still differs in six SH-4
register words and 226 main-RAM bytes.

The earlier diagnosis that the native ARM never reached the queue consumer
was false. It executes `0x0664` and `0x0668`, but reads cursor `0` from ARAM
`0x44` and checks empty slot `0x400`. In the reference ARM trace the first
read of `0x44` returns `0x38`; PC `0x0668` then reads command `0x011100a0`
from `0x438`, PC `0x0688` clears that slot, and PC `0x0698` advances the
cursor to `0x3c`. The SH-4 helper writes `0x18a0` at `0x454`, and the native
replay reproduces that write. Its native ARM first reaches `0x0664` at sample
2576, where the cursor is still zero. The reference trace's first queue
consume is 8,064 SH-4 cycles after the captured helper entry. These timestamps
use different clocks and do not yet establish why the native event sequence
arrives later.

The wider ARM trace starts at cycle `1,955,700,000` and contains 80 bus events.
It reads cursor `0x38` at cycle `1,955,714,432` (87,360 cycles before the
helper entry) and again at `1,955,759,680`; slot `0x438` is still empty on
both reads. At cycle `1,955,809,856` (8,064 cycles after helper entry), the
slot contains `0x011100a0` and the ARM clears it and advances the cursor.
There is no ARM store of `0x38` in this captured interval. However, the AICA
serialization taken at the helper entry reports `0x44=0`. Those two captures
are not cycle-coherent at this word, so the zero-seeded replay cannot explain
the preceding ARM reads. Preserve both observations and resolve the capture
boundary before drawing a timing conclusion.

The full-boot ARM trace locates the earlier cursor advance. At cycle
`1,168,619,648`, PC `0x0664` reads cursor `0x34`, PC `0x0668` reads command
`0x000018a0` from slot `0x434`, PCs `0x0680`/`0x0688` copy and clear that
slot, and PC `0x0698` advances `0x44` to `0x38`. Thus the `0x38` seen later
comes from ordinary ARM queue consumption. The full-boot PCM-enabled SH-4
queue log records one SH-4 write to `0x44` (zero at PC `0x0c040512`); the
ARM bus trace has no later store that clears the cursor. Together those logs
show that the helper-entry AICA serialization is not a cycle-coherent seed
for the live ARM queue state.

`tools/oracle/aica_seed_from_arm_trace.py` repairs only a RAM word whose value
is read identically on both sides of the seed cycle and has no intervening
ARM store. At cycle `1,955,801,792`, the reads at `0x44` bracket the helper
state with `0x38`; the generated seed therefore restores that measured word.
By itself, that seed correction still returns `r0=0xffffff00` with six SH-4
register differences and 226 RAM bytes different. The helper's entry snapshot
is not cycle-coherent with the running queue; use the ARM bus trace for the
live cursor and command sequence.

The readable C producer at `0x0c040f1e` already replays to `0x0c040c6e` with all
37 registers and the full 16 MiB SH-4 RAM matching the Flycast return state; it
records one AICA device write and no unowned calls. This proves the producer's
SH-4-visible behavior for that capture. The initial AICA command probe stopped
at the first word (`0x011100a0` at `0x438`) and therefore omitted the six later
words in the same SH-4 burst. The helper consumed the first word but then
timed out on that incomplete seed.

`vf3DumpAicaQueueWrite` now serializes the AICA state after `WriteMemArr`, and
`--reference-aica-command-offset` selects which duplicate word occurrence to
capture. Targeting `0x071100a0` at `0x450` captures the complete burst:
`0x011100a0` through `0x071100a0` at `0x438..0x450`, with cursor `0x38`.
Seeding the helper from this state changes the result to `r0=0`, with all 37
SH-4 registers equal to the Flycast return snapshot. The full 16 MiB RAM still
has 216 differing bytes, beginning in the `0x0c00e000` work area. The native
ARM trace matches 105,975 consecutive reference writes from the aligned capture
window; it diverges near the tail and records 106,277 writes versus 110,406 in
the reference window. This is a successful helper return with a remaining RAM
and late ARM-event mismatch, not proof of full intro parity.

The runtime-loaded helper at `0x0c0406b2` and its channel validator at
`0x0c040154`, DMA submitter at `0x0c0400c0`, DMA-busy poll at `0x0c04013c`,
and channel setup at `0x0c040222` now have readable C mirrors. The validator
checks the four-byte descriptor tag, channel slot, AICA free-memory limit,
and shared busy flag while preserving its 32-byte guest stack frame. The
submitter programs the three AICA DMA registers and retries the command queue
with the retail `0x00400000` limit. Channel setup updates the sound-memory
allocator and per-channel tables, programs the selected AICA register, and
returns the allocated start and size. The parent charges each recovered SH-4
instruction to the native tick budget; without that charge, its AICA status
poll timed out because the sound model did not advance.

Replaying the captured tick now returns with `r0=0` and all 37 SH-4 registers
equal. The native ARM trace emits 106,277 writes against 110,406 in the
reference window; the ordered prefix matches for 105,975 writes before the
same late ARM path divergence. The full 16 MiB RAM comparison remains at 216
differing bytes. The outer readable port therefore improves the source track
without resolving the ARM schedule or main-RAM mismatch. Keep the
trace-bracketed cursor correction confined to the replay fixture.

The producer capture and native replay used for this check are reproducible
with:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc 0x0c040f1e --reference-state-pc 0x0c040f50 `
    --reference-title --reference-pcm --timeout 60 `
    --out extract/analysis/intro_aica_producer_states
python tools/state_ram.py `
    extract/analysis/intro_audio_queue_pair/reference_state.bin.0c040c70 `
    --dump-ram extract/analysis/intro_audio_queue_pair/expected_return.ram
.\build\vf3.exe `
    extract/analysis/intro_aica_producer_states/reference_state.bin.0c040f20 `
    --entry 0x0c040f1e --stop 0x0c040c6e `
    --expect extract/analysis/intro_audio_queue_pair/expected_return.ram
```

Capture the full queue burst after the last store, while also pairing the
helper entry with the return that has the same PR. The reference hook writes
the command-state snapshot after the selected AICA RAM store:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc 0x0c0406b2 --reference-state-pc 0x0c0c621c `
    --reference-aica-state-pc 0x0c0406b2 `
    --reference-pcm --reference-title `
    --reference-aica-command 0x071100a0 --reference-aica-command-offset 0x450 `
    --timeout 60 --out extract/analysis/intro_aica_queue_burst_pair
python tools/aica_state_seed.py `
    extract/analysis/intro_aica_queue_burst_pair/reference_aica_command.bin `
    --command-state --out extract/analysis/intro_aica_queue_burst_pair/aica_seed.bin
python tools/aica_state_seed.py `
    extract/analysis/intro_aica_queue_burst_pair/reference_aica_command.bin `
    --command-state --inspect-ram 0x44 --inspect-ram 0x438 --inspect-ram 0x43c `
    --inspect-ram 0x440 --inspect-ram 0x444 --inspect-ram 0x448 `
    --inspect-ram 0x44c --inspect-ram 0x450
cmake --build build --target vf3introaicadispatch
.\build\vf3introaicadispatch.exe `
    extract\analysis\intro_aica_queue_burst_pair\aica_seed.bin `
    extract\analysis\intro_aica_queue_burst_pair\reference_state.bin.0c0406b4 `
    extract\analysis\intro_aica_queue_burst_pair\reference_state.bin.0c0c621e
python tools/oracle/arm_write_compare.py `
    extract/analysis/intro_audio_helper_arm_full/reference_arm.bin `
    build/intro_aica_native_writes.bin `
    --cycle-range 1955804928 2017899000
```

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc 0x0c0406b2 --reference-state-pc 0x0c0c621c `
    --reference-aica-state-pc 0x0c0406b2 `
    --reference-title --timeout 60 --out extract/analysis/intro_audio_helper_pair
python tools/aica_state_seed.py `
    extract/analysis/intro_audio_helper_pair/reference_aica_state.bin `
    --out extract/analysis/intro_audio_helper_pair/aica_seed.bin
python tools/oracle/aica_seed_from_arm_trace.py `
    extract/analysis/intro_audio_helper_arm_boottrace/aica_seed.bin `
    extract/analysis/intro_audio_helper_arm_boottrace/reference_arm.bin `
    --cycle 1955801792 --offset 0x44 `
    --out extract/analysis/intro_audio_helper_arm_boottrace/aica_seed_bracketed.bin
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-title --reference-arm `
    --reference-arm-window 0 1955812000 --reference-pcm --timeout 60 `
    --out extract/analysis/intro_audio_helper_arm_boottrace
python tools/oracle/arm_trace.py `
    extract/analysis/intro_audio_helper_arm_boottrace/reference_arm.bin `
    --cycle-range 1168600000 1168630000
cmake --build build --target vf3introaicadispatch
.\build\vf3introaicadispatch.exe `
    extract/analysis/intro_audio_helper_pair/aica_seed.bin `
    extract/analysis/intro_audio_helper_pair/reference_state.bin.0c0406b4 `
    extract/analysis/intro_audio_helper_pair/reference_state.bin.0c0c621e
```

### Runtime-loaded sound-driver code

The helper at `0x0c0406b2` is copied into RAM at runtime and is absent from
the identity image. `tools/state_sh4dump.py` disassembles such code from a
captured RAM pair using the shared SH-4 decoder:

```powershell
python tools/state_sh4dump.py `
    extract/analysis/intro_aica_queue_burst_pair/reference_state.bin.0c0406b4 `
    0x0c04013c --count 12
```

That helper reads AICA status at `0xa0800098` and returns its nonzero test in
`r0`. `vf3_audio_dma_busy_c` is the readable mirror, dispatched at
`0x0c04013c`. `0x0c040154` is mirrored by
`vf3_audio_channel_check_c`: the runtime code compares a four-byte descriptor
tag, rejects channel slots already in use, checks the requested byte count
against AICA free memory, and returns an error while the shared DMA flag is
set. It preserves the runtime's 32-byte guest stack frame. Replaying the
paired burst capture with both readable routes returns at `0x0c0c621c` with
all 37 SH-4 register words equal to Flycast, but the full 16 MiB RAM comparison
remains at 216 differing bytes and the ordered ARM trace still diverges after
105,975 writes. The submitter at `0x0c0400c0` programs the AICA source, size,
and control registers, then retries the `0x002000a0` queue command up to the
observed counter limit. The setup helper at `0x0c040222` mirrors the runtime's
allocator: it updates `0x0c19e228`, selects a start from the active channel
tables at `0x0c19e310/314/318` (or the base at `0x0c19e21c`), advances later
channel offsets, writes `0xa0800060 + channel*4`, and returns the start while
storing the accumulated size through `r7`. The parent `0x0c0406b2` now mirrors
the complete request path and charges its SH-4 instruction count so AICA
status polls advance the native sound model.

### Cold SDL reaches the title logo

The 110-frame log appeared to stall after field 96, when TA lists stop during
scene 3 / sub-state 2. It was an incomplete boot: the game was still loading
the title and attract resources. The 260-frame RAM snapshot has the
`MTAKIWOL.BIN` request active at FAD `0x7133d`, with 84 of 829 sectors left.
The reusable `VF3_GDPROGRESS=1` trace shows the drive clock matching the host
frame clock exactly and the request completing at frame 270. TA resumes at
frame 276. The earlier adapter-bypass experiment did not change the cutoff
because the scene was waiting on this file load, not stuck in the scene
dispatcher.

At SDL frame 300, the retail state is 3 / sub-state 3 / countdown 94, matching
Flycast TA index 55 exactly. SDL emits 88 TA words, one render start and
302,080 pixels. The matching Flycast scanout is 640x476; direct frame
comparison reports 15,057 of 304,640 differing pixels (4.9426%), with maximum
channel error 8. The two captures and the raw comparison are under
`extract/analysis/intro_sdl300*` and
`extract/analysis/intro_flycast_title55/scanout55.ppm`.

Reproduce the SDL checkpoint and periodic drive measurements with:

```powershell
$env:VF3_GDPROGRESS = '1'
$env:VF3_TALOG = '1'
.\build\vf3sdl.exe --assets build/vf3_assets --frames 300 --headless `
    --dump-ram extract/analysis/intro_sdl300_ram.bin `
    --dump-frame extract/analysis/intro_sdl300.ppm `
    2> extract/analysis/intro_sdl300.log
```

The matching cold Flycast state and scanout were captured with:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 55 --reference-rgb --reference-title `
    --timeout 120 --out extract/analysis/intro_flycast_title55
python tools/pvr2_scanout.py `
    extract/analysis/intro_flycast_title55/reference_pvr.bin.55 `
    extract/analysis/intro_flycast_title55/scanout55.ppm --png
python tools/pvr2_frame_diff.py extract/analysis/intro_sdl300.ppm `
    extract/analysis/intro_flycast_title55/scanout55.ppm --period 3
```

This verifies the first title-logo render only. The intro still needs the
remaining title states, attract demo, PCM comparison and the readable-C
dispatch audit. The live AICA caveat above also remains: the isolated
helper's all-register match used a seed captured after command submission and
does not prove the live ARM schedule or audio parity.

### Readable scene event dispatch

The sub-state 4 capture enters `0x0c0c61a8` with selector 28. In its RAM
snapshot, the scene event list at `0x0c1106a8` has `{ data=0x168, type=8 }`
followed by `{ data=0x168, type=28 }`; the current-record word at
`0x0c110594` is zero. The retail function checks the selector table at
`0x0c1025f0`, walks 8-byte records until a zero type, dispatches the matching
record, updates the current-record word, and queues the selected handler-table
command. These values come from
`extract/analysis/intro_substate4_service_native_pair/reference_state.bin.0c0c61aa`.

`src/fight/scene_event_dispatch.c` now mirrors that dispatch in readable C and
`matrix_family.c` routes `0x0c0c61a8` to it. The `event-callback` mode in
`vf3introdispatch` replays from the same boot's entry snapshot to the callback
boundary at `0x0c0a7f5a`; all 37 SH-4 register words and the 36-byte scene
dispatcher stack frame match. `tools/mutate.py` catches both a changed event
type comparison and a changed callback payload. This proves the C dispatcher
through its first callback boundary. The callback at `0x0c0a7f5a` and helper
at `0x0c0409d2` still use generated adapters, and the following service
effects remain unverified, so the intro's no-generated-control-path gate is
still open.

Reproduce the paired reference capture, replay and mutation gate with:

```powershell
python tools/flycast_capture.py --emulator tools/emu/flycast-ref-build/flycast.exe `
    --hle-bios --reference-frame 150 --reference-state-ta 148 `
    --reference-state-pc-series 0x0c0c61a8:1:0:0 `
    --reference-state-pc-series 0x0c0a7f5a:1:0:0 `
    --reference-title --timeout 60 --out extract/analysis/intro_event_dispatch_pair
cmake --build build --target vf3introdispatch
.\build\vf3introdispatch.exe `
    extract/analysis/intro_event_dispatch_pair/reference_state.bin.0c0c61aa.000000 `
    extract/analysis/intro_event_dispatch_pair/reference_state.bin.0c0a7f5c.000000 `
    event-callback
python tools/mutate.py --port src/fight/scene_event_dispatch.c `
    --exe build/vf3introdispatch.exe `
    --mutations tests/scene_event_dispatch_mutations.json `
    --target vf3introdispatch `
    --test-arg extract/analysis/intro_event_dispatch_pair/reference_state.bin.0c0c61aa.000000 `
    --test-arg extract/analysis/intro_event_dispatch_pair/reference_state.bin.0c0a7f5c.000000 `
    --test-arg event-callback
```

For ARM sequence windows, `tools/oracle/arm_seq_window.py` prints indexed PCs
from a `VF3_ARMSEQ` capture. `tools/oracle/arm_write_compare.py` includes each
reference cycle / native sample in the first differing write report while
comparing the semantic write tuple independently of time. The corresponding
SDL and ARM captures are local under `extract/analysis/` and can be regenerated
with the boot and AICA capture commands above.

### Inspection tools

- `tools/title_compare.py`: DC | SDL sheet for a list of TA frames.
- `tools/ta_draw_geom.py`: a frame's TA polygons by writer (`--group`), box,
  shadow receivers (`--shadowed`) or drawn over a scanout (`--overlay`).
- `tools/draw_log_models.py`: POL models behind the submissions in a draw log.
- `tools/pvr_fog_regs.py`: fog and shadow registers of PVR checkpoints.
- `tools/ta_light_check.py`: the vertex light formula against TA intensities.
- `tools/state_light_regs.py`: lighting registers from a register-only state.
- `tools/ta_shadow_receivers.py`: shadow receivers by stage model slot.
- `tools/title_track_info.py`: the shadow track, cloth capture and dropped
  attachments.
- `tools/raster_probe.py`: the port's depth and shadow mask
  (`VF3_RASTER_DUMP`) against retail screen points.
- `tools/codex_session.py`: the tail of a Codex session log.
